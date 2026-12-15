/*
 * DualControl - QNX helpers shared by the servers and tools.
 *
 * SPDX-License-Identifier: MIT
 */
#include "dc_qnx.h"

#include <errno.h>
#include <pthread.h>
#include <sched.h>
#include <string.h>
#include <unistd.h>
#include <sys/iofunc.h>
#include <sys/dispatch.h>
#include <sys/iomsg.h>
#include <sys/neutrino.h>

int dc_qnx_system_msg(rcvid_t rcvid, dc_msg_any_t *m)
{
    if (rcvid == 0) {
        /* A pulse. A client went away: release its server connection. */
        if (m->pulse.code == _PULSE_CODE_DISCONNECT) {
            ConnectDetach(m->pulse.scoid);
        }
        return 1;
    }
    if (m->hdr.type == _IO_CONNECT) {
        /* name_open() sends a connect message first; accept it. */
        MsgReply(rcvid, EOK, NULL, 0);
        return 1;
    }
    if (m->hdr.type > _IO_BASE && m->hdr.type <= _IO_MAX) {
        /* Some other standard I/O message; we do not implement it. */
        MsgError(rcvid, ENOSYS);
        return 1;
    }
    return 0;
}

int dc_qnx_client(int scoid, uid_t *euid, pid_t *pid)
{
    struct _client_info ci;

    memset(&ci, 0, sizeof ci);
    if (ConnectClientInfo(scoid, &ci, 0) == -1) {
        return -1;
    }
    if (euid != NULL) {
        *euid = ci.cred.euid;
    }
    if (pid != NULL) {
        *pid = ci.pid;
    }
    return 0;
}

int dc_qnx_set_prio(int prio)
{
    struct sched_param p;

    memset(&p, 0, sizeof p);
    p.sched_priority = prio;
    return pthread_setschedparam(pthread_self(), SCHED_FIFO, &p);
}

int dc_qnx_open(const char *name, int wait_seconds)
{
    int i;
    int saved;

    for (i = 0;; i++) {
        int coid = name_open(name, 0);
        if (coid != -1) {
            return coid;
        }
        saved = errno;
        if (i >= wait_seconds * 4) {
            errno = saved;
            return -1;
        }
        usleep(250000);
        errno = saved;
    }
}
