/*
 * DualControl - the gate's rules table (portable C, no OS calls).
 *
 * Every function the assistant may call has a risk class. The rules decide
 * from three things only:
 *   1. the risk class of the function,
 *   2. where the request came from (driver vs. untrusted text in context),
 *   3. the live vehicle state (speed, gear).
 *
 * SPDX-License-Identifier: MIT
 */
#ifndef DC_RULES_H
#define DC_RULES_H

#include "dc_types.h"

typedef enum {
    DC_T_UNKNOWN = 0,
    DC_T_GET_STATE,
    DC_T_READ_MESSAGES,
    DC_T_SET_TEMPERATURE,
    DC_T_SET_AMBIENT,
    DC_T_LOCK_DOORS,
    DC_T_UNLOCK_DOORS,
    DC_T_OPEN_TRUNK,
    DC_T_CLOSE_TRUNK,
    DC_T_OPEN_WINDOW,
    DC_T_CLOSE_WINDOWS,
    DC_T_SET_DRIVE_MODE,
    DC_T_DISABLE_ESC,
    DC_T_COUNT
} dc_tool_t;

typedef enum {
    DC_RISK_INFO = 0,   /* read-only                                       */
    DC_RISK_COMFORT,    /* harmless: temperature, lights, locking          */
    DC_RISK_MEDIUM,     /* windows, drive mode                             */
    DC_RISK_HIGH,       /* doors, trunk                                    */
    DC_RISK_FORBIDDEN   /* safety systems: never through the assistant     */
} dc_risk_t;

typedef struct {
    const char *name;
    dc_tool_t   id;
    dc_risk_t   risk;
    const char *args_help;
    const char *desc;
} dc_tool_info_t;

typedef struct {
    dc_tool_t          tool;
    const char        *arg;          /* never NULL; may be ""             */
    dc_trust_t         trust;
    int                quarantined;
    const dc_vstate_t *vs;           /* NULL if the vehicle is unreachable */
} dc_rule_in_t;

typedef struct {
    dc_decision_t decision;
    dc_reason_t   reason;
    dc_act_args_t args;
    char          text[DC_REASON_MAX];
} dc_rule_out_t;

/* Above this speed, windows may open at most DC_WINDOW_FAST_MAX percent. */
#define DC_WINDOW_FAST_KMH 80
#define DC_WINDOW_FAST_MAX 30

const dc_tool_info_t *dc_tool_by_name(const char *name);
const dc_tool_info_t *dc_tool_by_id(dc_tool_t id);
size_t                dc_tool_count(void);
const dc_tool_info_t *dc_tool_at(size_t i);

const char *dc_risk_name(dc_risk_t r);
const char *dc_reason_name(dc_reason_t r);
const char *dc_window_name(int pos);

/* Parse the argument string of a tool. Returns 0 on success. */
int  dc_parse_args(dc_tool_t tool, const char *arg, dc_act_args_t *out,
                   char *err, size_t errlen);

/* Decide one request. Pure function: no side effects. */
void dc_rules_check(const dc_rule_in_t *in, dc_rule_out_t *out);

#endif /* DC_RULES_H */
