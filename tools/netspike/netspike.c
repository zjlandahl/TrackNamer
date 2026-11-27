/*
 * NetSpike -- Phase 1 networking spike for TrackNamer.
 *
 * Uses src/net.c (MacTCP API, works on Open Transport) to resolve
 * gnudb.gnudb.org, connect to CDDBP port 8880, show the banner, then run
 * hello / proto 6 / a real query (Christmas in the Aire, the disc Burt
 * dumped with TOCDump) / quit. Everything is also appended to
 * "NetSpike log.txt" for upload.
 */
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <Files.h>
#include "net.h"

#define HOST "gnudb.gnudb.org"
#define PORT 8880

static char gLog[8192];
static int gLen;

static void say(const char *fmt, ...)
{
    char line[600];
    int n, i;
    va_list ap;
    va_start(ap, fmt);
    n = vsprintf(line, fmt, ap);
    va_end(ap);
    fputs(line, stdout);
    fflush(stdout);
    for (i = 0; i < n && gLen < (int)sizeof gLog; i++)
        gLog[gLen++] = line[i] == '\n' ? '\r' : line[i];
}

static void SaveLog(void)
{
    short ref;
    long count = gLen;
    HCreate(0, 0, "\pNetSpike log.txt", 'ttxt', 'TEXT');
    if (HOpenDF(0, 0, "\pNetSpike log.txt", fsRdWrPerm, &ref) == noErr) {
        SetFPos(ref, fsFromLEOF, 0);
        FSWrite(ref, &count, gLog);
        FSClose(ref);
        FlushVol(NULL, 0);
        printf("(log appended to \"NetSpike log.txt\")\n");
    }
}

static void ip(char *out, unsigned long a)
{
    sprintf(out, "%lu.%lu.%lu.%lu", (a >> 24) & 255, (a >> 16) & 255, (a >> 8) & 255, a & 255);
}

static int Exchange(NetConn *c, const char *cmd)
{
    char line[512];
    OSErr err;
    say("> %s\n", cmd);
    if ((err = NetSendLine(c, cmd)) != noErr) {
        say("!! send failed: %d (%s)\n", err, NetErrStr(err));
        return -1;
    }
    if ((err = NetRecvLine(c, line, sizeof line, 30)) != noErr) {
        say("!! receive failed: %d (%s)\n", err, NetErrStr(err));
        return -1;
    }
    say("< %s\n", line);
    if (!strncmp(line, "210", 3) || !strncmp(line, "211", 3)) {  /* list until "." */
        do {
            if ((err = NetRecvLine(c, line, sizeof line, 30)) != noErr) {
                say("!! receive failed: %d (%s)\n", err, NetErrStr(err));
                return -1;
            }
            say("< %s\n", line);
        } while (strcmp(line, "."));
    }
    return 0;
}

int main(void)
{
    NetConn c;
    unsigned long me, addr;
    char a[20], line[512];
    OSErr err;

    say("NetSpike 1.0 -- TrackNamer Phase 1\n");
    if ((err = NetInit()) != noErr) {
        say("!! NetInit: %d (%s)\n", err, NetErrStr(err));
        goto done;
    }
    if (NetMyAddr(&me) == noErr) {
        ip(a, me);
        say("my address: %s\n", a);
    }
    say("resolving %s ...\n", HOST);
    if ((err = NetResolve(HOST, &addr, 30)) != noErr) {
        say("!! resolve: %d (%s)\n", err, NetErrStr(err));
        goto shutdown;
    }
    ip(a, addr);
    say("%s = %s\nconnecting to port %d ...\n", HOST, a, PORT);
    if ((err = NetConnect(&c, addr, PORT, 30)) != noErr) {
        say("!! connect: %d (%s)\n", err, NetErrStr(err));
        goto shutdown;
    }
    if ((err = NetRecvLine(&c, line, sizeof line, 30)) != noErr) {
        say("!! banner: %d (%s)\n", err, NetErrStr(err));
    } else {
        say("< %s\n", line);
        if (!Exchange(&c, "cddb hello tracknamer localhost TrackNamer 0.1") &&
            !Exchange(&c, "proto 6") &&
            !Exchange(&c, "cddb query 880a430c 12 150 16632 30955 45620 61705 83458 "
                          "101255 119028 132678 150111 168732 176906 2629"))
            Exchange(&c, "quit");
    }
    NetClose(&c);
    say("closed.\n");
shutdown:
    NetShutdown();
done:
    say("\n");
    SaveLog();
    printf("Press Return to quit.\n");
    fflush(stdout);
    fgets(line, sizeof line, stdin);
    return 0;
}
