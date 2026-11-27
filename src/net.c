/*
 * net.c -- MacTCP-API backend for net.h (see there).
 *
 * The MacTCP parameter blocks and DNR glue are declared here directly
 * (Retro68's Multiversal headers have no MacTCP.h). Layouts follow the
 * MacTCP Programmer's Guide / MacTCP.h with 68k (2-byte) alignment; the
 * static asserts below pin the offsets that matter.
 */
#include <stddef.h>
#include <string.h>
#include <Devices.h>
#include <Events.h>
#include <Files.h>
#include <MacMemory.h>
#include <OSUtils.h>
#include <Resources.h>
#include "net.h"

#ifndef kOnSystemDisk
#define kOnSystemDisk (-32768)  /* not in Multiversal headers */
#endif

/* ------------------------------------------------------------ MacTCP */

enum {
    ipctlGetAddr = 15,
    TCPCreate = 30, TCPActiveOpen = 32, TCPSend = 34, TCPRcv = 37,
    TCPClose = 38, TCPAbort = 39, TCPRelease = 42
};

enum {  /* MacTCP / DNR error codes */
    ipBadLapErr = -23000, ipBadCnfgErr = -23001, ipNoCnfgErr = -23002,
    ipLoadErr = -23003, ipBadAddr = -23004, connectionClosing = -23005,
    invalidLength = -23006, connectionExists = -23007,
    connectionDoesntExist = -23008, insufficientResources = -23009,
    invalidStreamPtr = -23010, streamAlreadyOpen = -23011,
    connectionTerminated = -23012, invalidBufPtr = -23013, invalidRDS = -23014,
    openFailed = -23015, commandTimeout = -23016, duplicateSocket = -23017,
    nameSyntaxErr = -23041, cacheFault = -23042, noResultProc = -23043,
    noNameServer = -23044, authNameErr = -23045, noAnsErr = -23046,
    dnrErr = -23047, outOfMemory = -23048
};

typedef struct TCPCreatePB {
    Ptr rcvBuff;
    unsigned long rcvBuffLen;
    Ptr notifyProc;
    Ptr userDataPtr;
} TCPCreatePB;

typedef struct TCPOpenPB {
    unsigned char ulpTimeoutValue;
    unsigned char ulpTimeoutAction;
    unsigned char validityFlags;
    unsigned char commandTimeoutValue;
    unsigned long remoteHost;
    unsigned short remotePort;
    unsigned long localHost;
    unsigned short localPort;
    unsigned char tosFlags;
    unsigned char precedence;
    unsigned char dontFrag;
    unsigned char timeToLive;
    unsigned char security;
    unsigned char optionCnt;
    unsigned char options[40];
    Ptr userDataPtr;
} TCPOpenPB;

typedef struct TCPSendPB {
    unsigned char ulpTimeoutValue;
    unsigned char ulpTimeoutAction;
    unsigned char validityFlags;
    unsigned char pushFlag;
    unsigned char urgentFlag;
    unsigned char filler;
    Ptr wdsPtr;
    unsigned long sendFree;
    unsigned short sendLength;
    Ptr userDataPtr;
} TCPSendPB;

typedef struct TCPReceivePB {
    unsigned char commandTimeoutValue;
    unsigned char filler;
    unsigned char markFlag;
    unsigned char urgentFlag;
    Ptr rcvBuff;
    unsigned short rcvBuffLen;
    Ptr rdsPtr;
    unsigned short rdsLength;
    unsigned short secondTimeStamp;
    Ptr userDataPtr;
} TCPReceivePB;

typedef struct TCPClosePB {
    unsigned char ulpTimeoutValue;
    unsigned char ulpTimeoutAction;
    unsigned char validityFlags;
    unsigned char filler;
    Ptr userDataPtr;
} TCPClosePB;

typedef struct TCPiopb {
    char fill12[12];
    Ptr ioCompletion;
    short ioResult;
    Ptr ioNamePtr;
    short ioVRefNum;
    short ioCRefNum;
    short csCode;
    long tcpStream;
    union {
        TCPCreatePB create;
        TCPOpenPB open;
        TCPSendPB send;
        TCPReceivePB receive;
        TCPClosePB close;
    } csParam;
} TCPiopb;

typedef struct GetAddrParamBlock {
    char fill12[12];
    Ptr ioCompletion;
    short ioResult;
    Ptr ioNamePtr;
    short ioVRefNum;
    short ioCRefNum;
    short csCode;
    unsigned long ourAddress;
    long ourNetMask;
} GetAddrParamBlock;

typedef struct WDSEntry {
    unsigned short length;
    Ptr ptr;
} WDSEntry;

#define NUM_ALT_ADDRS 4
typedef struct HostInfo {
    long rtnCode;
    char cname[255];
    unsigned long addr[NUM_ALT_ADDRS];
} HostInfo;

/* Catch any compiler that doesn't use 68k (2-byte) struct alignment. */
_Static_assert(offsetof(TCPiopb, csCode) == 26, "TCPiopb header");
_Static_assert(offsetof(TCPiopb, csParam) == 32, "TCPiopb csParam");
_Static_assert(offsetof(TCPOpenPB, remoteHost) == 4, "open.remoteHost");
_Static_assert(offsetof(TCPOpenPB, userDataPtr) == 62, "open.userDataPtr");
_Static_assert(offsetof(TCPSendPB, wdsPtr) == 6, "send.wdsPtr");
_Static_assert(offsetof(TCPReceivePB, rdsLength) == 14, "rcv.rdsLength");
_Static_assert(offsetof(GetAddrParamBlock, ourAddress) == 28, "getaddr");
_Static_assert(offsetof(HostInfo, addr) == 260, "hostInfo.addr");
_Static_assert(sizeof(WDSEntry) == 6, "wds");

static short gIPP;      /* .IPP driver refNum */
static Handle gDNR;     /* detached, locked 'dnrp' code resource */

/* ------------------------------------------------------------ DNR glue */

enum { OPENRESOLVER = 1, CLOSERESOLVER = 2, STRTOADDR = 3 };

/* The 'dnrp' resource is MPW C code: arguments pushed right to left as
   longs, result in D0, caller pops. MPW treats D2 as scratch but GCC
   expects it preserved, hence the explicit clobber list. Extra arguments
   are harmless with caller-pops. */
static long CallDNR(long sel, long a, long b, long c, long d)
{
    register long r_sel asm("d3") = sel;
    register long r_a asm("d4") = a;
    register long r_b asm("d5") = b;
    register long r_c asm("d6") = c;
    register long r_d asm("d7") = d;
    register Ptr code asm("a2") = *gDNR;
    register long result asm("d0");
    asm volatile(
        "move.l %[d], -(%%sp)\n\t"
        "move.l %[c], -(%%sp)\n\t"
        "move.l %[b], -(%%sp)\n\t"
        "move.l %[a], -(%%sp)\n\t"
        "move.l %[s], -(%%sp)\n\t"
        "jsr (%[code])\n\t"
        "lea 20(%%sp), %%sp"
        : "=d"(result)
        : [s] "d"(r_sel), [a] "d"(r_a), [b] "d"(r_b), [c] "d"(r_c), [d] "d"(r_d),
          [code] "a"(code)
        : "d1", "d2", "a0", "a1", "memory", "cc");
    return result;
}

/* Find the resolver: OT and MacTCP install a 'dnrp' resource either in the
   System file (already in the resource chain) or in the TCP control panel
   (type 'cdev', creator 'ztcp' or 'mtcp'). Same search as Apple's dnr.c. */
static Handle LoadDNR(void)
{
    Handle h = GetIndResource('dnrp', 1);
    short vRef, idx;
    long dirID;
    CInfoPBRec pb;
    Str255 name;

    if (h)
        return h;
    if (FindFolder(kOnSystemDisk, kControlPanelFolderType, false, &vRef, &dirID))
        return NULL;
    for (idx = 1;; idx++) {
        memset(&pb, 0, sizeof pb);
        pb.hFileInfo.ioNamePtr = name;
        pb.hFileInfo.ioVRefNum = vRef;
        pb.hFileInfo.ioDirID = dirID;
        pb.hFileInfo.ioFDirIndex = idx;
        if (PBGetCatInfoSync(&pb) != noErr)
            return NULL;
        if (pb.hFileInfo.ioFlFndrInfo.fdType == 'cdev' &&
            (pb.hFileInfo.ioFlFndrInfo.fdCreator == 'ztcp' ||
             pb.hFileInfo.ioFlFndrInfo.fdCreator == 'mtcp')) {
            short saved = CurResFile();
            short rf = HOpenResFile(vRef, dirID, name, fsRdPerm);
            if (rf == -1)
                continue;
            UseResFile(rf);
            h = GetIndResource('dnrp', 1);  /* note: searches only from rf down */
            if (h)
                DetachResource(h);
            CloseResFile(rf);
            UseResFile(saved);
            if (h)
                return h;
        }
    }
}

static pascal void DNRDone(HostInfo *info, char *userData)
{
    (void)info;
    *(volatile char *)userData = 1;  /* may run at interrupt time: no globals */
}

/* ------------------------------------------------------------ helpers */

static NetIdleProc gIdle;

void NetSetIdleProc(NetIdleProc idle)
{
    gIdle = idle;
}

/* Default idle: give time to other processes and Open Transport. */
static int DefaultIdle(void)
{
    EventRecord ev;
    WaitNextEvent(0, &ev, 1, NULL);
    return 0;
}

static int Idle(void)
{
    return gIdle ? gIdle() : DefaultIdle();
}

static OSErr Call(TCPiopb *pb, short code, long stream)
{
    pb->ioCRefNum = gIPP;
    pb->csCode = code;
    pb->tcpStream = stream;
    return PBControlSync((ParmBlkPtr)pb);
}

/* Issue a TCP command asynchronously and wait for it, calling the idle proc.
   If the idle proc asks to cancel, the stream is aborted, which completes
   the pending command; we still wait for that, because MacTCP owns `pb`
   until then. */
static OSErr CallWait(TCPiopb *pb, short code, long stream)
{
    int canceled = 0;
    OSErr err;
    pb->ioCRefNum = gIPP;
    pb->csCode = code;
    pb->tcpStream = stream;
    pb->ioCompletion = NULL;
    err = PBControlAsync((ParmBlkPtr)pb);
    if (err != noErr)
        return err;
    while (pb->ioResult > 0) {
        if (!canceled && Idle()) {
            TCPiopb ab;
            canceled = 1;
            memset(&ab, 0, sizeof ab);
            Call(&ab, TCPAbort, stream);
        }
    }
    return canceled ? userCanceledErr : pb->ioResult;
}

const char *NetErrStr(OSErr err)
{
    switch (err) {
    case noErr: return "no error";
    case ipNoCnfgErr: case ipBadCnfgErr: return "TCP/IP is not configured";
    case ipLoadErr: return "TCP/IP failed to load";
    case connectionClosing: return "connection closing";
    case connectionDoesntExist: return "connection does not exist";
    case connectionTerminated: return "connection terminated by the server";
    case insufficientResources: return "not enough TCP resources";
    case openFailed: return "could not connect (refused or unreachable)";
    case commandTimeout: return "timed out";
    case nameSyntaxErr: return "bad host name";
    case noNameServer: return "no name server configured";
    case authNameErr: return "host name not found";
    case noAnsErr: return "name server did not answer";
    case dnrErr: return "name resolver error";
    case outOfMemory: return "resolver out of memory";
    case resNotFound: return "no name resolver ('dnrp') found";
    case memFullErr: return "out of memory";
    case userCanceledErr: return "canceled";
    default: return "error";
    }
}

/* ------------------------------------------------------------ API */

OSErr NetInit(void)
{
    OSErr err;
    long rc;

    err = OpenDriver("\p.IPP", &gIPP);
    if (err)
        return err;
    gDNR = LoadDNR();
    if (!gDNR)
        return resNotFound;
    DetachResource(gDNR);  /* no-op error if already detached */
    MoveHHi(gDNR);
    HLock(gDNR);
    rc = CallDNR(OPENRESOLVER, 0, 0, 0, 0);
    if ((short)rc != noErr) {
        DisposeHandle(gDNR);
        gDNR = NULL;
        return (short)rc;
    }
    return noErr;
}

void NetShutdown(void)
{
    if (gDNR) {
        CallDNR(CLOSERESOLVER, 0, 0, 0, 0);
        DisposeHandle(gDNR);
        gDNR = NULL;
    }
    /* the .IPP driver stays open: other apps share it */
}

OSErr NetMyAddr(unsigned long *addr)
{
    GetAddrParamBlock pb;
    OSErr err;
    memset(&pb, 0, sizeof pb);
    pb.ioCRefNum = gIPP;
    pb.csCode = ipctlGetAddr;
    err = PBControlSync((ParmBlkPtr)&pb);
    *addr = pb.ourAddress;
    return err;
}

/* Static, not on the stack: if a lookup is canceled or times out, the
   resolver still writes its answer here later. */
static HostInfo gHostInfo;
static volatile char gResolveDone = 1;

OSErr NetResolve(const char *host, unsigned long *addr, short timeoutSecs)
{
    static char name[256];
    unsigned long deadline;
    long rc;

    /* an earlier abandoned lookup must finish before we reuse its buffers */
    deadline = TickCount() + 30 * 60;
    while (!gResolveDone && TickCount() < deadline)
        if (Idle())
            return userCanceledErr;
    if (!gResolveDone)
        return dnrErr;

    strncpy(name, host, sizeof name - 1);
    memset(&gHostInfo, 0, sizeof gHostInfo);
    gResolveDone = 0;
    rc = CallDNR(STRTOADDR, (long)name, (long)&gHostInfo, (long)DNRDone, (long)&gResolveDone);
    if ((short)rc == cacheFault) {  /* lookup in progress: wait for DNRDone */
        deadline = TickCount() + (unsigned long)timeoutSecs * 60;
        while (!gResolveDone) {
            if (Idle())
                return userCanceledErr;
            if (TickCount() >= deadline)
                return commandTimeout;
        }
        rc = gHostInfo.rtnCode;
    } else {
        gResolveDone = 1;  /* answered at once (cache hit or dotted quad) */
    }
    if ((short)rc != noErr)
        return (short)rc;
    *addr = gHostInfo.addr[0];
    return noErr;
}

OSErr NetConnect(NetConn *c, unsigned long addr, unsigned short port, short timeoutSecs)
{
    TCPiopb pb;
    OSErr err;
    const unsigned long bufLen = 16384;

    memset(c, 0, sizeof *c);
    c->rcvBuf = NewPtr(bufLen);
    if (!c->rcvBuf)
        return memFullErr;

    memset(&pb, 0, sizeof pb);
    pb.csParam.create.rcvBuff = c->rcvBuf;
    pb.csParam.create.rcvBuffLen = bufLen;
    if ((err = Call(&pb, TCPCreate, 0)) != noErr) {
        DisposePtr(c->rcvBuf);
        c->rcvBuf = NULL;
        return err;
    }
    c->stream = pb.tcpStream;

    memset(&pb.csParam, 0, sizeof pb.csParam);
    pb.csParam.open.ulpTimeoutValue = timeoutSecs;
    pb.csParam.open.ulpTimeoutAction = 1;          /* abort on ULP timeout */
    pb.csParam.open.validityFlags = 0xC0;          /* timeout value + action valid */
    pb.csParam.open.commandTimeoutValue = timeoutSecs;
    pb.csParam.open.remoteHost = addr;
    pb.csParam.open.remotePort = port;
    if ((err = CallWait(&pb, TCPActiveOpen, c->stream)) != noErr) {
        NetClose(c);
        return err;
    }
    return noErr;
}

OSErr NetSend(NetConn *c, const char *data, unsigned short len)
{
    TCPiopb pb;
    WDSEntry wds[2];

    wds[0].length = len;
    wds[0].ptr = (Ptr)data;
    wds[1].length = 0;
    wds[1].ptr = NULL;
    memset(&pb, 0, sizeof pb);
    pb.csParam.send.ulpTimeoutValue = 30;
    pb.csParam.send.ulpTimeoutAction = 1;
    pb.csParam.send.validityFlags = 0xC0;
    pb.csParam.send.pushFlag = 1;
    pb.csParam.send.wdsPtr = (Ptr)wds;
    return CallWait(&pb, TCPSend, c->stream);
}

OSErr NetSendLine(NetConn *c, const char *line)
{
    char buf[600];
    short n = strlen(line);
    if (n > (short)sizeof buf - 2)
        n = sizeof buf - 2;
    memcpy(buf, line, n);
    buf[n++] = '\r';
    buf[n++] = '\n';
    return NetSend(c, buf, n);
}

OSErr NetRecvLine(NetConn *c, char *buf, short bufSize, short timeoutSecs)
{
    for (;;) {
        short i;
        TCPiopb pb;
        OSErr err;

        for (i = 0; i < c->lineLen; i++) {
            if (c->line[i] == '\n' || i == bufSize - 1) {
                short n = i, used = i + (c->line[i] == '\n');
                if (n > 0 && c->line[n - 1] == '\r')
                    n--;
                memcpy(buf, c->line, n);
                buf[n] = 0;
                memmove(c->line, c->line + used, c->lineLen - used);
                c->lineLen -= used;
                return noErr;
            }
        }
        if (c->lineLen == (short)sizeof c->line) {  /* no newline in a full buffer */
            memcpy(buf, c->line, bufSize - 1);
            buf[bufSize - 1] = 0;
            memmove(c->line, c->line + bufSize - 1, c->lineLen - (bufSize - 1));
            c->lineLen -= bufSize - 1;
            return noErr;
        }
        memset(&pb, 0, sizeof pb);
        pb.csParam.receive.commandTimeoutValue = timeoutSecs;
        pb.csParam.receive.rcvBuff = c->line + c->lineLen;
        pb.csParam.receive.rcvBuffLen = sizeof c->line - c->lineLen;
        if ((err = CallWait(&pb, TCPRcv, c->stream)) != noErr)
            return err;
        c->lineLen += pb.csParam.receive.rcvBuffLen;  /* bytes actually received */
    }
}

void NetClose(NetConn *c)
{
    TCPiopb pb;
    if (c->stream) {
        memset(&pb, 0, sizeof pb);
        pb.csParam.close.ulpTimeoutValue = 10;
        pb.csParam.close.ulpTimeoutAction = 1;
        pb.csParam.close.validityFlags = 0xC0;
        if (Call(&pb, TCPClose, c->stream) != noErr) {
            memset(&pb, 0, sizeof pb);
            Call(&pb, TCPAbort, c->stream);
        }
        memset(&pb, 0, sizeof pb);
        Call(&pb, TCPRelease, c->stream);  /* frees the stream; rcvBuf is ours again */
        c->stream = 0;
    }
    if (c->rcvBuf) {
        DisposePtr(c->rcvBuf);
        c->rcvBuf = NULL;
    }
}
