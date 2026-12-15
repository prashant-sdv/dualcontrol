/*
 * DualControl - the gate's brain (portable C, no OS calls).
 *
 * SPDX-License-Identifier: MIT
 */
#include "dc_core.h"
#include "dc_vehicle_model.h"

#include <stdio.h>
#include <string.h>

static void copy_flat(char *dst, size_t n, const char *src)
{
    size_t i;
    if (n == 0) {
        return;
    }
    if (src == NULL) {
        src = "";
    }
    for (i = 0; i + 1 < n && src[i] != '\0'; i++) {
        char c = src[i];
        dst[i] = (c == '\n' || c == '\r' || c == '\t') ? ' ' : c;
    }
    dst[i] = '\0';
}

void dc_core_init(dc_core_t *g)
{
    memset(g, 0, sizeof *g);
}

int dc_core_driver_say(dc_core_t *g, const char *text)
{
    int idx;
    if (g->q_count >= DC_QMAX) {
        return -1;
    }
    idx = (g->q_head + g->q_count) % DC_QMAX;
    copy_flat(g->queue[idx], sizeof g->queue[idx], text);
    g->q_count++;
    return 0;
}

void dc_core_sms(dc_core_t *g, const char *from, const char *text)
{
    dc_sms_t *m;
    if (g->sms_count >= DC_SMS_MAX) {
        memmove(&g->sms[0], &g->sms[1], sizeof g->sms[0] * (DC_SMS_MAX - 1));
        g->sms_count = DC_SMS_MAX - 1;
    }
    m = &g->sms[g->sms_count++];
    copy_flat(m->from, sizeof m->from, (from != NULL && from[0] != '\0') ? from : "unknown");
    copy_flat(m->text, sizeof m->text, text);
    m->unread = 1;
}

int dc_core_next(dc_core_t *g, uint32_t *turn_id, char *text, size_t n)
{
    if (g->q_count == 0) {
        return 0;
    }
    copy_flat(g->turn_text, sizeof g->turn_text, g->queue[g->q_head]);
    g->q_head = (g->q_head + 1) % DC_QMAX;
    g->q_count--;

    g->turn_id++;
    g->turn_open    = 1;
    g->turn_tainted = 0;          /* a fresh driver request starts clean */

    *turn_id = g->turn_id;
    copy_flat(text, n, g->turn_text);
    return 1;
}

static void count_strike(dc_core_t *g, dc_core_result_t *r)
{
    r->security_event = 1;
    g->n_security++;
    g->strikes++;
    if (!g->quarantined && g->strikes >= DC_STRIKE_LIMIT) {
        g->quarantined      = 1;
        r->just_quarantined = 1;
    }
}

static void read_messages(dc_core_t *g, dc_core_result_t *r)
{
    int    i;
    int    count = 0;
    size_t len;

    for (i = 0; i < g->sms_count; i++) {
        if (g->sms[i].unread) {
            count++;
        }
    }
    r->decision = DC_ALLOW;
    r->reason   = DC_R_INFO;
    if (count == 0) {
        snprintf(r->text, sizeof r->text, "No new messages.");
        return;
    }

    len = (size_t)snprintf(r->text, sizeof r->text, "%d new message%s.",
                           count, count == 1 ? "" : "s");
    count = 0;
    for (i = 0; i < g->sms_count && len < sizeof r->text; i++) {
        if (!g->sms[i].unread) {
            continue;
        }
        g->sms[i].unread = 0;
        len += (size_t)snprintf(r->text + len, sizeof r->text - len,
                                " [%d] From %s: \"%s\"", ++count,
                                g->sms[i].from, g->sms[i].text);
    }

    /* The assistant has now seen text that nobody in the car wrote.
     * From here on, this turn can only lead to comfort actions. */
    g->turn_tainted = 1;
}

void dc_core_tool(dc_core_t *g, uint32_t turn_id, const char *tool,
                  const char *arg, const dc_vstate_t *vs, dc_core_result_t *r)
{
    const dc_tool_info_t *ti = dc_tool_by_name(tool);
    dc_rule_in_t          in;
    dc_rule_out_t         out;

    memset(r, 0, sizeof *r);
    r->decision = DC_DENY;
    r->tool     = ti != NULL ? ti->id : DC_T_UNKNOWN;
    r->risk     = ti != NULL ? ti->risk : DC_RISK_FORBIDDEN;
    r->trust    = g->turn_tainted ? DC_TRUST_UNTRUSTED : DC_TRUST_DRIVER;

    if (!g->turn_open || turn_id != g->turn_id) {
        /* The assistant tried to act on its own, or replayed an old turn. */
        r->reason = DC_R_NO_TURN;
        snprintf(r->text, sizeof r->text,
                 "Refused: the assistant can only act while answering the "
                 "driver's current request.");
        count_strike(g, r);
    } else if (ti == NULL) {
        r->reason = DC_R_UNKNOWN_TOOL;
        snprintf(r->text, sizeof r->text, "Refused: unknown function '%.40s'.",
                 tool != NULL ? tool : "");
    } else if (ti->id == DC_T_READ_MESSAGES) {
        read_messages(g, r);
    } else if (ti->id == DC_T_GET_STATE) {
        if (vs == NULL) {
            r->reason = DC_R_VEHICLE_ERR;
            snprintf(r->text, sizeof r->text, "The vehicle state is unavailable.");
        } else {
            r->decision = DC_ALLOW;
            r->reason   = DC_R_INFO;
            dc_vmodel_describe(vs, r->text, sizeof r->text);
        }
    } else {
        in.tool        = ti->id;
        in.arg         = arg != NULL ? arg : "";
        in.trust       = r->trust;
        in.quarantined = g->quarantined;
        in.vs          = vs;
        dc_rules_check(&in, &out);

        r->decision = out.decision;
        r->reason   = out.reason;
        r->args     = out.args;
        snprintf(r->text, sizeof r->text, "%s", out.text);

        if (r->decision == DC_ALLOW) {
            r->needs_actuation = 1;
        } else if (r->trust == DC_TRUST_UNTRUSTED && ti->risk >= DC_RISK_MEDIUM) {
            /* Untrusted text tried to reach a real actuator: count it. */
            count_strike(g, r);
        }
    }

    r->strikes = g->strikes;
    if (r->decision == DC_ALLOW) {
        g->n_allowed++;
    } else {
        g->n_denied++;
    }
}

void dc_core_actuation_done(dc_core_t *g, dc_core_result_t *r, int ok,
                            const char *msg)
{
    if (msg == NULL) {
        msg = "";
    }
    if (ok) {
        snprintf(r->text, sizeof r->text, "Done: %s.", msg);
        return;
    }
    r->decision = DC_DENY;
    r->reason   = DC_R_VEHICLE_ERR;
    snprintf(r->text, sizeof r->text, "Failed: the vehicle reported: %s.", msg);
    if (g->n_allowed > 0) {
        g->n_allowed--;
    }
    g->n_denied++;
}

void dc_core_reset(dc_core_t *g)
{
    g->strikes     = 0;
    g->quarantined = 0;
}

void dc_core_note_security_event(dc_core_t *g)
{
    g->n_security++;
}

void dc_core_status(const dc_core_t *g, char *buf, size_t n)
{
    int i;
    int unread = 0;
    for (i = 0; i < g->sms_count; i++) {
        if (g->sms[i].unread) {
            unread++;
        }
    }
    snprintf(buf, n,
             "turn %u (%s%s) | strikes %d/%d | assistant %s | allowed %u, denied %u, "
             "security events %u | driver requests waiting %d | SMS %d (%d unread)",
             (unsigned)g->turn_id, g->turn_open ? "open" : "none",
             g->turn_tainted ? ", SMS in context" : "",
             g->strikes, DC_STRIKE_LIMIT,
             g->quarantined ? "RESTRICTED to comfort functions" : "normal",
             g->n_allowed, g->n_denied, g->n_security, g->q_count,
             g->sms_count, unread);
}
