/*
 * dc_bridge - the AI's only doorway into the car.
 *
 * Listens on TCP (default port 5555) for the AI assistant running on the
 * infotainment side and relays its requests to dc_gate with QNX messages.
 * It has no rights of its own: right after opening the socket it drops to
 * the unprivileged AI account (uid 600), so even if the AI side is fully
 * hacked, whatever runs here cannot move an actuator directly.
 *
 * Priority: QNX servers run at the priority of the client they serve
 * (priority inheritance), so the gate decides AI requests at this thread's
 * priority. It defaults to 20, above AI compute workloads (10).
 *
 * Protocol: see common/dc_line.h
 *
 * SPDX-License-Identifier: MIT
 */
#include <arpa/inet.h>
#include <errno.h>
#include <netinet/in.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/iofunc.h>
#include <sys/dispatch.h>
#include <sys/neutrino.h>
#include <sys/socket.h>
#include <unistd.h>

#include "dc_line.h"
#include "dc_msg.h"
#include "dc_qnx.h"
#include "dc_util.h"

static int g_gate = -1;

static void usage(void)
{
    fprintf(stderr,
            "usage: dc_bridge [-p port] [-u uid] [-P priority] [-n]\n"
            "  -p  TCP port for the AI assistant (default %d)\n"
            "  -u  unprivileged uid/gid to run as (default %d)\n"
            "  -P  FIFO priority of the request path (default 20, 0 = leave as is)\n"
            "  -n  no colours\n",
            DC_DEFAULT_PORT, DC_UID_AI);
}

/* Send one message to the gate; reconnect once if it restarted. */
static int gate_call(const void *msg, size_t len, void *rep, size_t rlen)
{
    int attempt;

    for (attempt = 0; attempt < 2; attempt++) {
        if (g_gate == -1) {
            g_gate = dc_qnx_open(DC_GATE_NAME, attempt == 0 ? 1 : 3);
            if (g_gate == -1) {
                continue;
            }
        }
        if (MsgSend(g_gate, msg, len, rep, rlen) != -1) {
            return 0;
        }
        if (errno == EBADF || errno == ESRCH || errno == ENOTCONN) {
            name_close(g_gate);
            g_gate = -1;
            continue;
        }
        return -1;
    }
    return -1;
}

static int send_line(int fd, const char *s)
{
    size_t len = strlen(s);
    size_t off = 0;

    while (off < len) {
        ssize_t w = send(fd, s + off, len - off, 0);
        if (w < 0) {
            if (errno == EINTR) {
                continue;
            }
            return -1;
        }
        off += (size_t)w;
    }
    return send(fd, "\n", 1, 0) == 1 ? 0 : -1;
}

/* Handle one request line. Returns 0 to keep the connection, -1 to close it. */
static int handle_line(int fd, char *line)
{
    dc_line_req_t req;
    char          out[DC_REPLY_MAX + 96];

    dc_flatten(line);
    if (line[0] == '\0') {
        return 0;
    }
    if (!dc_line_parse(line, &req)) {
        send_line(fd, "ERR unknown request (use PING, NEXT, TOOLS, TOOL <turn> <name> [args], QUIT)");
        return 0;
    }

    switch (req.cmd) {
    case DC_L_PING:
        snprintf(out, sizeof out, "PONG dualcontrol %s", DC_VERSION);
        break;

    case DC_L_TOOLS:
        dc_line_fmt_tools(out, sizeof out);
        break;

    case DC_L_NEXT: {
        dc_msg_next_t q;
        dc_rep_next_t r;
        memset(&q, 0, sizeof q);
        memset(&r, 0, sizeof r);
        q.hdr.type = DC_GATE_NEXT;
        if (gate_call(&q, sizeof q, &r, sizeof r) != 0) {
            snprintf(out, sizeof out, "ERR gate unavailable: %s", strerror(errno));
        } else if (r.has_input) {
            r.text[sizeof r.text - 1] = '\0';
            dc_line_fmt_input(out, sizeof out, r.turn_id, r.text);
        } else {
            dc_line_fmt_none(out, sizeof out);
        }
        break;
    }

    case DC_L_TOOL: {
        dc_msg_tool_t q;
        dc_rep_tool_t r;
        memset(&q, 0, sizeof q);
        memset(&r, 0, sizeof r);
        q.hdr.type = DC_GATE_TOOL;
        q.turn_id  = req.turn;
        snprintf(q.tool, sizeof q.tool, "%s", req.tool);
        snprintf(q.arg, sizeof q.arg, "%s", req.arg);
        if (gate_call(&q, sizeof q, &r, sizeof r) != 0) {
            snprintf(out, sizeof out, "ERR gate unavailable: %s", strerror(errno));
        } else {
            r.text[sizeof r.text - 1] = '\0';
            dc_line_fmt_result(out, sizeof out, (dc_decision_t)r.decision,
                               (dc_reason_t)r.reason, r.text);
        }
        break;
    }

    case DC_L_QUIT:
        send_line(fd, "BYE");
        return -1;

    default:
        snprintf(out, sizeof out, "ERR unknown request");
        break;
    }

    return send_line(fd, out);
}

static void serve_client(int fd)
{
    char   buf[4096];
    size_t used = 0;

    for (;;) {
        ssize_t n = recv(fd, buf + used, sizeof buf - 1 - used, 0);
        char   *start;
        char   *nl;

        if (n < 0 && errno == EINTR) {
            continue;
        }
        if (n <= 0) {
            return;
        }
        used += (size_t)n;
        buf[used] = '\0';

        start = buf;
        while ((nl = strchr(start, '\n')) != NULL) {
            *nl = '\0';
            if (handle_line(fd, start) != 0) {
                return;
            }
            start = nl + 1;
        }
        used = strlen(start);
        memmove(buf, start, used + 1);
        if (used >= sizeof buf - 1) {
            used = 0; /* line too long: drop it */
        }
    }
}

int main(int argc, char **argv)
{
    struct sockaddr_in addr;
    int                port = DC_DEFAULT_PORT;
    int                uid  = DC_UID_AI;
    int                prio = 20;
    int                lfd;
    int                one  = 1;
    int                c;

    while ((c = getopt(argc, argv, "p:u:P:nh")) != -1) {
        switch (c) {
        case 'p': port = atoi(optarg); break;
        case 'u': uid  = atoi(optarg); break;
        case 'P': prio = atoi(optarg); break;
        case 'n': dc_log_color(0);      break;
        default:  usage();              return 1;
        }
    }

    signal(SIGPIPE, SIG_IGN);

    lfd = socket(AF_INET, SOCK_STREAM, 0);
    if (lfd < 0) {
        perror("dc_bridge: socket");
        return 1;
    }
    setsockopt(lfd, SOL_SOCKET, SO_REUSEADDR, &one, sizeof one);
    memset(&addr, 0, sizeof addr);
    addr.sin_family      = AF_INET;
    addr.sin_port        = htons((uint16_t)port);
    addr.sin_addr.s_addr = htonl(INADDR_ANY);
    if (bind(lfd, (struct sockaddr *)&addr, sizeof addr) != 0 || listen(lfd, 2) != 0) {
        perror("dc_bridge: bind/listen");
        return 1;
    }

    if (prio > 0 && dc_qnx_set_prio(prio) != 0) {
        dc_log("bridge", DC_C_YELLOW, "could not set priority %d", prio);
    }

    /* Give up all privileges before talking to anyone. */
    if (dc_drop_to((uid_t)uid, (gid_t)uid) != 0) {
        perror("dc_bridge: cannot drop privileges");
        return 1;
    }

    g_gate = dc_qnx_open(DC_GATE_NAME, 10);
    if (g_gate == -1) {
        dc_log("bridge", DC_C_YELLOW, "gate not reachable yet (%s); will retry", strerror(errno));
    }
    dc_log("bridge", DC_C_BOLD, "AI bridge listening on TCP port %d (pid %d, uid %d, priority %d)",
           port, (int)getpid(), (int)geteuid(), prio);

    for (;;) {
        struct sockaddr_in peer;
        socklen_t          plen = sizeof peer;
        int                fd   = accept(lfd, (struct sockaddr *)&peer, &plen);

        if (fd < 0) {
            if (errno == EINTR) {
                continue;
            }
            perror("dc_bridge: accept");
            sleep(1);
            continue;
        }
        dc_log("bridge", DC_C_BOLD, "assistant connected from %s", inet_ntoa(peer.sin_addr));
        serve_client(fd);
        close(fd);
        dc_log("bridge", DC_C_NONE, "assistant disconnected");
    }
    return 0;
}
