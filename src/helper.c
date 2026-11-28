/*
 * helper.c -- TrackNamer Helper: a background-only app for Startup Items.
 *
 * Every 2 seconds it checks whether a disc has appeared in the CD drive.
 * When one does, it reads the TOC and looks the disc up in CD Remote
 * Programs (read-only). If the disc is new, or still has AppleCD Audio
 * Player's default names, it launches TrackNamer, which does the lookup,
 * asks any questions, saves, and quits. Discs that already have names are
 * left alone, so there's no Keep/Replace prompt on every insert.
 *
 * The helper never writes anything. It has no windows or menus; to stop it,
 * take it out of Startup Items and restart.
 */
#include <string.h>
#include <Events.h>
#include <Files.h>
#include <Processes.h>
#include <Resources.h>
#include "cdremote.h"
#include "cdtoc.h"
#include "prefs_mac.h"

#ifndef kOnSystemDisk
#define kOnSystemDisk (-32768)
#endif
#ifndef extendedBlock
#define extendedBlock 0x4C43
#endif
#ifndef extendedBlockLen
#define extendedBlockLen (sizeof(LaunchParamBlockRec) - 12)
#endif
#ifndef launchNoFileFlags
#define launchNoFileFlags 0x0800
#endif
#define kPrefsFolder 'pref'
#define kTrackNamer 'TrkN'

enum {
    kPollTicks = 120,  /* 2 seconds between checks */
    kTOCTries = 10     /* a new disc may take a while to spin up: ~20 s */
};

static int ProcessRunning(OSType sig)
{
    ProcessSerialNumber psn;
    ProcessInfoRec info;
    psn.highLongOfPSN = 0;
    psn.lowLongOfPSN = kNoProcess;
    while (GetNextProcess(&psn) == noErr) {
        memset(&info, 0, sizeof info);
        info.processInfoLength = sizeof info;
        if (GetProcessInformation(&psn, &info) == noErr && info.processSignature == sig)
            return 1;
    }
    return 0;
}

/* 1 if TrackNamer should look this disc up: it's not in the database, or it
   still has the player's default names. When unsure (no database, can't
   open it, damaged), say yes and let TrackNamer deal with it carefully. */
static int NeedsNames(const DiscTOC *toc)
{
    FSSpec db;
    short vRef, ref, saved = CurResFile();
    long dirID, len;
    Handle indx, strn;
    IndxEntry e, found;
    int idx, need = 1;

    if (FindFolder(kOnSystemDisk, kPrefsFolder, false, &vRef, &dirID) != noErr ||
        FSMakeFSSpec(vRef, dirID, "\pCD Remote Programs", &db) != noErr)
        return 1;
    ref = FSpOpenResFile(&db, fsRdPerm);
    if (ref == -1)
        return 1;
    UseResFile(ref);
    indx = Get1Resource('IndX', 128);
    if (indx) {
        indx_entry_for_toc(toc, &e);
        len = GetHandleSize(indx);
        idx = indx_find((unsigned char *)*indx, len, e.ntracks, e.length);
        if (idx >= 0 && indx_get((unsigned char *)*indx, len, idx, &found) == 0) {
            strn = Get1Resource('STR#', found.id);
            if (strn)
                need = strn_is_default((unsigned char *)*strn, GetHandleSize(strn));
        }
    }
    CloseResFile(ref);  /* read-only: nothing to write back */
    UseResFile(saved);
    return need;
}

static void LaunchTrackNamer(void)
{
    FSSpec app;
    LaunchParamBlockRec lp;
    if (FindAppByCreator(kTrackNamer, &app) != noErr)
        return;
    memset(&lp, 0, sizeof lp);
    lp.launchBlockID = extendedBlock;
    lp.launchEPBLength = extendedBlockLen;
    lp.launchControlFlags = launchContinue | launchNoFileFlags;  /* comes to the front */
    lp.launchAppSpec = &app;
    LaunchApplication(&lp);
}

/* Returns 1 when done with this disc (handled, or nothing to do), 0 to try
   again on the next poll (the drive is still spinning up). */
static int CheckDisc(void)
{
    static DiscTOC toc;
    int rc = CDReadTOC(&toc, NULL);
    if (rc == cdErrNoDisc)
        return 0;
    if (rc != noErr)            /* data-only CD, no driver, bad TOC */
        return 1;
    if (ProcessRunning(kTrackNamer))
        return 1;               /* it handles inserts itself */
    if (NeedsNames(&toc))
        LaunchTrackNamer();
    return 1;
}

int main(void)
{
    EventRecord ev;
    short drive = CDDriveNumber();
    int wasPresent = 0, tries = 0;

    if (drive == 0)
        return 0;               /* no AppleCD driver: nothing to watch */
    for (;;) {
        int present;
        WaitNextEvent(everyEvent, &ev, kPollTicks, NULL);
        present = CDDiscPresent(drive);
        if (present && !wasPresent)
            tries = kTOCTries;  /* new disc (also one already in at startup) */
        if (!present)
            tries = 0;
        if (tries > 0 && (CheckDisc() || --tries == 0))
            tries = 0;
        wasPresent = present;
    }
}
