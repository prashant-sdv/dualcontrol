/*
 * DualControl - QNX helpers shared by the servers and tools.
 *
 * SPDX-License-Identifier: MIT
 */
#ifndef DC_QNX_H
#define DC_QNX_H

#include <sys/types.h>
#include <sys/neutrino.h>

#include "dc_msg.h"

/* Handle pulses and standard QNX I/O messages that arrive on a name_attach()
 * channel (connect, disconnect, ...). Returns 1 if the message was consumed. */
int dc_qnx_system_msg(rcvid_t rcvid, dc_msg_any_t *m);

/* Ask the kernel who really sent a message (the client cannot fake this).
 * Returns 0 on success. */
int dc_qnx_client(int scoid, uid_t *euid, pid_t *pid);

/* Run the calling thread at a FIFO real-time priority. Returns 0 on success. */
int dc_qnx_set_prio(int prio);

/* name_open() with retries for up to wait_seconds. On failure returns -1 and
 * keeps errno from the last name_open() attempt. */
int dc_qnx_open(const char *name, int wait_seconds);

#endif /* DC_QNX_H */
