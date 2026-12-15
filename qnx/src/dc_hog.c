/*
 * dc_hog - simulates a heavy AI workload that eats CPU.
 *
 *   dc_hog [-t threads] [-p priority] [-d seconds] [-s budget_ms:period_ms]
 *
 * Run it while the demo is going: the gate and the vehicle run at higher
 * real-time priorities, so their decisions stay fast (watch "decided in"
 * in the gate log). With -s the hog runs under SCHED_SPORADIC, which caps
 * how much CPU it may use in each period.
 *
 * SPDX-License-Identifier: MIT
 */
#include <errno.h>
#include <pthread.h>
#include <sched.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#include "dc_util.h"

static volatile unsigned long g_spin;

static void *spin(void *arg)
{
    (void)arg;
    for (;;) {
        g_spin++;
    }
    return NULL;
}

int main(int argc, char **argv)
{
    pthread_attr_t     attr;
    struct sched_param sp;
    int                threads  = 2;
    int                prio     = 10;
    int                seconds  = 30;
    int                budget   = 0;
    int                period   = 0;
    int                i;
    int                c;
    int                policy   = SCHED_RR;

    while ((c = getopt(argc, argv, "t:p:d:s:h")) != -1) {
        switch (c) {
        case 't': threads = atoi(optarg); break;
        case 'p': prio    = atoi(optarg); break;
        case 'd': seconds = atoi(optarg); break;
        case 's':
            if (sscanf(optarg, "%d:%d", &budget, &period) != 2 || budget <= 0 || period <= budget) {
                fprintf(stderr, "dc_hog: -s needs budget_ms:period_ms, e.g. 20:100\n");
                return 1;
            }
            break;
        default:
            fprintf(stderr, "usage: dc_hog [-t threads] [-p prio] [-d seconds] [-s budget_ms:period_ms]\n");
            return 1;
        }
    }

    memset(&sp, 0, sizeof sp);
    sp.sched_priority = prio;
    pthread_attr_init(&attr);
    pthread_attr_setinheritsched(&attr, PTHREAD_EXPLICIT_SCHED);

    if (budget > 0) {
#ifdef SCHED_SPORADIC
        policy = SCHED_SPORADIC;
        sp.sched_ss_low_priority = 1;
        sp.sched_ss_max_repl     = 5;
        sp.sched_ss_repl_period.tv_sec  = period / 1000;
        sp.sched_ss_repl_period.tv_nsec = (long)(period % 1000) * 1000000L;
        sp.sched_ss_init_budget.tv_sec  = budget / 1000;
        sp.sched_ss_init_budget.tv_nsec = (long)(budget % 1000) * 1000000L;
#else
        fprintf(stderr, "dc_hog: SCHED_SPORADIC is not available on this system\n");
        return 1;
#endif
    }
    pthread_attr_setschedpolicy(&attr, policy);
    pthread_attr_setschedparam(&attr, &sp);

    for (i = 0; i < threads; i++) {
        pthread_t t;
        int       rc = pthread_create(&t, &attr, spin, NULL);
        if (rc != 0) {
            fprintf(stderr, "dc_hog: pthread_create: %s\n", strerror(rc));
            return 1;
        }
    }

    if (budget > 0) {
        dc_log("hog ", DC_C_YELLOW, "burning CPU: %d threads, priority %d, SPORADIC budget %d ms every %d ms, for %d s",
               threads, prio, budget, period, seconds);
    } else {
        dc_log("hog ", DC_C_YELLOW, "burning CPU: %d threads at priority %d for %d s", threads, prio, seconds);
    }
    sleep((unsigned)seconds);
    dc_log("hog ", DC_C_YELLOW, "done");
    return 0;
}
