/* cdtoc.c -- see cdtoc.h. Same calls as tools/tocdump, which ran on the LC 575. */
#include <string.h>
#include <Devices.h>
#include <Files.h>
#include <LowMem.h>
#include <OSUtils.h>
#include "cdtoc.h"

#define csReadTOC 100

static short FindCDDrive(short refNum)
{
    QHdrPtr q = &LMGetDrvQHdr();
    DrvQEl *e;
    for (e = (DrvQEl *)q->qHead; e; e = (DrvQEl *)e->qLink)
        if (e->dQRefNum == refNum)
            return e->dQDrive;
    return 1;
}

static OSErr ReadTOCType(short ref, short drive, CntrlParam *pb, short type)
{
    memset(pb, 0, sizeof *pb);
    pb->ioCRefNum = ref;
    pb->ioVRefNum = drive;
    pb->csCode = csReadTOC;
    pb->csParam[0] = type;
    return PBControlSync((ParmBlkPtr)pb);
}

int CDReadTOC(DiscTOC *toc, OSErr *osErr)
{
    short ref, drive;
    CntrlParam pb;
    unsigned char *p = (unsigned char *)pb.csParam;
    unsigned char addr[4];
    OSErr err, dummy;
    int t;

    if (!osErr)
        osErr = &dummy;
    *osErr = noErr;
    memset(toc, 0, sizeof *toc);

    if ((err = OpenDriver("\p.AppleCD", &ref)) != noErr) {
        *osErr = err;
        return cdErrNoDriver;
    }
    drive = FindCDDrive(ref);

    /* type 1: first and last track (BCD) */
    if ((err = ReadTOCType(ref, drive, &pb, 1)) != noErr) {
        *osErr = err;
        return cdErrNoDisc;
    }
    toc->first = bcd_to_int(p[0]);
    toc->last = bcd_to_int(p[1]);
    if (toc->first < 1 || toc->last > DISC_MAX_TRACKS || toc->first > toc->last)
        return cdErrBadTOC;

    /* type 3: each track's start, 4 bytes: control, M, S, F (BCD) */
    for (t = toc->first; t <= toc->last; t++) {
        memset(addr, 0, sizeof addr);
        memset(&pb, 0, sizeof pb);
        pb.ioCRefNum = ref;
        pb.ioVRefNum = drive;
        pb.csCode = csReadTOC;
        pb.csParam[0] = 3;
        *(long *)&pb.csParam[1] = (long)addr;
        pb.csParam[3] = sizeof addr;
        p[8] = int_to_bcd(t);  /* high byte of csParam[4] */
        if ((err = PBControlSync((ParmBlkPtr)&pb)) != noErr) {
            *osErr = err;
            return cdErrNoDisc;
        }
        toc->ctrl[t] = addr[0];
        if (msf_bcd_to_frames(addr + 1, &toc->start[t]) != 0)
            return cdErrBadTOC;
    }

    /* type 2: lead-out M, S, F (BCD) in csParam bytes 0..2 */
    if ((err = ReadTOCType(ref, drive, &pb, 2)) != noErr) {
        *osErr = err;
        return cdErrNoDisc;
    }
    if (msf_bcd_to_frames(p, &toc->leadout) != 0 || !toc_valid(toc))
        return cdErrBadTOC;
    if (CDAudioTrackCount(toc) == 0)
        return cdErrNoAudio;
    return noErr;
}

int CDAudioTrackCount(const DiscTOC *toc)
{
    int t, n = 0;
    for (t = toc->first; t <= toc->last; t++)
        if (!(toc->ctrl[t] & 0x04))
            n++;
    return n;
}

short CDDriveNumber(void)
{
    short ref;
    if (OpenDriver("\p.AppleCD", &ref) != noErr)
        return 0;
    return FindCDDrive(ref);
}

int CDDiscPresent(short drive)
{
    QHdrPtr q = &LMGetDrvQHdr();
    DrvQEl *e;
    HParamBlockRec pb;
    short i;

    /* a mounted volume on the CD drive (Audio CD Access mounts audio CDs) */
    for (i = 1;; i++) {
        memset(&pb, 0, sizeof pb);
        pb.volumeParam.ioVolIndex = i;
        if (PBHGetVInfoSync(&pb) != noErr)
            break;
        if (pb.volumeParam.ioVDrvInfo == drive)
            return 1;
    }
    /* or the driver's "disk in place" byte, 3 bytes before the queue element */
    for (e = (DrvQEl *)q->qHead; e; e = (DrvQEl *)e->qLink)
        if (e->dQDrive == drive) {
            unsigned char dip = ((unsigned char *)e)[-3];
            return dip == 1 || dip == 2;
        }
    return 0;
}
