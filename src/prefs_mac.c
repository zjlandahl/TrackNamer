/* prefs_mac.c -- see prefs_mac.h. */
#include <string.h>
#include <Files.h>
#include <Processes.h>
#include "prefs_mac.h"

#ifndef kOnSystemDisk
#define kOnSystemDisk (-32768)
#endif
#ifndef smSystemScript
#define smSystemScript (-1)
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

static const unsigned char kPrefsName[] = "\pTrackNamer Prefs";

static OSErr PrefsSpec(FSSpec *spec)
{
    short vRef;
    long dirID;
    OSErr err = FindFolder(kOnSystemDisk, 'pref', true, &vRef, &dirID);
    if (err)
        return err;
    err = FSMakeFSSpec(vRef, dirID, kPrefsName, spec);
    return err == fnfErr ? noErr : err;
}

void PrefsLoad(Prefs *p)
{
    FSSpec spec;
    short ref;
    char buf[1024];
    long n = sizeof buf;

    prefs_default(p);
    if (PrefsSpec(&spec) || FSpOpenDF(&spec, fsRdPerm, &ref))
        return;
    if (FSRead(ref, &n, buf) == noErr || n > 0)
        prefs_parse(p, buf, n);
    FSClose(ref);
}

OSErr PrefsSave(const Prefs *p)
{
    FSSpec spec;
    short ref;
    char buf[1024];
    long n = prefs_format(p, buf, sizeof buf);
    OSErr err;

    if (n < 0)
        return paramErr;
    if ((err = PrefsSpec(&spec)) != noErr)
        return err;
    err = FSpCreate(&spec, 'ttxt', 'TEXT', smSystemScript);  /* opens in SimpleText */
    if (err && err != dupFNErr)
        return err;
    if ((err = FSpOpenDF(&spec, fsRdWrPerm, &ref)) != noErr)
        return err;
    if ((err = SetEOF(ref, 0)) == noErr)
        err = FSWrite(ref, &n, buf);
    FSClose(ref);
    FlushVol(NULL, spec.vRefNum);
    return err;
}

/* ------------------------------------------------------------ player */

static int IsApp(FSSpec *spec)
{
    FInfo fi;
    return FSpGetFInfo(spec, &fi) == noErr && fi.fdType == 'APPL';
}

/* Apple Menu Items:AppleCD Audio Player (usually an alias). */
static OSErr FindInAppleMenu(FSSpec *app)
{
    short vRef;
    long dirID;
    Boolean isFolder, wasAlias;
    OSErr err = FindFolder(kOnSystemDisk, kAppleMenuFolderType, false, &vRef, &dirID);
    if (err)
        return err;
    if ((err = FSMakeFSSpec(vRef, dirID, "\pAppleCD Audio Player", app)) != noErr)
        return err;
    if ((err = ResolveAliasFile(app, true, &isFolder, &wasAlias)) != noErr)
        return err;
    return (!isFolder && IsApp(app)) ? noErr : fnfErr;
}

/* Desktop Database lookup by creator, on every mounted volume. */
static OSErr FindByCreator(OSType creator, FSSpec *app)
{
    HParamBlockRec vpb;
    DTPBRec dt;
    Str255 name;
    short i;

    for (i = 1;; i++) {
        memset(&vpb, 0, sizeof vpb);
        vpb.volumeParam.ioVolIndex = i;
        if (PBHGetVInfoSync(&vpb) != noErr)
            return fnfErr;
        memset(&dt, 0, sizeof dt);
        dt.ioVRefNum = vpb.volumeParam.ioVRefNum;
        if (PBDTGetPath(&dt) != noErr)
            continue;
        dt.ioNamePtr = name;
        dt.ioIndex = 0;
        dt.ioFileCreator = creator;
        if (PBDTGetAPPLSync(&dt) != noErr)
            continue;
        if (FSMakeFSSpec(vpb.volumeParam.ioVRefNum, dt.ioAPPLParID, name, app) == noErr &&
            IsApp(app))
            return noErr;
    }
}

OSErr OpenAppleCDPlayer(void)
{
    FSSpec app;
    LaunchParamBlockRec lp;

    if (FindInAppleMenu(&app) != noErr && FindByCreator('aucd', &app) != noErr)
        return fnfErr;
    memset(&lp, 0, sizeof lp);
    lp.launchBlockID = extendedBlock;
    lp.launchEPBLength = extendedBlockLen;
    lp.launchControlFlags = launchContinue | launchNoFileFlags;
    lp.launchAppSpec = &app;
    return LaunchApplication(&lp);
}
