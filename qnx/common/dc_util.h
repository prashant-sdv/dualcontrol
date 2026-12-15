/*
 * DualControl - small portable helpers (logging, time, privileges).
 *
 * SPDX-License-Identifier: MIT
 */
#ifndef DC_UTIL_H
#define DC_UTIL_H

#include <stddef.h>
#include <sys/types.h>

#define DC_C_RESET   "\033[0m"
#define DC_C_BOLD    "\033[1m"
#define DC_C_RED     "\033[1;31m"
#define DC_C_GREEN   "\033[1;32m"
#define DC_C_YELLOW  "\033[1;33m"
#define DC_C_BLUE    "\033[1;34m"
#define DC_C_MAGENTA "\033[1;35m"
#define DC_C_CYAN    "\033[36m"
#define DC_C_NONE    ""

/* Turn ANSI colours on or off (default on). */
void   dc_log_color(int enable);

/* Print "[tag] message" on stdout, optionally coloured, and flush. */
void   dc_log(const char *tag, const char *color, const char *fmt, ...)
#if defined(__GNUC__)
    __attribute__((format(printf, 3, 4)))
#endif
    ;

/* Monotonic time in milliseconds (with fractions). */
double dc_now_ms(void);

/* If running as root, switch to uid/gid. Returns 0 on success (or if not root). */
int    dc_drop_to(uid_t uid, gid_t gid);

/* Join argv[start..argc-1] with single spaces. */
void   dc_join(int argc, char **argv, int start, char *buf, size_t n);

#endif /* DC_UTIL_H */
