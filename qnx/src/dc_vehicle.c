/*
 * dc_vehicle - simulated vehicle body controller (doors, trunk, windows, ...).
 *
 * Registers /dev/name/local/dc_vehicle and serves three messages:
 *   DC_VEH_GET    read the live state (anyone who can connect)
 *   DC_VEH_ACT    move an actuator   (trusted services only)
 *   DC_VEH_DRIVE  pedals/gear lever  (trusted services only)
 *
 * Two independent locks protect the actuators:
 *   1. QNX security policy (when enabled): processes of the AI's type cannot
 *      even connect to this channel - the kernel refuses ConnectAttach().
 *   2. Kernel-verified identity: for every actuation we ask the kernel who the
 *      sender really is (ConnectClientInfo) and only accept trusted services.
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

#include "dc_msg.h"
#include "dc_qnx.h"
#include "dc_rules.h"
#include "dc_util.h"
#include "dc_vehicle_model.h"

static void usage(void)
{
    fprintf(stderr,
            "usage: dc_vehicle [-p priority] [-n]\n"
            "  -p  real-time FIFO priority (default 30, 0 = leave as is)\n"
            "  -n  no colours\n");
}

static void dash(const dc_vstate_t *s)
{
    char line[256];
    dc_vmodel_dash(s, line, sizeof line);
    dc_log("car ", DC_C_CYAN, "%s", line);
}

int main(int argc, char **argv)
{
    name_attach_t *att;
    dc_vstate_t    st;
    int            prio = 30;
    int            c;

    while ((c = getopt(argc, argv, "p:nh")) != -1) {
        switch (c) {
        case 'p': prio = atoi(optarg); break;
        case 'n': dc_log_color(0);      break;
        default:  usage();              return 1;
        }
    }

    att = name_attach(NULL, DC_VEHICLE_NAME, 0);
    if (att == NULL) {
        perror("dc_vehicle: name_attach");
        return 1;
    }
    if (prio > 0 && dc_qnx_set_prio(prio) != 0) {
        dc_log("car ", DC_C_YELLOW, "could not set priority %d", prio);
    }

    dc_vmodel_init(&st);
    dc_log("car ", DC_C_BOLD, "vehicle controller ready: /dev/name/local/%s (pid %d, priority %d)",
           DC_VEHICLE_NAME, (int)getpid(), prio);
    dash(&st);

    for (;;) {
        dc_msg_any_t     m;
        struct _msg_info info;
        dc_rep_vehicle_t rep;
        rcvid_t          rcvid;

        rcvid = MsgReceive(att->chid, &m, sizeof m, &info);
        if (rcvid == -1) {
            if (errno == EINTR) {
                continue;
            }
            perror("dc_vehicle: MsgReceive");
            break;
        }
        if (dc_qnx_system_msg(rcvid, &m)) {
            continue;
        }

        memset(&rep, 0, sizeof rep);
        switch (m.hdr.type) {
        case DC_VEH_GET:
            rep.status = EOK;
            rep.st     = st;
            MsgReply(rcvid, EOK, &rep, sizeof rep);
            break;

        case DC_VEH_ACT:
        case DC_VEH_DRIVE: {
            uid_t  euid = (uid_t)-1;
            pid_t  pid  = -1;
            size_t need = (m.hdr.type == DC_VEH_ACT) ? sizeof(dc_msg_vact_t)
                                                     : sizeof(dc_msg_vdrive_t);
            int    rc;

            if ((size_t)info.srcmsglen < need) {
                MsgError(rcvid, EINVAL);
                break;
            }
            /* Lock 2: ask the kernel who is calling. Only root services
             * (the gate and the driver's own controls) may move anything. */
            if (dc_qnx_client(info.scoid, &euid, &pid) != 0 || euid != 0) {
                dc_log("car ", DC_C_RED,
                       "REFUSED %s from pid %d (uid %d): the kernel says this is not a "
                       "trusted vehicle service",
                       m.hdr.type == DC_VEH_ACT ? "actuation" : "drive command",
                       (int)pid, (int)euid);
                MsgError(rcvid, EPERM);
                break;
            }

            if (m.hdr.type == DC_VEH_ACT) {
                m.vact.args.word[sizeof m.vact.args.word - 1] = '\0';
                rc = dc_vmodel_apply(&st, (dc_tool_t)m.vact.tool, &m.vact.args,
                                     rep.msg, sizeof rep.msg);
            } else {
                rc = dc_vmodel_drive(&st, (int)m.vdrive.speed_kmh, (int)m.vdrive.gear,
                                     rep.msg, sizeof rep.msg);
            }
            rep.status = (rc == 0) ? EOK : EINVAL;
            rep.st     = st;
            if (rc == 0) {
                dc_log("car ", DC_C_GREEN, "%s", rep.msg);
                dash(&st);
            } else {
                dc_log("car ", DC_C_YELLOW, "rejected: %s", rep.msg);
            }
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
