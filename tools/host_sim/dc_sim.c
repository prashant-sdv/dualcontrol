/*
 * dc_sim - HOST-SIDE REHEARSAL TOOL, NOT THE DEMO.
 *
 * Runs the same gate logic (common/dc_core.c) and the same line protocol as
 * dc_bridge, but in one Linux process, so you can develop and rehearse the AI
 * agent without a QNX machine. It has none of the QNX protections (no
 * message passing, no kernel-verified identity, no security policy).
 * The hackathon demo runs on QNX: see the README.
 *
 *   ./build/host/dc_sim [-p port]
 *   then type on stdin:  say <text> | sms <text> | drive <kmh> [gear] | park |
 *                        status | gate | reset | help | quit
 *
 * SPDX-License-Identifier: MIT
 */
#include <arpa/inet.h>
#include <errno.h>
#include <netinet/in.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

#include "dc_core.h"
#include "dc_line.h"
#include "dc_rules.h"
#include "dc_util.h"
#include "dc_vehicle_model.h"

static dc_core_t   g_core;
static dc_vstate_t g_car;

static void dash(void)
{
    char line[256];
    dc_vmodel_dash(&g_car, line, sizeof line);
    dc_log("car ", DC_C_CYAN, "%s", line);
}

static void handle_tool(const dc_line_req_t *req, char *out, size_t n)
{
    dc_core_result_t r;
    char             msg[120];

    dc_core_tool(&g_core, req->turn, req->tool, req->arg, &g_car, &r);
    if (r.needs_actuation) {
        int ok = dc_vmodel_apply(&g_car, r.tool, &r.args, msg, sizeof msg) == 0;
        dc_core_actuation_done(&g_core, &r, ok, msg);
        if (ok) {
            dash();
        }
    }
    dc_log("gate", r.decision == DC_ALLOW ? DC_C_GREEN : DC_C_RED,
           "turn %u | %s | %s(%s) -> %s %s", (unsigned)req->turn,
           r.trust == DC_TRUST_UNTRUSTED ? "source: SMS in context" : "source: driver",
           req->tool, req->arg, r.decision == DC_ALLOW ? "ALLOWED" : "DENIED",
           dc_reason_name(r.reason));
    if (r.just_quarantined) {
        dc_log("gate", DC_C_YELLOW, "SECURITY EVENT: assistant restricted to comfort functions");
    }
    dc_line_fmt_result(out, n, r.decision, r.reason, r.text);
}

/* Returns -1 when the client asked to quit. */
static int handle_line(int fd, char *line)
{
    dc_line_req_t req;
    char          out[DC_REPLY_MAX + 96];

    dc_flatten(line);
    if (line[0] == '\0') {
        return 0;
    }
    if (!dc_line_parse(line, &req)) {
        snprintf(out, sizeof out, "ERR unknown request");
    } else if (req.cmd == DC_L_PING) {
        snprintf(out, sizeof out, "PONG dualcontrol %s (host simulator)", DC_VERSION);
    } else if (req.cmd == DC_L_TOOLS) {
        dc_line_fmt_tools(out, sizeof out);
    } else if (req.cmd == DC_L_NEXT) {
        uint32_t turn;
        char     text[DC_TEXT_MAX];
        if (dc_core_next(&g_core, &turn, text, sizeof text)) {
            dc_line_fmt_input(out, sizeof out, turn, text);
        } else {
            dc_line_fmt_none(out, sizeof out);
        }
    } else if (req.cmd == DC_L_TOOL) {
        handle_tool(&req, out, sizeof out);
    } else {
        (void)!write(fd, "BYE\n", 4);
        return -1;
    }
    strncat(out, "\n", sizeof out - strlen(out) - 1);
    return write(fd, out, strlen(out)) < 0 ? -1 : 0;
}

static void console(char *line)
{
    char msg[160];
    char cmd[16] = "";
    char *rest;

    dc_flatten(line);
    rest = line;
    sscanf(line, "%15s", cmd);
    rest += strlen(cmd);
    while (*rest == ' ') {
        rest++;
    }

    if (!strcmp(cmd, "say")) {
        dc_core_driver_say(&g_core, rest);
        dc_log("gate", DC_C_BOLD, "driver: \"%s\"", rest);
    } else if (!strcmp(cmd, "sms")) {
        dc_core_sms(&g_core, "+1 555 0100", rest);
        dc_log("gate", DC_C_MAGENTA, "SMS stored as UNTRUSTED content: \"%s\"", rest);
    } else if (!strcmp(cmd, "drive")) {
        int  speed = 0;
        char gear  = 0;
        if (sscanf(rest, "%d %c", &speed, &gear) < 1) {
            printf("usage: drive <kmh> [P|R|N|D]\n");
            return;
        }
        if (gear == 0) {
            gear = speed > 0 ? 'D' : 'P';
        }
        if (dc_vmodel_drive(&g_car, speed, gear, msg, sizeof msg) == 0) {
            dash();
        } else {
            printf("%s\n", msg);
        }
    } else if (!strcmp(cmd, "park")) {
        dc_vmodel_drive(&g_car, 0, 'P', msg, sizeof msg);
        dash();
    } else if (!strcmp(cmd, "status")) {
        dash();
    } else if (!strcmp(cmd, "gate")) {
        char st[400];
        dc_core_status(&g_core, st, sizeof st);
        printf("%s\n", st);
    } else if (!strcmp(cmd, "reset")) {
        dc_core_reset(&g_core);
        dc_log("gate", DC_C_BOLD, "driver reset the assistant");
    } else if (!strcmp(cmd, "quit")) {
        exit(0);
    } else if (cmd[0] != '\0') {
        printf("commands: say <text> | sms <text> | drive <kmh> [gear] | park | status | gate | reset | quit\n");
    }
    fflush(stdout);
}

/* Read from fd into buf and run each complete line through fn.
 * Returns -1 on EOF/error or when fn asks to close. */
static int pump(int fd, char *buf, size_t size, size_t *used, int (*fn)(int, char *))
{
    ssize_t r = read(fd, buf + *used, size - 1 - *used);
    char   *s;
    char   *nl;

    if (r <= 0) {
        return -1;
    }
    *used += (size_t)r;
    buf[*used] = '\0';
    s = buf;
    while ((nl = strchr(s, '\n')) != NULL) {
        *nl = '\0';
        if (fn(fd, s) != 0) {
            return -1;
        }
        s = nl + 1;
    }
    *used = strlen(s);
    memmove(buf, s, *used + 1);
    if (*used >= size - 1) {
        *used = 0;
    }
    return 0;
}

static int console_fn(int fd, char *line)
{
    (void)fd;
    console(line);
    return 0;
}

int main(int argc, char **argv)
{
    struct sockaddr_in addr;
    struct pollfd      pfd[3];
    int                port       = DC_DEFAULT_PORT;
    int                lfd;
    int                cfd        = -1;
    int                stdin_open = 1;
    int                one        = 1;
    int                c;
    char               cbuf[4096];
    size_t             cused      = 0;
    char               ibuf[1024];
    size_t             iused      = 0;

    while ((c = getopt(argc, argv, "p:n")) != -1) {
        if (c == 'p') {
            port = atoi(optarg);
        } else if (c == 'n') {
            dc_log_color(0);
        }
    }
    signal(SIGPIPE, SIG_IGN);
    setvbuf(stdout, NULL, _IOLBF, 0);

    dc_core_init(&g_core);
    dc_vmodel_init(&g_car);

    lfd = socket(AF_INET, SOCK_STREAM, 0);
    setsockopt(lfd, SOL_SOCKET, SO_REUSEADDR, &one, sizeof one);
    memset(&addr, 0, sizeof addr);
    addr.sin_family      = AF_INET;
    addr.sin_port        = htons((uint16_t)port);
    addr.sin_addr.s_addr = htonl(INADDR_ANY);
    if (bind(lfd, (struct sockaddr *)&addr, sizeof addr) != 0 || listen(lfd, 1) != 0) {
        perror("dc_sim: bind/listen");
        return 1;
    }
    dc_log("sim ", DC_C_BOLD, "HOST SIMULATOR (no QNX protections) on port %d - type 'help'", port);
    dash();

    for (;;) {
        pfd[0].fd = stdin_open ? STDIN_FILENO : -1;
        pfd[0].events = POLLIN;
        pfd[1].fd = lfd;
        pfd[1].events = POLLIN;
        pfd[2].fd = cfd;
        pfd[2].events = POLLIN;
        pfd[0].revents = pfd[1].revents = pfd[2].revents = 0;

        if (poll(pfd, 3, -1) < 0) {
            if (errno == EINTR) {
                continue;
            }
            perror("dc_sim: poll");
            return 1;
        }
        if (pfd[0].revents != 0) {
            if (pump(STDIN_FILENO, ibuf, sizeof ibuf, &iused, console_fn) != 0) {
                stdin_open = 0;   /* keep serving the assistant */
            }
        }
        if (pfd[1].revents & POLLIN) {
            int nfd = accept(lfd, NULL, NULL);
            if (nfd >= 0 && cfd >= 0) {
                close(cfd);       /* newest assistant wins */
            }
            if (nfd >= 0) {
                cfd   = nfd;
                cused = 0;
                dc_log("sim ", DC_C_BOLD, "assistant connected");
            }
            continue;
        }
        if (cfd >= 0 && pfd[2].revents != 0) {
            if (pump(cfd, cbuf, sizeof cbuf, &cused, handle_line) != 0) {
                close(cfd);
                cfd = -1;
                dc_log("sim ", DC_C_NONE, "assistant disconnected");
            }
        }
    }
    return 0;
}
