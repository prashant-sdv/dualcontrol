/*
 * DualControl - QNX native messages between the processes.
 *
 * All messages start with a 16-bit type, like QNX pulses and I/O messages,
 * so a server can tell them apart. Our types sit above _IO_MAX so they never
 * clash with the standard QNX I/O messages (e.g. _IO_CONNECT from name_open()).
 *
 * SPDX-License-Identifier: MIT
 */
#ifndef DC_MSG_H
#define DC_MSG_H

#include <sys/iomsg.h>
#include <sys/neutrino.h>

#include "dc_types.h"

#define DC_MSG_BASE (_IO_MAX + 0x100)

enum {
    /* to dc_gate */
    DC_GATE_DRIVER_SAY = DC_MSG_BASE + 1,  /* trusted voice front-end (root)  */
    DC_GATE_SMS,                           /* telematics: untrusted text      */
    DC_GATE_NEXT,                          /* AI bridge: next driver request  */
    DC_GATE_TOOL,                          /* AI bridge: please run a function*/
    DC_GATE_ADMIN,                         /* driver buttons: status / reset  */

    /* to dc_vehicle */
    DC_VEH_GET   = DC_MSG_BASE + 32,       /* read the live state             */
    DC_VEH_ACT,                            /* move an actuator (trusted only) */
    DC_VEH_DRIVE                           /* pedals and gear lever (root)    */
};

enum { DC_ADMIN_STATUS = 1, DC_ADMIN_RESET = 2 };

typedef struct {
    uint16_t type;
    uint16_t subtype;
} dc_hdr_t;

/* ---- gate ---- */
typedef struct { dc_hdr_t hdr; char text[DC_TEXT_MAX]; }                       dc_msg_say_t;
typedef struct { dc_hdr_t hdr; char from[DC_NAME_MAX]; char text[DC_TEXT_MAX]; } dc_msg_sms_t;
typedef struct { dc_hdr_t hdr; }                                               dc_msg_next_t;
typedef struct { int32_t has_input; uint32_t turn_id; char text[DC_TEXT_MAX]; } dc_rep_next_t;
typedef struct {
    dc_hdr_t hdr;
    uint32_t turn_id;
    char     tool[DC_NAME_MAX];
    char     arg[DC_ARG_MAX];
} dc_msg_tool_t;
typedef struct { int32_t decision; int32_t reason; char text[DC_REPLY_MAX]; } dc_rep_tool_t;
typedef struct { dc_hdr_t hdr; int32_t cmd; }                                  dc_msg_admin_t;
typedef struct { char text[DC_REPLY_MAX]; }                                    dc_rep_text_t;

/* ---- vehicle ---- */
typedef struct { dc_hdr_t hdr; }                                   dc_msg_vget_t;
typedef struct { dc_hdr_t hdr; int32_t tool; dc_act_args_t args; } dc_msg_vact_t;
typedef struct { dc_hdr_t hdr; int32_t speed_kmh; int32_t gear; }  dc_msg_vdrive_t;
typedef struct { int32_t status; char msg[120]; dc_vstate_t st; }  dc_rep_vehicle_t;

/* Receive buffer big enough for anything that can arrive, including pulses. */
typedef union {
    struct _pulse   pulse;
    dc_hdr_t        hdr;
    dc_msg_say_t    say;
    dc_msg_sms_t    sms;
    dc_msg_next_t   next;
    dc_msg_tool_t   tool;
    dc_msg_admin_t  admin;
    dc_msg_vget_t   vget;
    dc_msg_vact_t   vact;
    dc_msg_vdrive_t vdrive;
} dc_msg_any_t;

#endif /* DC_MSG_H */
