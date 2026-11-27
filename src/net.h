/*
 * net.h -- minimal TCP client for TrackNamer.
 *
 * Backend: MacTCP driver API (.IPP) + the DNR ('dnrp') resolver.
 * Works on MacTCP and on Open Transport (via its MacTCP compatibility),
 * which is what the LC 575 runs (System 7.6.1 + OT).
 *
 * Blocking calls have a timeout in seconds and can be canceled through the
 * idle proc (NetSetIdleProc).
 */
#ifndef NET_H
#define NET_H

#include <MacTypes.h>

typedef struct NetConn {
    long stream;          /* MacTCP StreamPtr, 0 when closed */
    Ptr rcvBuf;           /* buffer owned by MacTCP while the stream exists */
    char line[512];       /* bytes received but not yet returned as lines */
    short lineLen;
} NetConn;

OSErr NetInit(void);
void NetShutdown(void);

/* Called repeatedly while waiting on the network. Return nonzero to cancel
   (the call then fails with userCanceledErr). The app uses this to handle
   update events and Cmd-period. NULL = just yield to other processes. */
typedef int (*NetIdleProc)(void);
void NetSetIdleProc(NetIdleProc idle);

/* Our own IP address (host order as a 32-bit value). */
OSErr NetMyAddr(unsigned long *addr);

/* Resolve a host name (or dotted quad) with the DNR. */
OSErr NetResolve(const char *host, unsigned long *addr, short timeoutSecs);

OSErr NetConnect(NetConn *c, unsigned long addr, unsigned short port, short timeoutSecs);
OSErr NetSend(NetConn *c, const char *data, unsigned short len);
OSErr NetSendLine(NetConn *c, const char *line);  /* appends CR LF */

/* Read one line, without its CR/LF. Returns noErr, or an error such as a
   timeout or connection closing. Overlong lines are split at bufSize-1. */
OSErr NetRecvLine(NetConn *c, char *buf, short bufSize, short timeoutSecs);

void NetClose(NetConn *c);

/* Human-readable name for MacTCP/DNR error codes (static string). */
const char *NetErrStr(OSErr err);

#endif
