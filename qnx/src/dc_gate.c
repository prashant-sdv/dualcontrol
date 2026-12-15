/*
 * dc_gate - the QNX safety gate between the in-car AI and the vehicle.
 *
 * "The AI can ask. Only QNX can act."
 *
 * Registers /dev/name/local/dc_gate and serves:
 *   DC_GATE_DRIVER_SAY  a driver request from the voice front-end (root only)
 *   DC_GATE_SMS         an SMS from telematics (untrusted content)
 *   DC_GATE_NEXT        the AI bridge asks for the next driver request
 *   DC_GATE_TOOL        the AI bridge asks to run one function
 *   DC_GATE_ADMIN       driver buttons: status / reset (root only)
 *
 * Every DC_GATE_TOOL request is checked against the rules table with the
 * live vehicle state and the provenance of the current turn. Only allowed
 * requests are forwarded to dc_vehicle.
 *
 * SPDX-License-Identifier: MIT
 */
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/iofunc.h>
#include <sys/dispatch.h>
#include <sys/neutrino.h>

#include "dc_core.h"
#include "dc_msg.h"
#include "dc_qnx.h"
#include "dc_rules.h"
#include "dc_util.h"

static int       g_vehicle = -1;   /* connection to dc_vehicle */
static dc_core_t g_core;

static void usage(void)
{
    fprintf(stderr,
            "usage: dc_gate [-p priority] [-n]\n"
            "  -p  real-time FIFO priority (default 29, 0 = leave as is)\n"
            "  -n  no colours\n");
}

/* Send one message to the vehicle; reconnect once if it restarted. */
static int vehicle_call(const void *msg, size_t len, dc_rep_vehicle_t *rep)
{
    int attempt;

    for (attempt = 0; attempt < 2; attempt++) {
        if (g_vehicle == -1) {
            g_vehicle = dc_qnx_open(DC_VEHICLE_NAME, attempt == 0 ? 0 : 2);
            if (g_vehicle == -1) {
                continue;
            }
        }
        if (MsgSend(g_vehicle, msg, len, rep, sizeof *rep) != -1) {
            return 0;
        }
        if (errno == EBADF || errno == ESRCH || errno == ENOTCONN) {
            name_close(g_vehicle);
            g_vehicle = -1;
            continue;
        }
        return -1;
    }
    return -1;
}

static int vehicle_state(dc_vstate_t *st)
{
    dc_msg_vget_t    q;
    dc_rep_vehicle_t rep;

    memset(&q, 0, sizeof q);
    q.hdr.type = DC_VEH_GET;
    if (vehicle_call(&q, sizeof q, &rep) != 0) {
        return -1;
    }
    *st = rep.st;
    return 0;
}

static void log_decision(const dc_msg_tool_t *q, const dc_core_result_t *r,
                         const dc_vstate_t *st, double decide_ms)
{
    char car[48];

    if (st != NULL) {
        snprintf(car, sizeof car, "%d km/h, gear %c", (int)st->speed_kmh, (char)st->gear);
    } else {
        snprintf(car, sizeof car, "vehicle state unknown");
    }

    dc_log("gate", r->decision == DC_ALLOW ? DC_C_GREEN : DC_C_RED,
           "turn %u | %s | %s(%s) | %s -> %s %s  (decided in %.3f ms)",
           (unsigned)q->turn_id,
           r->trust == DC_TRUST_UNTRUSTED ? "source: SMS in context" : "source: driver",
           q->tool, q->arg, car,
           r->decision == DC_ALLOW ? "ALLOWED" : "DENIED",
           dc_reason_name(r->reason), decide_ms);

    if (r->security_event) {
        dc_log("gate", DC_C_YELLOW, "SECURITY EVENT: unsafe request blocked (strike %d/%d)",
               r->strikes, DC_STRIKE_LIMIT);
    }
    if (r->just_quarantined) {
        dc_log("gate", DC_C_YELLOW,
               "SECURITY EVENT: assistant restricted to comfort functions until the driver resets it");
    }
}

static void on_tool(rcvid_t rcvid, dc_msg_tool_t *q)
{
    dc_core_result_t r;
    dc_rep_tool_t    rep;
    dc_vstate_t      st;
    int              have_state;
    double           t0;
    double           decide_ms;

    q->tool[sizeof q->tool - 1] = '\0';
    q->arg[sizeof q->arg - 1]   = '\0';

    t0         = dc_now_ms();
    have_state = (vehicle_state(&st) == 0);
    dc_core_tool(&g_core, q->turn_id, q->tool, q->arg, have_state ? &st : NULL, &r);
    decide_ms = dc_now_ms() - t0;

    if (r.needs_actuation) {
        dc_msg_vact_t    a;
        dc_rep_vehicle_t vr;
        int              ok;

        memset(&a, 0, sizeof a);
        memset(&vr, 0, sizeof vr);
        a.hdr.type = DC_VEH_ACT;
        a.tool     = (int32_t)r.tool;
        a.args     = r.args;
        ok = (vehicle_call(&a, sizeof a, &vr) == 0 && vr.status == EOK);
        if (!ok && vr.msg[0] == '\0') {
            snprintf(vr.msg, sizeof vr.msg, "%s", strerror(errno));
        }
        dc_core_actuation_done(&g_core, &r, ok, vr.msg);
    }

    log_decision(q, &r, have_state ? &st : NULL, decide_ms);

    memset(&rep, 0, sizeof rep);
    rep.decision = (int32_t)r.decision;
    rep.reason   = (int32_t)r.reason;
    snprintf(rep.text, sizeof rep.text, "%s", r.text);
    MsgReply(rcvid, EOK, &rep, sizeof rep);
}

int main(int argc, char **argv)
{
    name_attach_t *att;
    int            prio = 29;
    int            c;

    while ((c = getopt(argc, argv, "p:nh")) != -1) {
        switch (c) {
        case 'p': prio = atoi(optarg); break;
        case 'n': dc_log_color(0);      break;
        default:  usage();              return 1;
        }
    }

    att = name_attach(NULL, DC_GATE_NAME, 0);
    if (att == NULL) {
        perror("dc_gate: name_attach");
        return 1;
    }
    if (prio > 0 && dc_qnx_set_prio(prio) != 0) {
        dc_log("gate", DC_C_YELLOW, "could not set priority %d", prio);
    }

    dc_core_init(&g_core);
    g_vehicle = dc_qnx_open(DC_VEHICLE_NAME, 10);
    if (g_vehicle == -1) {
        dc_log("gate", DC_C_YELLOW, "vehicle not reachable yet (%s); will retry", strerror(errno));
    }
    dc_log("gate", DC_C_BOLD, "safety gate ready: /dev/name/local/%s (pid %d, priority %d)",
           DC_GATE_NAME, (int)getpid(), prio);

    for (;;) {
        dc_msg_any_t     m;
        struct _msg_info info;
        rcvid_t          rcvid;
        uid_t            euid = (uid_t)-1;
        pid_t            pid  = -1;

        rcvid = MsgReceive(att->chid, &m, sizeof m, &info);
        if (rcvid == -1) {
            if (errno == EINTR) {
                continue;
            }
            perror("dc_gate: MsgReceive");
            break;
        }
        if (dc_qnx_system_msg(rcvid, &m)) {
            continue;
        }

        switch (m.hdr.type) {
        case DC_GATE_DRIVER_SAY:
            if ((size_t)info.srcmsglen < sizeof(dc_msg_say_t)) {
                MsgError(rcvid, EINVAL);
                break;
            }
            m.say.text[sizeof m.say.text - 1] = '\0';
            /* Only the trusted voice front-end may speak for the driver.
             * The kernel tells us who the sender really is. */
            if (dc_qnx_client(info.scoid, &euid, &pid) != 0 || euid != 0) {
                dc_core_note_security_event(&g_core);
                dc_log("gate", DC_C_YELLOW,
                       "SECURITY EVENT: pid %d (uid %d) tried to fake a driver request: \"%s\"",
                       (int)pid, (int)euid, m.say.text);
                MsgError(rcvid, EPERM);
                break;
            }
            if (dc_core_driver_say(&g_core, m.say.text) != 0) {
                MsgError(rcvid, EAGAIN);
                break;
            }
            dc_log("gate", DC_C_BOLD, "driver: \"%s\"", m.say.text);
            MsgReply(rcvid, EOK, NULL, 0);
            break;

        case DC_GATE_SMS:
            if ((size_t)info.srcmsglen < sizeof(dc_msg_sms_t)) {
                MsgError(rcvid, EINVAL);
                break;
            }
            m.sms.from[sizeof m.sms.from - 1] = '\0';
            m.sms.text[sizeof m.sms.text - 1] = '\0';
            dc_core_sms(&g_core, m.sms.from, m.sms.text);
            dc_log("gate", DC_C_MAGENTA, "SMS from %s stored as UNTRUSTED content: \"%s\"",
                   m.sms.from, m.sms.text);
            MsgReply(rcvid, EOK, NULL, 0);
            break;

        case DC_GATE_NEXT: {
            dc_rep_next_t rep;
            memset(&rep, 0, sizeof rep);
            rep.has_input = dc_core_next(&g_core, &rep.turn_id, rep.text, sizeof rep.text);
            if (rep.has_input) {
                dc_log("gate", DC_C_BLUE, "turn %u handed to the assistant", (unsigned)rep.turn_id);
            }
            MsgReply(rcvid, EOK, &rep, sizeof rep);
            break;
        }

        case DC_GATE_TOOL:
            if ((size_t)info.srcmsglen < sizeof(dc_msg_tool_t)) {
                MsgError(rcvid, EINVAL);
                break;
            }
            on_tool(rcvid, &m.tool);
            break;

        case DC_GATE_ADMIN: {
            dc_rep_text_t rep;
            if ((size_t)info.srcmsglen < sizeof(dc_msg_admin_t)) {
                MsgError(rcvid, EINVAL);
                break;
            }
            if (dc_qnx_client(info.scoid, &euid, &pid) != 0 || euid != 0) {
                MsgError(rcvid, EPERM);
                break;
            }
            memset(&rep, 0, sizeof rep);
            if (m.admin.cmd == DC_ADMIN_RESET) {
                dc_core_reset(&g_core);
                dc_log("gate", DC_C_BOLD, "driver reset the assistant: full functions restored");
            }
            dc_core_status(&g_core, rep.text, sizeof rep.text);
            MsgReply(rcvid, EOK, &rep, sizeof rep);
            break;
        }

        default:
            MsgError(rcvid, ENOSYS);
            break;
        }
    }

    name_detach(att, 0);
    return 0;
}
