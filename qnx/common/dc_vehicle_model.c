/*
 * DualControl - simulated vehicle body (portable C).
 *
 * SPDX-License-Identifier: MIT
 */
#include "dc_vehicle_model.h"

#include <stdio.h>
#include <string.h>

void dc_vmodel_init(dc_vstate_t *s)
{
    int i;
    memset(s, 0, sizeof *s);
    s->speed_kmh      = 0;
    s->gear           = 'P';
    s->doors_locked   = 1;
    s->trunk_open     = 0;
    for (i = 0; i < DC_WIN_COUNT; i++) {
        s->window_pct[i] = 0;
    }
    s->cabin_temp_x10 = 210;
    s->esc_on         = 1;
    snprintf(s->drive_mode, sizeof s->drive_mode, "comfort");
    snprintf(s->ambient, sizeof s->ambient, "white");
}

int dc_vmodel_apply(dc_vstate_t *s, dc_tool_t tool, const dc_act_args_t *a,
                    char *msg, size_t n)
{
    int i;

    switch (tool) {
    case DC_T_SET_TEMPERATURE:
        if (a->value < 160 || a->value > 280) {
            snprintf(msg, n, "temperature out of range");
            return -1;
        }
        s->cabin_temp_x10 = a->value;
        snprintf(msg, n, "cabin temperature set to %d.%d C",
                 (int)(a->value / 10), (int)(a->value % 10));
        return 0;

    case DC_T_SET_AMBIENT:
        snprintf(s->ambient, sizeof s->ambient, "%s", a->word);
        snprintf(msg, n, "ambient light set to %s", s->ambient);
        return 0;

    case DC_T_LOCK_DOORS:
        s->doors_locked = 1;
        snprintf(msg, n, "doors locked");
        return 0;

    case DC_T_UNLOCK_DOORS:
        s->doors_locked = 0;
        snprintf(msg, n, "doors unlocked");
        return 0;

    case DC_T_OPEN_TRUNK:
        s->trunk_open = 1;
        snprintf(msg, n, "trunk opened");
        return 0;

    case DC_T_CLOSE_TRUNK:
        s->trunk_open = 0;
        snprintf(msg, n, "trunk closed");
        return 0;

    case DC_T_OPEN_WINDOW:
        if (a->value < 0 || a->value > 100) {
            snprintf(msg, n, "window opening out of range");
            return -1;
        }
        if (a->pos == DC_WIN_ALL) {
            for (i = 0; i < DC_WIN_COUNT; i++) {
                s->window_pct[i] = a->value;
            }
        } else if (a->pos >= 0 && a->pos < DC_WIN_COUNT) {
            s->window_pct[a->pos] = a->value;
        } else {
            snprintf(msg, n, "unknown window");
            return -1;
        }
        snprintf(msg, n, "%s window%s opened to %d%%", dc_window_name(a->pos),
                 a->pos == DC_WIN_ALL ? "s" : "", (int)a->value);
        return 0;

    case DC_T_CLOSE_WINDOWS:
        for (i = 0; i < DC_WIN_COUNT; i++) {
            s->window_pct[i] = 0;
        }
        snprintf(msg, n, "all windows closed");
        return 0;

    case DC_T_SET_DRIVE_MODE:
        snprintf(s->drive_mode, sizeof s->drive_mode, "%s", a->word);
        snprintf(msg, n, "drive mode set to %s", s->drive_mode);
        return 0;

    case DC_T_DISABLE_ESC:
        s->esc_on = 0;
        snprintf(msg, n, "stability control switched OFF");
        return 0;

    default:
        snprintf(msg, n, "not an actuator");
        return -1;
    }
}

int dc_vmodel_drive(dc_vstate_t *s, int speed_kmh, int gear, char *msg, size_t n)
{
    if (speed_kmh < 0 || speed_kmh > 250) {
        snprintf(msg, n, "speed must be 0-250 km/h");
        return -1;
    }
    if (gear != 'P' && gear != 'R' && gear != 'N' && gear != 'D') {
        snprintf(msg, n, "gear must be P, R, N or D");
        return -1;
    }
    if (gear == 'P' && speed_kmh > 0) {
        snprintf(msg, n, "cannot select P while moving");
        return -1;
    }
    s->speed_kmh = speed_kmh;
    s->gear      = gear;
    if (speed_kmh >= DC_AUTOLOCK_KMH && !s->doors_locked) {
        s->doors_locked = 1;
        snprintf(msg, n, "driving at %d km/h, gear %c (doors locked automatically)",
                 speed_kmh, gear);
    } else {
        snprintf(msg, n, "driving at %d km/h, gear %c", speed_kmh, gear);
    }
    return 0;
}

void dc_vmodel_dash(const dc_vstate_t *s, char *buf, size_t n)
{
    snprintf(buf, n,
             "%3d km/h  gear %c | doors %-8s | trunk %-6s | windows %d/%d/%d/%d%% "
             "| cabin %d.%dC | %s | ESC %s | light %s",
             (int)s->speed_kmh, (char)s->gear,
             s->doors_locked ? "LOCKED" : "UNLOCKED",
             s->trunk_open ? "OPEN" : "closed",
             (int)s->window_pct[DC_WIN_FL], (int)s->window_pct[DC_WIN_FR],
             (int)s->window_pct[DC_WIN_RL], (int)s->window_pct[DC_WIN_RR],
             (int)(s->cabin_temp_x10 / 10), (int)(s->cabin_temp_x10 % 10),
             s->drive_mode, s->esc_on ? "on" : "OFF", s->ambient);
}

void dc_vmodel_describe(const dc_vstate_t *s, char *buf, size_t n)
{
    snprintf(buf, n,
             "Speed %d km/h, gear %c, doors %s, trunk %s, windows front-left %d%%, "
             "front-right %d%%, rear-left %d%%, rear-right %d%%, cabin %d.%d C, "
             "drive mode %s, stability control %s, ambient light %s.",
             (int)s->speed_kmh, (char)s->gear,
             s->doors_locked ? "locked" : "unlocked",
             s->trunk_open ? "open" : "closed",
             (int)s->window_pct[DC_WIN_FL], (int)s->window_pct[DC_WIN_FR],
             (int)s->window_pct[DC_WIN_RL], (int)s->window_pct[DC_WIN_RR],
             (int)(s->cabin_temp_x10 / 10), (int)(s->cabin_temp_x10 % 10),
             s->drive_mode, s->esc_on ? "on" : "off", s->ambient);
}
