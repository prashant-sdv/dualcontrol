/*
 * DualControl - text protocol between the AI (host) and dc_bridge (QNX).
 *
 * One request per line, one reply per line:
 *
 *   PING                         -> PONG dualcontrol <version>
 *   NEXT                         -> INPUT <turn> <driver text> | NONE
 *   TOOLS                        -> TOOLS name(args):risk ...
 *   TOOL <turn> <name> [args]    -> RESULT <ALLOW|DENY> <code> <REASON> <text>
 *   QUIT                         -> BYE
 *
 * SPDX-License-Identifier: MIT
 */
#ifndef DC_LINE_H
#define DC_LINE_H

#include "dc_types.h"

typedef enum {
    DC_L_BAD = 0,
    DC_L_PING,
    DC_L_NEXT,
    DC_L_TOOLS,
    DC_L_TOOL,
    DC_L_QUIT
} dc_line_cmd_t;

typedef struct {
    dc_line_cmd_t cmd;
    uint32_t      turn;
    char          tool[DC_NAME_MAX];
    char          arg[DC_ARG_MAX];
} dc_line_req_t;

/* Returns 1 if the line is a valid request. */
int  dc_line_parse(const char *line, dc_line_req_t *req);

void dc_line_fmt_input(char *buf, size_t n, uint32_t turn, const char *text);
void dc_line_fmt_none(char *buf, size_t n);
void dc_line_fmt_result(char *buf, size_t n, dc_decision_t d, dc_reason_t r,
                        const char *text);
void dc_line_fmt_tools(char *buf, size_t n);

/* Replace CR/LF/TAB with spaces and trim both ends, in place. */
void dc_flatten(char *s);

#endif /* DC_LINE_H */
