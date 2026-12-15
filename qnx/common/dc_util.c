/*
 * DualControl - small portable helpers (logging, time, privileges).
 *
 * SPDX-License-Identifier: MIT
 */
#include "dc_util.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

static int g_color = 1;

void dc_log_color(int enable)
{
    g_color = enable;
}

static void append(char *buf, size_t size, size_t *len, const char *fmt, ...)
{
    va_list ap;
    int     w;

    if (*len >= size) {
        return;
    }
    va_start(ap, fmt);
    w = vsnprintf(buf + *len, size - *len, fmt, ap);
    va_end(ap);
    if (w > 0) {
        *len += (size_t)w;
        if (*len >= size) {
            *len = size - 1;
        }
    }
}

void dc_log(const char *tag, const char *color, const char *fmt, ...)
{
    char    line[1024];
    size_t  len = 0;
    va_list ap;
    int     use = g_color && color != NULL && color[0] != '\0';
    int     w;

    if (use) {
        append(line, sizeof line - 8, &len, "%s", color);
    }
    append(line, sizeof line - 8, &len, "[%s] ", tag);
    if (len < sizeof line - 8) {
        va_start(ap, fmt);
        w = vsnprintf(line + len, sizeof line - 8 - len, fmt, ap);
        va_end(ap);
        if (w > 0) {
            len += (size_t)w;
            if (len > sizeof line - 9) {
                len = sizeof line - 9;
            }
        }
    }
    if (use) {
        memcpy(line + len, DC_C_RESET, sizeof DC_C_RESET - 1);
        len += sizeof DC_C_RESET - 1;
    }
    line[len++] = '\n';

    /* One write per line: lines from different processes stay whole. */
    fflush(stdout);
    while (len > 0) {
        ssize_t n = write(STDOUT_FILENO, line, len);
        if (n <= 0) {
            break;
        }
        memmove(line, line + n, len - (size_t)n);
        len -= (size_t)n;
    }
}

double dc_now_ms(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec * 1000.0 + (double)ts.tv_nsec / 1.0e6;
}

int dc_drop_to(uid_t uid, gid_t gid)
{
    if (geteuid() != 0) {
        return 0; /* already unprivileged */
    }
    if (setgid(gid) != 0) {
        return -1;
    }
    if (setuid(uid) != 0) {
        return -1;
    }
    /* Make sure there is no way back to root. */
    if (setuid(0) == 0) {
        return -1;
    }
    return 0;
}

void dc_join(int argc, char **argv, int start, char *buf, size_t n)
{
    size_t len = 0;
    int    i;

    if (n == 0) {
        return;
    }
    buf[0] = '\0';
    for (i = start; i < argc && len + 1 < n; i++) {
        int w = snprintf(buf + len, n - len, "%s%s", i > start ? " " : "", argv[i]);
        if (w < 0) {
            break;
        }
        len += (size_t)w;
    }
}
