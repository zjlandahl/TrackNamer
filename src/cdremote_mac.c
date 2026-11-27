/* cdremote_mac.c -- see cdremote_mac.h. */
#include <string.h>
#include <Files.h>
#include <MacMemory.h>
#include <Processes.h>
#include <Resources.h>
#include "cdremote.h"
#include "cdremote_mac.h"

#ifndef kOnSystemDisk
#define kOnSystemDisk (-32768)
#endif
#ifndef smSystemScript
#define smSystemScript (-1)  /* Script.h isn't in Multiversal */
#endif
#define kPrefsFolder 'pref'
#define kDamagedErr (-1)   /* our own: database is damaged, refusing to write */

static const unsigned char kDBName[] = "\pCD Remote Programs";
static const unsigned char kBakName[] = "\pCD Remote Programs.bak";

/* ------------------------------------------------------------ player check */

int CDRemotePlayerRunning(void)
{
    ProcessSerialNumber psn;
    ProcessInfoRec info;
    Str255 name;
    psn.highLongOfPSN = 0;
    psn.lowLongOfPSN = kNoProcess;
    while (GetNextProcess(&psn) == noErr) {
        memset(&info, 0, sizeof info);
        info.processInfoLength = sizeof info;
        info.processName = name;
        name[0] = 0;
        if (GetProcessInformation(&psn, &info) != noErr)
            continue;
        if (info.processSignature == 'aucd' ||
            (name[0] >= 13 && !memcmp(name + 1, "AppleCD Audio", 13)))
            return 1;
    }
    return 0;
}

/* ------------------------------------------------------------ file copy */

static OSErr CopyFork(FSSpec *src, FSSpec *dst, int rsrc)
{
    short in, out;
    OSErr err, err2;
    static char buf[4096];
    long n;

    err = rsrc ? FSpOpenRF(src, fsRdPerm, &in) : FSpOpenDF(src, fsRdPerm, &in);
    if (err)
        return err;
    err = rsrc ? FSpOpenRF(dst, fsRdWrPerm, &out) : FSpOpenDF(dst, fsRdWrPerm, &out);
    if (err) {
        FSClose(in);
        return err;
    }
    SetEOF(out, 0);
    for (;;) {
        n = sizeof buf;
        err = FSRead(in, &n, buf);
        if (n > 0 && (err == noErr || err == eofErr)) {
            err2 = FSWrite(out, &n, buf);
            if (err2) {
                err = err2;
                break;
            }
        }
        if (err == eofErr) {
            err = noErr;
            break;
        }
        if (err)
            break;
    }
    FSClose(in);
    err2 = FSClose(out);
    return err ? err : err2;
}

/* Copy both forks and the Finder type/creator; replaces dst. */
static OSErr CopyFile(FSSpec *src, FSSpec *dst)
{
    FInfo fi;
    OSErr err = FSpGetFInfo(src, &fi);
    if (err)
        return err;
    err = FSpDelete(dst);
    if (err && err != fnfErr)
        return err;
    if ((err = FSpCreate(dst, fi.fdCreator, fi.fdType, smSystemScript)) != noErr)
        return err;
    if ((err = CopyFork(src, dst, 0)) == noErr && (err = CopyFork(src, dst, 1)) == noErr)
        err = FSpSetFInfo(dst, &fi);
    if (err)
        FSpDelete(dst);
    return err;
}

/* ------------------------------------------------------------ resources */

/* Replace a resource's contents, or add it if it doesn't exist. */
static OSErr PutResource(ResType type, short id, const void *data, long len)
{
    Handle h = Get1Resource(type, id);
    OSErr err;
    if (h) {
        SetHandleSize(h, len);
        if ((err = MemError()) != noErr)
            return err;
        BlockMoveData(data, *h, len);
        ChangedResource(h);
        return ResError();
    }
    if ((err = PtrToHand(data, &h, len)) != noErr)
        return err;
    AddResource(h, type, id, "\p");
    if ((err = ResError()) != noErr)
        DisposeHandle(h);
    return err;
}

static int ResourceExists(ResType type, short id)
{
    Handle h;
    SetResLoad(false);
    h = Get1Resource(type, id);
    SetResLoad(true);
    return h != NULL;
}

/* A new ID free for both ProG and STR#, >= 128 like the player's. */
static short NewDiscID(void)
{
    short id;
    int tries;
    for (tries = 0; tries < 1000; tries++) {
        id = Unique1ID('STR#');
        if (id >= 128 && !ResourceExists('ProG', id))
            return id;
    }
    return 0;
}

/* ------------------------------------------------------------ save */

OSErr CDRemoteSave(const DiscTOC *toc, const unsigned char *strn, long strnLen,
                   AskReplaceProc ask, SaveResult *result, const char **step)
{
    FSSpec db, bak;
    short vRef, ref = -1, saved = CurResFile(), id;
    long dirID, len;
    int existed, haveBackup = 0, idx, modified = 0;
    Handle indx;
    IndxEntry e;
    unsigned char prog[2 + 2 * DISC_MAX_TRACKS];
    long progLen;
    OSErr err;

    *result = SAVE_SKIPPED;
    *step = "checking AppleCD Audio Player";
    if (CDRemotePlayerRunning())
        return fBsyErr;

    *step = "finding the Preferences folder";
    if ((err = FindFolder(kOnSystemDisk, kPrefsFolder, true, &vRef, &dirID)) != noErr)
        return err;
    err = FSMakeFSSpec(vRef, dirID, kDBName, &db);
    if (err != noErr && err != fnfErr)
        return err;
    existed = (err == noErr);
    FSMakeFSSpec(vRef, dirID, kBakName, &bak);

    if (existed) {
        *step = "backing up CD Remote Programs";
        if ((err = CopyFile(&db, &bak)) != noErr)
            return err;
        haveBackup = 1;
    } else {
        *step = "creating CD Remote Programs";
        FSpCreateResFile(&db, CDREMOTE_FILE_CREATOR, CDREMOTE_FILE_TYPE, smSystemScript);
        if ((err = ResError()) != noErr)
            return err;
    }

    *step = "opening CD Remote Programs";
    ref = FSpOpenResFile(&db, fsRdWrPerm);
    if (ref == -1) {
        err = ResError();
        goto fail;
    }
    UseResFile(ref);

    *step = "reading the disc index";
    indx = Get1Resource('IndX', 128);
    if (!indx) {
        unsigned char empty[4];
        if (existed) {  /* a real database always has one: don't guess */
            err = kDamagedErr;
            goto fail;
        }
        indx_new(empty);
        if ((err = PutResource('IndX', 128, empty, 4)) != noErr)
            goto fail;
        modified = 1;
        indx = Get1Resource('IndX', 128);
        if (!indx) {
            err = ResError() ? ResError() : resNotFound;
            goto fail;
        }
    }
    HNoPurge(indx);
    len = GetHandleSize(indx);
    if (indx_count((unsigned char *)*indx, len) < 0) {
        err = kDamagedErr;
        goto fail;
    }

    indx_entry_for_toc(toc, &e);
    progLen = prog_build_default(toc, prog);
    idx = indx_find((unsigned char *)*indx, len, e.ntracks, e.length);

    if (idx >= 0) {
        Handle old;
        IndxEntry found;
        indx_get((unsigned char *)*indx, len, idx, &found);
        id = found.id;
        old = Get1Resource('STR#', id);
        if (old && !strn_is_default((unsigned char *)*old, GetHandleSize(old))) {
            Str255 title;
            const unsigned char *s;
            int n;
            HLock(old);
            n = strn_get((unsigned char *)*old, GetHandleSize(old), 0, &s);
            title[0] = n > 0 ? (unsigned char)n : 0;
            if (n > 0)
                memcpy(title + 1, s, n);
            HUnlock(old);
            if (!ask(title)) {
                *result = SAVE_SKIPPED;
                CloseResFile(ref);  /* nothing changed */
                UseResFile(saved);
                return noErr;
            }
            *result = SAVE_REPLACED;
        } else {
            *result = SAVE_FILLED;
        }
        *step = "writing the titles";
        if ((err = PutResource('STR#', id, strn, strnLen)) != noErr)
            goto fail;
        modified = 1;
        /* titles are stored in play order, so reset the program to match */
        if ((err = PutResource('ProG', id, prog, progLen)) != noErr)
            goto fail;
    } else {
        *step = "adding the disc";
        if ((id = NewDiscID()) == 0) {
            err = ResError() ? ResError() : dupFNErr;
            goto fail;
        }
        e.id = id;
        if ((err = PutResource('STR#', id, strn, strnLen)) != noErr)
            goto fail;
        modified = 1;
        if ((err = PutResource('ProG', id, prog, progLen)) != noErr)
            goto fail;
        SetHandleSize(indx, len + INDX_ENTRY_SIZE);
        if ((err = MemError()) != noErr)
            goto fail;
        if (indx_append((unsigned char *)*indx, len, len + INDX_ENTRY_SIZE, &e) < 0) {
            err = kDamagedErr;
            goto fail;
        }
        ChangedResource(indx);
        if ((err = ResError()) != noErr)
            goto fail;
        *result = SAVE_ADDED;
    }

    *step = "saving CD Remote Programs";
    UpdateResFile(ref);
    if ((err = ResError()) != noErr)
        goto fail;
    CloseResFile(ref);
    UseResFile(saved);
    return ResError();

fail:
    if (ref != -1)
        CloseResFile(ref);
    UseResFile(saved);
    if (modified || !existed) {
        if (haveBackup)
            CopyFile(&bak, &db);   /* put the original back */
        else if (!existed)
            FSpDelete(&db);        /* remove the half-made new file */
    }
    *result = SAVE_SKIPPED;
    return err;
}
