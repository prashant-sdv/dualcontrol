/*
 * Minimal stand-ins for QNX declarations, ONLY for syntax-checking the QNX
 * sources on a Linux machine (make -f Makefile.host qnx-check).
 * Signatures follow the QNX SDP 8.0 C Library Reference.
 * Nothing here is ever linked or shipped.
 */
#ifndef DC_STUB_NEUTRINO_H
#define DC_STUB_NEUTRINO_H

#include <signal.h>
#include <stddef.h>
#include <stdint.h>
#include <sys/types.h>

#ifndef EOK
#define EOK 0
#endif

typedef long rcvid_t;

struct _pulse {
    uint16_t     type;
    uint16_t     subtype;
    int8_t       code;
    uint8_t      zero[3];
    union sigval value;
    int32_t      scoid;
};

struct _msg_info {
    uint32_t reserved[2];
    pid_t    pid;
    int32_t  tid;
    int32_t  chid;
    int32_t  scoid;
    int32_t  coid;
    int16_t  priority;
    int16_t  flags;
    int64_t  msglen;
    int64_t  srcmsglen;
    int64_t  dstmsglen;
};

struct _cred_info {
    uid_t    ruid;
    uid_t    euid;
    uid_t    suid;
    gid_t    rgid;
    gid_t    egid;
    gid_t    sgid;
    uint32_t ngroups;
    gid_t    grouplist[8];
};

struct _client_info {
    uint32_t          nd;
    pid_t             pid;
    pid_t             sid;
    uint32_t          flags;
    struct _cred_info cred;
};

#define _PULSE_CODE_UNBLOCK    (-32)
#define _PULSE_CODE_DISCONNECT (-33)

rcvid_t MsgReceive(int chid, void *msg, size_t bytes, struct _msg_info *info);
int     MsgReply(rcvid_t rcvid, long status, const void *msg, size_t bytes);
int     MsgError(rcvid_t rcvid, int err);
long    MsgSend(int coid, const void *smsg, size_t sbytes, void *rmsg, size_t rbytes);
int     ConnectDetach(int coid);
int     ConnectClientInfo(int scoid, struct _client_info *info, int ngroups);

#endif
