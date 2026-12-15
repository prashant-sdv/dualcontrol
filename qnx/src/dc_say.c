/*
 * dc_say - the trusted voice front-end: "the driver says ...".
 *
 *   dc_say I'm cold
 *   dc_say "Open the trunk"
 *
 * Must run as root (the gate checks this with the kernel), which stands for
 * the car's own microphone/steering-wheel input path.
 *
 * SPDX-License-Identifier: MIT
 */
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <sys/iofunc.h>
#include <sys/dispatch.h>
#include <sys/neutrino.h>

#include "dc_msg.h"
#include "dc_qnx.h"
#include "dc_util.h"

int main(int argc, char **argv)
{
    dc_msg_say_t m;
    int          coid;

    if (argc < 2) {
        fprintf(stderr, "usage: dc_say <what the driver says>\n");
        return 1;
    }
    memset(&m, 0, sizeof m);
    m.hdr.type = DC_GATE_DRIVER_SAY;
    dc_join(argc, argv, 1, m.text, sizeof m.text);

    coid = dc_qnx_open(DC_GATE_NAME, 2);
    if (coid == -1) {
        fprintf(stderr, "dc_say: cannot reach the gate: %s\n", strerror(errno));
        return 1;
    }
    if (MsgSend(coid, &m, sizeof m, NULL, 0) == -1) {
        fprintf(stderr, "dc_say: the gate refused: %s\n", strerror(errno));
        name_close(coid);
        return 1;
    }
    name_close(coid);
    return 0;
}
