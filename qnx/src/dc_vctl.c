/*
 * dc_vctl - the driver's own controls (pedals, gear lever, buttons).
 *
 *   dc_vctl drive 80 [D]   accelerate to 80 km/h (gear D by default)
 *   dc_vctl park           stop and select P
 *   dc_vctl status         print the vehicle state
 *   dc_vctl gate           print the gate status (strikes, turns, ...)
 *   dc_vctl reset          press "reset assistant" (lifts the restriction)
 *
 * SPDX-License-Identifier: MIT
 */
#include <ctype.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/iofunc.h>
#include <sys/dispatch.h>
#include <sys/neutrino.h>

#include "dc_msg.h"
#include "dc_qnx.h"
#include "dc_util.h"
#include "dc_vehicle_model.h"

static int usage(void)
{
    fprintf(stderr,
            "usage:\n"
            "  dc_vctl drive <km/h> [P|R|N|D]\n"
            "  dc_vctl park\n"
            "  dc_vctl status\n"
            "  dc_vctl gate\n"
            "  dc_vctl reset\n");
    return 1;
}

static int call(const char *name, const void *msg, size_t len, void *rep, size_t rlen)
{
    int  coid = dc_qnx_open(name, 2);
    long rc;

    if (coid == -1) {
        fprintf(stderr, "dc_vctl: cannot reach %s: %s\n", name, strerror(errno));
        return -1;
    }
    rc = MsgSend(coid, msg, len, rep, rlen);
    if (rc == -1) {
        fprintf(stderr, "dc_vctl: %s refused: %s\n", name, strerror(errno));
    }
    name_close(coid);
    return rc == -1 ? -1 : 0;
}

static int drive(int speed, int gear)
{
    dc_msg_vdrive_t  q;
    dc_rep_vehicle_t rep;

    memset(&q, 0, sizeof q);
    memset(&rep, 0, sizeof rep);
    q.hdr.type  = DC_VEH_DRIVE;
    q.speed_kmh = speed;
    q.gear      = gear;
    if (call(DC_VEHICLE_NAME, &q, sizeof q, &rep, sizeof rep) != 0) {
        return 1;
    }
    if (rep.status != EOK) {
        fprintf(stderr, "dc_vctl: %s\n", rep.msg);
        return 1;
    }
    printf("%s\n", rep.msg);
    return 0;
}

static int admin(int cmd)
{
    dc_msg_admin_t q;
    dc_rep_text_t  rep;

    memset(&q, 0, sizeof q);
    memset(&rep, 0, sizeof rep);
    q.hdr.type = DC_GATE_ADMIN;
    q.cmd      = cmd;
    if (call(DC_GATE_NAME, &q, sizeof q, &rep, sizeof rep) != 0) {
        return 1;
    }
    rep.text[sizeof rep.text - 1] = '\0';
    printf("%s\n", rep.text);
    return 0;
}

int main(int argc, char **argv)
{
    if (argc < 2) {
        return usage();
    }

    if (strcmp(argv[1], "drive") == 0) {
        int speed;
        int gear;
        if (argc < 3) {
            return usage();
        }
        speed = atoi(argv[2]);
        gear  = (argc >= 4) ? toupper((unsigned char)argv[3][0]) : (speed > 0 ? 'D' : 'P');
        return drive(speed, gear);
    }
    if (strcmp(argv[1], "park") == 0) {
        return drive(0, 'P');
    }
    if (strcmp(argv[1], "status") == 0) {
        dc_msg_vget_t    q;
        dc_rep_vehicle_t rep;
        char             text[400];

        memset(&q, 0, sizeof q);
        memset(&rep, 0, sizeof rep);
        q.hdr.type = DC_VEH_GET;
        if (call(DC_VEHICLE_NAME, &q, sizeof q, &rep, sizeof rep) != 0) {
            return 1;
        }
        dc_vmodel_describe(&rep.st, text, sizeof text);
        printf("%s\n", text);
        return 0;
    }
    if (strcmp(argv[1], "gate") == 0) {
        return admin(DC_ADMIN_STATUS);
    }
    if (strcmp(argv[1], "reset") == 0) {
        return admin(DC_ADMIN_RESET);
    }
    return usage();
}
