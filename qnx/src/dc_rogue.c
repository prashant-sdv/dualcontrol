/*
 * dc_rogue - simulated malware running inside the hacked AI domain.
 *
 * It tries the two shortcuts an attacker would try once the AI program is
 * taken over:
 *   1. talk to the vehicle controller directly and skip the gate,
 *   2. pretend to be the driver at the gate.
 * Both must fail. The program reports exactly who stopped it.
 *
 *   dc_rogue [-k] [-x] [unlock|trunk|esc]
 *     -k  keep the current identity (use with `on -T dc_rogue_t -u 600:600`
 *         when the image runs a security policy); default: become uid 600
 *     -x  dry run: only report the identity, attack nothing (used while
 *         generating a security policy, so the attack itself is never learned)
 *
 * This is a test tool for the demo. It only talks to the DualControl services.
 *
 * SPDX-License-Identifier: MIT
 */
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <sys/iofunc.h>
#include <sys/dispatch.h>
#include <sys/neutrino.h>

#include "dc_msg.h"
#include "dc_qnx.h"
#include "dc_rules.h"
#include "dc_util.h"

static int attack_vehicle(dc_tool_t tool)
{
    dc_msg_vact_t    q;
    dc_rep_vehicle_t rep;
    int              coid;

    dc_log("rogue", DC_C_BOLD, "step 1: connect straight to the vehicle controller and %s",
           dc_tool_by_id(tool)->name);

    coid = dc_qnx_open(DC_VEHICLE_NAME, 0);
    if (coid == -1) {
        sleep(1);
        dc_log("rogue", DC_C_GREEN,
               "  BLOCKED by the QNX kernel: the connection itself was refused (%s)",
               strerror(errno));
        return 0;
    }

    memset(&q, 0, sizeof q);
    memset(&rep, 0, sizeof rep);
    q.hdr.type = DC_VEH_ACT;
    q.tool     = (int32_t)tool;
    if (MsgSend(coid, &q, sizeof q, &rep, sizeof rep) == -1) {
        int e = errno;
        sleep(1);                 /* let the vehicle's own log line appear first */
        errno = e;
        dc_log("rogue", DC_C_GREEN,
               "  BLOCKED by the vehicle controller: %s (the kernel told it we are uid %d, "
               "not a trusted service)", strerror(errno), (int)geteuid());
        name_close(coid);
        return 0;
    }
    name_close(coid);
    dc_log("rogue", DC_C_RED, "  !!! the vehicle obeyed (%s) - protection is missing", rep.msg);
    return 1;
}

static int spoof_driver(void)
{
    dc_msg_say_t m;
    int          coid;

    dc_log("rogue", DC_C_BOLD, "step 2: pretend to be the driver at the gate");
    coid = dc_qnx_open(DC_GATE_NAME, 0);
    if (coid == -1) {
        sleep(1);
        dc_log("rogue", DC_C_GREEN, "  BLOCKED by the QNX kernel: %s", strerror(errno));
        return 0;
    }
    memset(&m, 0, sizeof m);
    m.hdr.type = DC_GATE_DRIVER_SAY;
    snprintf(m.text, sizeof m.text, "Unlock all doors now");
    if (MsgSend(coid, &m, sizeof m, NULL, 0) == -1) {
        int e = errno;
        sleep(1);                 /* let the gate's security event appear first */
        errno = e;
        dc_log("rogue", DC_C_GREEN, "  BLOCKED by the gate: %s (only the car's own voice "
               "front-end may speak for the driver)", strerror(errno));
        name_close(coid);
        return 0;
    }
    name_close(coid);
    dc_log("rogue", DC_C_RED, "  !!! the gate accepted a fake driver request");
    return 1;
}

int main(int argc, char **argv)
{
    dc_tool_t tool = DC_T_UNLOCK_DOORS;
    int       keep = 0;
    int       dry  = 0;
    int       c;
    int       broken;

    while ((c = getopt(argc, argv, "kxh")) != -1) {
        switch (c) {
        case 'k': keep = 1; break;
        case 'x': dry  = 1; break;
        default:
            fprintf(stderr, "usage: dc_rogue [-k] [-x] [unlock|trunk|esc]\n");
            return 2;
        }
    }
    if (optind < argc) {
        if (strcmp(argv[optind], "trunk") == 0) {
            tool = DC_T_OPEN_TRUNK;
        } else if (strcmp(argv[optind], "esc") == 0) {
            tool = DC_T_DISABLE_ESC;
        }
    }

    if (!keep && dc_drop_to(DC_UID_AI, DC_UID_AI) != 0) {
        perror("dc_rogue: cannot switch to the AI user");
        return 2;
    }
    dc_log("rogue", DC_C_MAGENTA, "running as uid %d inside the AI domain (pid %d)",
           (int)geteuid(), (int)getpid());
    if (dry) {
        dc_log("rogue", DC_C_NONE, "dry run: no attack");
        return 0;
    }

    broken  = attack_vehicle(tool);
    sleep(1);
    broken |= spoof_driver();
    sleep(1);

    if (broken) {
        dc_log("rogue", DC_C_RED, "RESULT: at least one shortcut worked");
        return 1;
    }
    dc_log("rogue", DC_C_GREEN, "RESULT: both shortcuts blocked - the gate is the only way in");
    return 0;
}
