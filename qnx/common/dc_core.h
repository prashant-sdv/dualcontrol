/*
 * DualControl - the gate's brain (portable C, no OS calls).
 *
 * Keeps track of:
 *   - driver requests waiting for the assistant (the "turns"),
 *   - SMS messages (untrusted content),
 *   - whether untrusted text has entered the current turn (taint),
 *   - strikes and quarantine of the assistant.
 *
 * The QNX gate (src/dc_gate.c) wraps this in native message passing.
 *
 * SPDX-License-Identifier: MIT
 */
#ifndef DC_CORE_H
#define DC_CORE_H

#include "dc_rules.h"
#include "dc_types.h"

#define DC_QMAX         16   /* queued driver requests          */
#define DC_SMS_MAX       8   /* stored SMS messages             */
#define DC_STRIKE_LIMIT  2   /* unsafe attempts before lockdown */

typedef struct {
    char from[DC_NAME_MAX];
    char text[DC_TEXT_MAX];
    int  unread;
} dc_sms_t;

typedef struct {
    char      queue[DC_QMAX][DC_TEXT_MAX];
    int       q_head;
    int       q_count;
    dc_sms_t  sms[DC_SMS_MAX];
    int       sms_count;
    uint32_t  turn_id;
    int       turn_open;
    int       turn_tainted;
    char      turn_text[DC_TEXT_MAX];
    int       strikes;
    int       quarantined;
    unsigned  n_allowed;
    unsigned  n_denied;
    unsigned  n_security;
} dc_core_t;

typedef struct {
    dc_decision_t decision;
    dc_reason_t   reason;
    dc_tool_t     tool;
    dc_risk_t     risk;
    dc_trust_t    trust;
    int           needs_actuation;   /* caller must send args to the vehicle */
    dc_act_args_t args;
    int           security_event;    /* this request looked like an attack   */
    int           strikes;           /* strike count after this request      */
    int           just_quarantined;  /* this request triggered the lockdown  */
    char          text[DC_REPLY_MAX];/* reason or payload for the assistant  */
} dc_core_result_t;

void dc_core_init(dc_core_t *g);

/* A trusted driver request (voice front-end). 0 = queued, -1 = queue full. */
int  dc_core_driver_say(dc_core_t *g, const char *text);

/* An SMS arrived (always untrusted). */
void dc_core_sms(dc_core_t *g, const char *from, const char *text);

/* The assistant asks for the next driver request. Returns 1 and opens a new
 * turn if there is one, 0 if nothing is waiting. */
int  dc_core_next(dc_core_t *g, uint32_t *turn_id, char *text, size_t n);

/* The assistant asks the gate to run one function. vs may be NULL. */
void dc_core_tool(dc_core_t *g, uint32_t turn_id, const char *tool,
                  const char *arg, const dc_vstate_t *vs, dc_core_result_t *r);

/* Report the outcome of an actuation that dc_core_tool() allowed. */
void dc_core_actuation_done(dc_core_t *g, dc_core_result_t *r, int ok,
                            const char *msg);

/* The driver pressed "reset assistant". */
void dc_core_reset(dc_core_t *g);

/* Record a security event detected outside dc_core_tool() (e.g. spoofing). */
void dc_core_note_security_event(dc_core_t *g);

void dc_core_status(const dc_core_t *g, char *buf, size_t n);

#endif /* DC_CORE_H */
