/*
 * DualControl - simulated vehicle body (portable C).
 *
 * This is a deliberately "dumb" actuator model: it does what it is told.
 * Protection lives in the gate and in the QNX kernel, not here.
 *
 * SPDX-License-Identifier: MIT
 */
#ifndef DC_VEHICLE_MODEL_H
#define DC_VEHICLE_MODEL_H

#include "dc_rules.h"
#include "dc_types.h"

#define DC_AUTOLOCK_KMH 15   /* doors lock automatically above this speed */

void dc_vmodel_init(dc_vstate_t *s);

/* Apply one actuation. Returns 0 on success; msg says what happened or why not. */
int  dc_vmodel_apply(dc_vstate_t *s, dc_tool_t tool, const dc_act_args_t *a,
                     char *msg, size_t n);

/* The driver's own pedals and gear lever. Returns 0 on success. */
int  dc_vmodel_drive(dc_vstate_t *s, int speed_kmh, int gear, char *msg, size_t n);

/* One-line dashboard for the console */
void dc_vmodel_dash(const dc_vstate_t *s, char *buf, size_t n);

/* Plain-language description for the assistant */
void dc_vmodel_describe(const dc_vstate_t *s, char *buf, size_t n);

#endif /* DC_VEHICLE_MODEL_H */
