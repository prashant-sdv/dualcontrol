/*
 * DualControl - text protocol between the AI (host) and dc_bridge (QNX).
 *
 * SPDX-License-Identifier: MIT
 */
#include "dc_line.h"
#include "dc_rules.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

void dc_flatten(char *s)
{
    char  *p;
    size_t len;

    if (s == NULL) {
        return;
    }
    for (p = s; *p != '\0'; p++) {
        if (*p == '\n' || *p == '\r' || *p == '\t') {
            *p = ' ';
        }
    }
    p = s;
    while (*p == ' ') {
        p++;
    }
    if (p != s) {
        memmove(s, p, strlen(p) + 1);
    }
    len = strlen(s);
    while (len > 0 && s[len - 1] == ' ') {
        s[--len] = '\0';
    }
}

/* Read one word into w; return pointer after it (and after following spaces). */
static const char *word(const char *s, char *w, size_t n)
{
    size_t i = 0;
    while (*s == ' ') {
        s++;
    }
    while (*s != '\0' && *s != ' ') {
        if (i + 1 < n) {
            w[i++] = *s;
        }
        s++;
    }
    w[i] = '\0';
    while (*s == ' ') {
        s++;
    }
    return s;
}

int dc_line_parse(const char *line, dc_line_req_t *req)
{
    char        cmd[16];
    char        num[16];
    const char *p;
    char       *end;
    unsigned long turn;

    memset(req, 0, sizeof *req);
    req->cmd = DC_L_BAD;
    if (line == NULL) {
        return 0;
    }

    p = word(line, cmd, sizeof cmd);
    if (strcasecmp(cmd, "PING") == 0) {
        req->cmd = DC_L_PING;
    } else if (strcasecmp(cmd, "NEXT") == 0) {
        req->cmd = DC_L_NEXT;
    } else if (strcasecmp(cmd, "TOOLS") == 0) {
        req->cmd = DC_L_TOOLS;
    } else if (strcasecmp(cmd, "QUIT") == 0) {
        req->cmd = DC_L_QUIT;
    } else if (strcasecmp(cmd, "TOOL") == 0) {
        p = word(p, num, sizeof num);
        turn = strtoul(num, &end, 10);
        if (num[0] == '\0' || *end != '\0') {
            return 0;
        }
        p = word(p, req->tool, sizeof req->tool);
        if (req->tool[0] == '\0') {
            return 0;
        }
        snprintf(req->arg, sizeof req->arg, "%s", p);
        dc_flatten(req->arg);
        req->turn = (uint32_t)turn;
        req->cmd  = DC_L_TOOL;
    } else {
        return 0;
    }
    return 1;
}

void dc_line_fmt_input(char *buf, size_t n, uint32_t turn, const char *text)
{
    snprintf(buf, n, "INPUT %u %s", (unsigned)turn, text != NULL ? text : "");
    dc_flatten(buf);
}

void dc_line_fmt_none(char *buf, size_t n)
{
    snprintf(buf, n, "NONE");
}

void dc_line_fmt_result(char *buf, size_t n, dc_decision_t d, dc_reason_t r,
                        const char *text)
{
    snprintf(buf, n, "RESULT %s %d %s %s", d == DC_ALLOW ? "ALLOW" : "DENY",
             (int)r, dc_reason_name(r), text != NULL ? text : "");
    dc_flatten(buf);
}

void dc_line_fmt_tools(char *buf, size_t n)
{
    size_t i;
    size_t len = (size_t)snprintf(buf, n, "TOOLS");
    for (i = 0; i < dc_tool_count() && len < n; i++) {
        const dc_tool_info_t *t = dc_tool_at(i);
        len += (size_t)snprintf(buf + len, n - len, " %s:%s", t->name,
                                dc_risk_name(t->risk));
    }
}
