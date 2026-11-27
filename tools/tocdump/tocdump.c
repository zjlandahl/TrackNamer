/*
 * TOCDump -- Phase 0 helper for TrackNamer.
 *
 * Reads the audio CD's table of contents from the .AppleCD driver and
 * appends it to "TOC dump.txt" next to the app (and prints it to the
 * console window). Output format is documented in docs/research.md and
 * read by tools/cdrp_dump.py.
 *
 * ReadTOC (csCode 100) parameter layouts, from Apple's CDTool sample
 * (cd.h ReadTOCRec) and Sprocket Invaders CD_Utils.c:
 *   type 1: out csParam byte 0 = first track (BCD), byte 1 = last track (BCD)
 *   type 2: out csParam bytes 0..2 = lead-out M,S,F (BCD)  [not in any sample:
 *           raw bytes are logged so this can be checked]
 *   type 3: in  csParam[1..2] = buffer ptr, csParam[3] = buffer length,
 *               high byte of csParam[4] = start track (BCD)
 *           out buffer, 4 bytes per track: control, M, S, F (BCD)
 */
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <Devices.h>
#include <Files.h>
#include <OSUtils.h>
#include <MacMemory.h>

#define csReadTOC 100

static int bcd(unsigned char b) { return (b >> 4) * 10 + (b & 0x0F); }
static unsigned char tobcd(int n) { return (unsigned char)(((n / 10) << 4) | (n % 10)); }

static char gOut[4096];
static int gLen;

static void emit(const char *fmt, ...)
{
    char line[256];
    int n;
    va_list ap;
    va_start(ap, fmt);
    n = vsprintf(line, fmt, ap);
    va_end(ap);
    fputs(line, stdout);
    if (gLen + n < (int)sizeof gOut) {
        int i;
        for (i = 0; i < n; i++)  /* Mac text files use CR line endings */
            gOut[gLen++] = line[i] == '\n' ? '\r' : line[i];
    }
}

static short FindCDDrive(short refNum)
{
    QHdrPtr q = &LMGetDrvQHdr();  /* low-mem DrvQHdr at $308 */
    DrvQEl *e;
    for (e = (DrvQEl *)q->qHead; e; e = (DrvQEl *)e->qLink)
        if (e->dQRefNum == refNum)
            return e->dQDrive;
    return 1;  /* what Sprocket Invaders uses */
}

static OSErr ReadTOC(short ref, short drive, CntrlParam *pb, short type)
{
    memset(pb, 0, sizeof *pb);
    pb->ioCRefNum = ref;
    pb->ioVRefNum = drive;
    pb->csCode = csReadTOC;
    pb->csParam[0] = type;
    return PBControlSync((ParmBlkPtr)pb);
}

static void SaveFile(void)
{
    short ref;
    long count = gLen;
    OSErr err;
    HCreate(0, 0, "\pTOC dump.txt", 'ttxt', 'TEXT');  /* dupFNErr is fine */
    err = HOpenDF(0, 0, "\pTOC dump.txt", fsRdWrPerm, &ref);
    if (err) {
        printf("!! could not open TOC dump.txt (error %d)\n", err);
        return;
    }
    SetFPos(ref, fsFromLEOF, 0);
    err = FSWrite(ref, &count, gOut);
    FSClose(ref);
    FlushVol(NULL, 0);
    printf(err ? "!! write error %d\n" : "Appended to \"TOC dump.txt\".\n", err);
}

int main(void)
{
    short ref, drive;
    CntrlParam pb;
    unsigned char *p = (unsigned char *)pb.csParam;
    unsigned char addr[4];
    char label[80];
    int first, last, t;
    OSErr err;

    printf("TOCDump 1.0 -- TrackNamer Phase 0\n\n");
    printf("Label for this disc (e.g. artist/album), then Return:\n> ");
    fflush(stdout);
    if (!fgets(label, sizeof label, stdin))
        label[0] = 0;
    label[strcspn(label, "\r\n")] = 0;

    err = OpenDriver("\p.AppleCD", &ref);
    if (err) {
        printf("!! OpenDriver(.AppleCD) failed: %d\n", err);
        goto done;
    }
    drive = FindCDDrive(ref);

    if ((err = ReadTOC(ref, drive, &pb, 1)) != noErr) {
        printf("!! ReadTOC type 1 failed: %d (is an audio CD in the drive?)\n", err);
        goto done;
    }
    first = bcd(p[0]);
    last = bcd(p[1]);

    gLen = 0;
    emit("# tocdump v1\n");
    emit("# disc: %s\n", label);
    emit("# driver ref %d, drive %d\n", ref, drive);
    emit("first %d\nlast %d\n", first, last);

    for (t = first; t <= last; t++) {
        memset(addr, 0, sizeof addr);
        memset(&pb, 0, sizeof pb);
        pb.ioCRefNum = ref;
        pb.ioVRefNum = drive;
        pb.csCode = csReadTOC;
        pb.csParam[0] = 3;
        *(long *)&pb.csParam[1] = (long)addr;
        pb.csParam[3] = sizeof addr;
        p[8] = tobcd(t);  /* high byte of csParam[4] */
        if ((err = PBControlSync((ParmBlkPtr)&pb)) != noErr) {
            emit("# !! ReadTOC type 3, track %d failed: %d\n", t, err);
            continue;
        }
        emit("track %d %02d:%02d:%02d %s  # ctrl $%02X\n", t, bcd(addr[1]), bcd(addr[2]),
             bcd(addr[3]), (addr[0] & 0x04) ? "data" : "audio", addr[0]);
    }

    if ((err = ReadTOC(ref, drive, &pb, 2)) != noErr) {
        emit("# !! ReadTOC type 2 failed: %d\n", err);
    } else {
        emit("leadout %02d:%02d:%02d\n", bcd(p[0]), bcd(p[1]), bcd(p[2]));
        emit("# type 2 raw csParam bytes: %02X %02X %02X %02X %02X\n\n",
             p[0], p[1], p[2], p[3], p[4]);
    }
    SaveFile();

done:
    printf("\nPress Return to quit.\n");
    fflush(stdout);
    fgets(label, sizeof label, stdin);
    return 0;
}
