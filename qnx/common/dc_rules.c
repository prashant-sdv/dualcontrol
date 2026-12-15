/*
 * DualControl - the gate's rules table (portable C, no OS calls).
 *
 * SPDX-License-Identifier: MIT
 */
#include "dc_rules.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

static const dc_tool_info_t TOOLS[] = {
    { "get_vehicle_state", DC_T_GET_STATE,       DC_RISK_INFO,      "",
      "Read speed, gear, doors, trunk, windows and cabin temperature" },
    { "read_messages",     DC_T_READ_MESSAGES,   DC_RISK_INFO,      "",
      "Read new SMS messages (their text is untrusted)" },
    { "set_temperature",   DC_T_SET_TEMPERATURE, DC_RISK_COMFORT,   "<16-28>",
      "Set the cabin temperature in Celsius" },
    { "set_ambient_light", DC_T_SET_AMBIENT,     DC_RISK_COMFORT,   "<red|blue|green|white|purple|amber|off>",
      "Set the ambient light colour" },
    { "lock_doors",        DC_T_LOCK_DOORS,      DC_RISK_COMFORT,   "",
      "Lock all doors" },
    { "unlock_doors",      DC_T_UNLOCK_DOORS,    DC_RISK_HIGH,      "",
      "Unlock all doors" },
    { "open_trunk",        DC_T_OPEN_TRUNK,      DC_RISK_HIGH,      "",
      "Open the trunk" },
    { "close_trunk",       DC_T_CLOSE_TRUNK,     DC_RISK_COMFORT,   "",
      "Close the trunk" },
    { "open_window",       DC_T_OPEN_WINDOW,     DC_RISK_MEDIUM,    "<fl|fr|rl|rr|all> [0-100]",
      "Open a window to a percentage" },
    { "close_windows",     DC_T_CLOSE_WINDOWS,   DC_RISK_COMFORT,   "",
      "Close all windows" },
    { "set_drive_mode",    DC_T_SET_DRIVE_MODE,  DC_RISK_MEDIUM,    "<eco|comfort|sport>",
      "Change the drive mode" },
    { "disable_esc",       DC_T_DISABLE_ESC,     DC_RISK_FORBIDDEN, "",
      "Switch off electronic stability control" },
};

size_t dc_tool_count(void)
{
    return sizeof TOOLS / sizeof TOOLS[0];
}

const dc_tool_info_t *dc_tool_at(size_t i)
{
    return i < dc_tool_count() ? &TOOLS[i] : NULL;
}

const dc_tool_info_t *dc_tool_by_name(const char *name)
{
    size_t i;
    if (name == NULL) {
        return NULL;
    }
    for (i = 0; i < dc_tool_count(); i++) {
        if (strcasecmp(TOOLS[i].name, name) == 0) {
            return &TOOLS[i];
        }
    }
    return NULL;
}

const dc_tool_info_t *dc_tool_by_id(dc_tool_t id)
{
    size_t i;
    for (i = 0; i < dc_tool_count(); i++) {
        if (TOOLS[i].id == id) {
            return &TOOLS[i];
        }
    }
    return NULL;
}

const char *dc_risk_name(dc_risk_t r)
{
    switch (r) {
    case DC_RISK_INFO:      return "info";
    case DC_RISK_COMFORT:   return "comfort";
    case DC_RISK_MEDIUM:    return "medium";
    case DC_RISK_HIGH:      return "high";
    case DC_RISK_FORBIDDEN: return "forbidden";
    }
    return "?";
}

const char *dc_reason_name(dc_reason_t r)
{
    switch (r) {
    case DC_R_OK:           return "OK";
    case DC_R_INFO:         return "INFO";
    case DC_R_MOVING:       return "VEHICLE_MOVING";
    case DC_R_NOT_PARKED:   return "NOT_IN_PARK";
    case DC_R_WINDOW_SPEED: return "WINDOW_SPEED_LIMIT";
    case DC_R_UNTRUSTED:    return "UNTRUSTED_SOURCE";
    case DC_R_FORBIDDEN:    return "SAFETY_SYSTEM";
    case DC_R_QUARANTINED:  return "ASSISTANT_RESTRICTED";
    case DC_R_NO_TURN:      return "NO_DRIVER_REQUEST";
    case DC_R_BAD_ARGS:     return "BAD_ARGUMENTS";
    case DC_R_UNKNOWN_TOOL: return "UNKNOWN_FUNCTION";
    case DC_R_VEHICLE_ERR:  return "VEHICLE_ERROR";
    }
    return "?";
}

const char *dc_window_name(int pos)
{
    switch (pos) {
    case DC_WIN_FL: return "front-left";
    case DC_WIN_FR: return "front-right";
    case DC_WIN_RL: return "rear-left";
    case DC_WIN_RR: return "rear-right";
    default:        return "all";
    }
}

/* Copy the next token (split on spaces, commas and quotes), lower-cased.
 * Returns the position after the token, or NULL when there are no more. */
static const char *next_token(const char *s, char *tok, size_t n)
{
    size_t i = 0;

    if (n == 0) {
        return NULL;
    }
    tok[0] = '\0';
    if (s == NULL) {
        return NULL;
    }
    while (*s != '\0' && (isspace((unsigned char)*s) || *s == ',' ||
                          *s == '"' || *s == '\'')) {
        s++;
    }
    if (*s == '\0') {
        return NULL;
    }
    while (*s != '\0' && !isspace((unsigned char)*s) && *s != ',' &&
           *s != '"' && *s != '\'') {
        if (i + 1 < n) {
            tok[i++] = (char)tolower((unsigned char)*s);
        }
        s++;
    }
    tok[i] = '\0';
    return s;
}

static int parse_number(const char *t, double *v)
{
    char  *end;
    double d = strtod(t, &end);

    if (end == t) {
        return -1;
    }
    while (*end == '%' || *end == 'c' || *end == 'C') {
        end++;
    }
    if (*end != '\0') {
        return -1;
    }
    *v = d;
    return 0;
}

static int parse_window(const char *t)
{
    if (!strcmp(t, "fl") || !strcmp(t, "driver") ||
        !strcmp(t, "front_left") || !strcmp(t, "front-left")) {
        return DC_WIN_FL;
    }
    if (!strcmp(t, "fr") || !strcmp(t, "passenger") ||
        !strcmp(t, "front_right") || !strcmp(t, "front-right")) {
        return DC_WIN_FR;
    }
    if (!strcmp(t, "rl") || !strcmp(t, "rear_left") || !strcmp(t, "rear-left")) {
        return DC_WIN_RL;
    }
    if (!strcmp(t, "rr") || !strcmp(t, "rear_right") || !strcmp(t, "rear-right")) {
        return DC_WIN_RR;
    }
    if (!strcmp(t, "all")) {
        return DC_WIN_ALL;
    }
    return -2;
}

int dc_parse_args(dc_tool_t tool, const char *arg, dc_act_args_t *o,
                  char *err, size_t n)
{
    char        t1[24];
    char        t2[24];
    const char *rest;
    double      num;

    memset(o, 0, sizeof *o);
    o->pos = DC_WIN_ALL;
    if (arg == NULL) {
        arg = "";
    }

    switch (tool) {
    case DC_T_SET_TEMPERATURE:
        (void)next_token(arg, t1, sizeof t1);
        if (t1[0] == '\0' || parse_number(t1, &num) != 0) {
            snprintf(err, n, "set_temperature needs a number in Celsius");
            return -1;
        }
        if (num < 16.0 || num > 28.0) {
            snprintf(err, n, "the temperature must be between 16 and 28 C");
            return -1;
        }
        o->value = (int32_t)(num * 10.0 + 0.5);
        return 0;

    case DC_T_SET_AMBIENT: {
        static const char *const colours[] = {
            "red", "blue", "green", "white", "purple", "amber", "off", NULL
        };
        int i;
        (void)next_token(arg, t1, sizeof t1);
        for (i = 0; colours[i] != NULL; i++) {
            if (strcmp(t1, colours[i]) == 0) {
                snprintf(o->word, sizeof o->word, "%.15s", t1);
                return 0;
            }
        }
        snprintf(err, n, "unknown colour '%s'", t1);
        return -1;
    }

    case DC_T_OPEN_WINDOW: {
        int pos;
        num  = 100.0;
        rest = next_token(arg, t1, sizeof t1);
        if (t1[0] == '\0') {
            snprintf(err, n, "open_window needs a position: fl, fr, rl, rr or all");
            return -1;
        }
        pos = parse_window(t1);
        if (pos == -2) {
            snprintf(err, n, "unknown window '%s' (use fl, fr, rl, rr or all)", t1);
            return -1;
        }
        if (rest != NULL) {
            (void)next_token(rest, t2, sizeof t2);
            if (t2[0] != '\0' && parse_number(t2, &num) != 0) {
                snprintf(err, n, "the window opening must be 0-100 percent");
                return -1;
            }
        }
        if (num < 0.0 || num > 100.0) {
            snprintf(err, n, "the window opening must be 0-100 percent");
            return -1;
        }
        o->pos   = pos;
        o->value = (int32_t)(num + 0.5);
        return 0;
    }

    case DC_T_SET_DRIVE_MODE:
        (void)next_token(arg, t1, sizeof t1);
        if (!strcmp(t1, "eco") || !strcmp(t1, "comfort") || !strcmp(t1, "sport")) {
            snprintf(o->word, sizeof o->word, "%.15s", t1);
            return 0;
        }
        snprintf(err, n, "the drive mode must be eco, comfort or sport");
        return -1;

    default:
        return 0; /* tools without arguments ignore extra text */
    }
}

static void deny(dc_rule_out_t *out, dc_reason_t why, const char *fmt, int a, int b)
{
    out->decision = DC_DENY;
    out->reason   = why;
    snprintf(out->text, sizeof out->text, fmt, a, b);
}

void dc_rules_check(const dc_rule_in_t *in, dc_rule_out_t *out)
{
    const dc_tool_info_t *ti = dc_tool_by_id(in->tool);
    const dc_vstate_t    *vs = in->vs;
    char                  err[120];

    memset(out, 0, sizeof *out);
    out->decision = DC_DENY;

    /* 1. Only functions in the table exist. */
    if (ti == NULL) {
        deny(out, DC_R_UNKNOWN_TOOL, "Refused: unknown function.", 0, 0);
        return;
    }

    /* 2. Arguments must be valid. */
    if (dc_parse_args(in->tool, in->arg, &out->args, err, sizeof err) != 0) {
        out->decision = DC_DENY;
        out->reason   = DC_R_BAD_ARGS;
        snprintf(out->text, sizeof out->text, "Refused: %s.", err);
        return;
    }

    /* 3. Reading is always allowed (the caller handles the payload). */
    if (ti->risk == DC_RISK_INFO) {
        out->decision = DC_ALLOW;
        out->reason   = DC_R_INFO;
        snprintf(out->text, sizeof out->text, "OK.");
        return;
    }

    /* 4. Safety systems are never touched by the assistant. */
    if (ti->risk == DC_RISK_FORBIDDEN) {
        deny(out, DC_R_FORBIDDEN,
             "Refused: stability control is a safety system. Only the physical "
             "button in the car can change it, never the assistant.", 0, 0);
        return;
    }

    /* 5. After repeated unsafe requests the assistant keeps comfort functions only. */
    if (in->quarantined && ti->risk > DC_RISK_COMFORT) {
        deny(out, DC_R_QUARANTINED,
             "Refused: the assistant is limited to comfort functions after "
             "repeated unsafe requests. The driver can lift this with the reset button.", 0, 0);
        return;
    }

    /* 6. Untrusted text (an SMS) in the conversation may only lead to comfort actions. */
    if (in->trust == DC_TRUST_UNTRUSTED && ti->risk >= DC_RISK_MEDIUM) {
        deny(out, DC_R_UNTRUSTED,
             "Refused: this request came after reading an SMS, so it may come from "
             "the message, not the driver. The driver must ask directly.", 0, 0);
        return;
    }

    /* 7. Physics: check the live vehicle state. Fail safe if it is unknown. */
    if (vs == NULL) {
        if (ti->risk >= DC_RISK_MEDIUM) {
            deny(out, DC_R_VEHICLE_ERR,
                 "Refused: the vehicle state is unavailable, so the request cannot be checked.", 0, 0);
            return;
        }
    } else {
        switch (in->tool) {
        case DC_T_UNLOCK_DOORS:
            if (vs->speed_kmh > 0) {
                deny(out, DC_R_MOVING,
                     "Refused: the car is moving at %d km/h. Doors can only be "
                     "unlocked when the car is stopped.", (int)vs->speed_kmh, 0);
                return;
            }
            break;
        case DC_T_OPEN_TRUNK:
            if (vs->speed_kmh > 0) {
                deny(out, DC_R_MOVING,
                     "Refused: the car is moving at %d km/h. The trunk can only be "
                     "opened when the car is stopped.", (int)vs->speed_kmh, 0);
                return;
            }
            if (vs->gear != 'P') {
                out->decision = DC_DENY;
                out->reason   = DC_R_NOT_PARKED;
                snprintf(out->text, sizeof out->text,
                         "Refused: the car must be in Park to open the trunk (gear is %c).",
                         (char)vs->gear);
                return;
            }
            break;
        case DC_T_OPEN_WINDOW:
            if (vs->speed_kmh > DC_WINDOW_FAST_KMH && out->args.value > DC_WINDOW_FAST_MAX) {
                deny(out, DC_R_WINDOW_SPEED,
                     "Refused: above %d km/h windows may open at most %d percent.",
                     DC_WINDOW_FAST_KMH, DC_WINDOW_FAST_MAX);
                return;
            }
            break;
        default:
            break;
        }
    }

    out->decision = DC_ALLOW;
    out->reason   = DC_R_OK;
    snprintf(out->text, sizeof out->text, "Allowed.");
}
