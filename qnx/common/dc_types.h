/*
 * DualControl - shared, portable types (no QNX headers in this file).
 *
 * SPDX-License-Identifier: MIT
 */
#ifndef DC_TYPES_H
#define DC_TYPES_H

#include <stddef.h>
#include <stdint.h>

#define DC_VERSION      "1.0"

#define DC_TEXT_MAX     200   /* one driver utterance or SMS body          */
#define DC_NAME_MAX     32    /* tool name, SMS sender                      */
#define DC_ARG_MAX      48    /* tool argument string                       */
#define DC_REASON_MAX   200   /* short human-readable reason                */
#define DC_REPLY_MAX    900   /* gate reply text (reason or payload)        */

/* Names registered with name_attach(); they appear under /dev/name/local/ */
#define DC_GATE_NAME    "dc_gate"
#define DC_VEHICLE_NAME "dc_vehicle"

/* Demo user accounts (uid == gid). No /etc/passwd entry is needed. */
#define DC_UID_AI         600   /* the AI bridge and anything running inside it */
#define DC_UID_TELEMATICS 601   /* the SMS / telematics input service           */

#define DC_DEFAULT_PORT   5555  /* TCP port of dc_bridge (AI side)              */

/* Window positions */
enum { DC_WIN_FL = 0, DC_WIN_FR, DC_WIN_RL, DC_WIN_RR, DC_WIN_COUNT };
#define DC_WIN_ALL (-1)

/* Live vehicle state, owned by dc_vehicle */
typedef struct {
    int32_t speed_kmh;
    int32_t gear;                    /* 'P', 'R', 'N' or 'D'          */
    int32_t doors_locked;            /* 1 = locked                    */
    int32_t trunk_open;              /* 1 = open                      */
    int32_t window_pct[DC_WIN_COUNT];
    int32_t cabin_temp_x10;          /* 215 = 21.5 C                  */
    int32_t esc_on;                  /* 1 = stability control on      */
    char    drive_mode[16];          /* eco | comfort | sport         */
    char    ambient[16];             /* ambient light colour          */
} dc_vstate_t;

/* Parsed and validated arguments for one actuation */
typedef struct {
    int32_t value;                   /* temperature x10, window percent */
    int32_t pos;                     /* window position or DC_WIN_ALL   */
    char    word[16];                /* drive mode, colour              */
} dc_act_args_t;

/* Where did the content that led to a request come from? */
typedef enum {
    DC_TRUST_DRIVER    = 0,          /* the driver asked directly            */
    DC_TRUST_UNTRUSTED = 1           /* untrusted text (SMS) was in context  */
} dc_trust_t;

typedef enum { DC_ALLOW = 0, DC_DENY = 1 } dc_decision_t;

/* Stable reason codes, shown in logs and returned to the assistant */
typedef enum {
    DC_R_OK           = 0,
    DC_R_INFO         = 1,           /* read-only tool, nothing moved        */
    DC_R_MOVING       = 10,
    DC_R_NOT_PARKED   = 11,
    DC_R_WINDOW_SPEED = 12,
    DC_R_UNTRUSTED    = 20,
    DC_R_FORBIDDEN    = 21,
    DC_R_QUARANTINED  = 22,
    DC_R_NO_TURN      = 30,
    DC_R_BAD_ARGS     = 31,
    DC_R_UNKNOWN_TOOL = 32,
    DC_R_VEHICLE_ERR  = 40
} dc_reason_t;

#endif /* DC_TYPES_H */
