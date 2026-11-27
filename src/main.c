/*
 * main.c -- TrackNamer: look up the inserted audio CD on GnuDB and save the
 * titles into AppleCD Audio Player's "CD Remote Programs" database.
 *
 * One window with a running status log. Looks up automatically at launch
 * and whenever a new disc is inserted; File > Look Up CD (Cmd-L) repeats it.
 * Cmd-. (or Esc) cancels a lookup in progress.
 */
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <Devices.h>
#include <Dialogs.h>
#include <Events.h>
#include <Fonts.h>
#include <Menus.h>
#include <Quickdraw.h>
#include <SegLoad.h>
#include <TextEdit.h>
#include <ToolUtils.h>
#include <Windows.h>

#include "cddb.h"
#include "cdremote.h"
#include "cdremote_mac.h"
#include "cdtoc.h"
#include "charset.h"
#include "discid.h"
#include "net.h"

/* Settings (a Prefs dialog comes in Phase 4) */
#define kServer "gnudb.gnudb.org"
#define kPort 8880
#define kHello "cddb hello tracknamer localhost TrackNamer 0.1"
#define kTitleFormat TITLE_ARTIST_ALBUM
#define kTimeout 30

enum { mApple = 128, mFile = 129, mEdit = 130 };
enum { iAbout = 1, iLookUp = 1, iQuit = 3 };
enum { kAboutAlert = 128, kChooseDialog = 129, kReplaceAlert = 130, kErrorAlert = 131,
       kPlayerAlert = 132 };
enum { kMaxChoices = 8, kFirstRadio = 4, kOK = 1, kCancel = 2 };
#ifndef osMask
#define osMask 0x8000
#endif

#define kMaxLines 15
#define kLineHeight 14

static WindowPtr gWin;
static Str255 gLines[kMaxLines];
static int gNumLines;
static int gQuit, gBusy, gNetReady;
static uint32_t gLastDiscID;
static Str255 gNewTitle;   /* for the replace alert */

/* ------------------------------------------------------------ status window */

static void CToPStr(const char *c, Str255 p)
{
    size_t n = strlen(c);
    if (n > 255)
        n = 255;
    p[0] = (unsigned char)n;
    memcpy(p + 1, c, n);
}

static void DrawStatus(void)
{
    GrafPtr old;
    int i;
    GetPort(&old);
    SetPort(gWin);
    EraseRect(&gWin->portRect);
    TextFont(kFontIDGeneva);
    TextSize(10);
    for (i = 0; i < gNumLines; i++) {
        MoveTo(10, 16 + i * kLineHeight);
        DrawString(gLines[i]);
    }
    SetPort(old);
}

/* Append a line (already MacRoman) and redraw at once: lookups block the
   event loop, so waiting for an update event would show nothing. */
static void SayP(ConstStringPtr s)
{
    if (gNumLines == kMaxLines) {
        memmove(gLines[0], gLines[1], sizeof(Str255) * (kMaxLines - 1));
        gNumLines--;
    }
    memcpy(gLines[gNumLines++], s, s[0] + 1);
    DrawStatus();
}

static void Say(const char *fmt, ...)
{
    char buf[512];
    Str255 p;
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof buf, fmt, ap);
    va_end(ap);
    CToPStr(buf, p);
    SayP(p);
}

/* Server text (UTF-8) -> MacRoman Pascal string. */
static void ServerToP(const char *s, Str255 p)
{
    p[0] = (unsigned char)text_to_macroman(s, (int)strlen(s), p + 1, 255);
}

static void ClearStatus(void)
{
    gNumLines = 0;
    DrawStatus();
}

static void ErrorAlert(const char *msg)
{
    Str255 p;
    CToPStr(msg, p);
    ParamText(p, "\p", "\p", "\p");
    InitCursor();
    StopAlert(kErrorAlert, NULL);
}

/* ------------------------------------------------------------ idle / cancel */

static void DoUpdate(WindowPtr w)
{
    BeginUpdate(w);
    if (w == gWin)
        DrawStatus();
    EndUpdate(w);
}

/* Called by net.c while waiting. Keeps the window drawn; Cmd-. or Esc cancels. */
static int Idle(void)
{
    EventRecord ev;
    if (WaitNextEvent(updateMask | keyDownMask | autoKeyMask | activMask | osMask,
                      &ev, 2, NULL)) {
        if (ev.what == updateEvt)
            DoUpdate((WindowPtr)ev.message);
        else if (ev.what == keyDown || ev.what == autoKey) {
            char c = (char)(ev.message & charCodeMask);
            if ((c == '.' && (ev.modifiers & cmdKey)) || c == 0x1B)
                return 1;
        }
    }
    return 0;
}

/* ------------------------------------------------------------ dialogs */

static int ChooseMatch(const CddbMatch *m, int n)
{
    DialogPtr dlg = GetNewDialog(kChooseDialog, NULL, (WindowPtr)-1);
    short item, type, i, sel = 0;
    Handle h;
    Rect box;
    Str255 p, count;

    if (!dlg)
        return 0;  /* no dialog resource: just take the first */
    NumToString(n, count);
    ParamText(count, "\p", "\p", "\p");
    for (i = 0; i < kMaxChoices; i++) {
        GetDialogItem(dlg, kFirstRadio + i, &type, &h, &box);
        if (i < n) {
            ServerToP(m[i].title, p);
            if (p[0] > 60) {  /* keep it inside the button */
                p[0] = 60;
                p[60] = 0xC9;  /* ellipsis */
            }
            SetControlTitle((ControlHandle)h, p);
            SetControlValue((ControlHandle)h, i == 0);
        } else {
            HideDialogItem(dlg, kFirstRadio + i);
        }
    }
    SetDialogDefaultItem(dlg, kOK);
    InitCursor();
    for (;;) {
        ModalDialog(NULL, &item);
        if (item == kOK || item == kCancel)
            break;
        if (item >= kFirstRadio && item < kFirstRadio + n) {
            sel = item - kFirstRadio;
            for (i = 0; i < n; i++) {
                GetDialogItem(dlg, kFirstRadio + i, &type, &h, &box);
                SetControlValue((ControlHandle)h, i == sel);
            }
        }
    }
    DisposeDialog(dlg);
    DrawStatus();
    return item == kOK ? sel : -1;
}

static int AskReplace(ConstStringPtr oldTitle)
{
    ParamText(oldTitle, gNewTitle, "\p", "\p");
    InitCursor();
    return CautionAlert(kReplaceAlert, NULL) == 2;  /* item 1 = Keep (default) */
}

/* ------------------------------------------------------------ lookup */

static OSErr Expect(NetConn *c, char *line, int size, int *code)
{
    OSErr err = NetRecvLine(c, line, size, kTimeout);
    *code = err ? -1 : cddb_code(line);
    return err;
}

static void NetFail(const char *what, OSErr err)
{
    if (err == userCanceledErr)
        Say("Canceled.");
    else
        Say("Network error while %s: %s (%d).", what, NetErrStr(err), err);
}

/* Talk to GnuDB. Returns 1 with `entry` filled, 0 on failure/no match. */
static int Lookup(const DiscTOC *toc, CddbEntry *entry, char *title, int titleMax)
{
    NetConn c;
    static char line[1100];
    static CddbMatch matches[kMaxChoices];
    unsigned long addr;
    int code, n = 0, pick = 0, found = 0;
    OSErr err;

    if (!gNetReady) {
        if ((err = NetInit()) != noErr) {
            Say("Can't start networking: %s (%d). Is TCP/IP set up?", NetErrStr(err), err);
            return 0;
        }
        NetSetIdleProc(Idle);
        gNetReady = 1;
    }
    Say("Looking up %s ...", kServer);
    if ((err = NetResolve(kServer, &addr, kTimeout)) != noErr) {
        NetFail("finding the server", err);
        return 0;
    }
    Say("Connecting (Cmd-. to cancel) ...");
    if ((err = NetConnect(&c, addr, kPort, kTimeout)) != noErr) {
        NetFail("connecting", err);
        return 0;
    }

    if ((err = Expect(&c, line, sizeof line, &code)) != noErr) {
        NetFail("waiting for the server", err);
        goto close;
    }
    if (code != 200 && code != 201) {
        Say("GnuDB is not accepting connections: %s", line);
        goto close;
    }
    if ((err = NetSendLine(&c, kHello)) || (err = Expect(&c, line, sizeof line, &code))) {
        NetFail("saying hello", err);
        goto close;
    }
    if (code != 200 && code != 402) {  /* 402 = already shook hands */
        Say("GnuDB refused the hello: %s", line);
        goto close;
    }
    if ((err = NetSendLine(&c, "proto 6")) || (err = Expect(&c, line, sizeof line, &code))) {
        NetFail("setting the protocol", err);
        goto close;
    }
    if (code / 100 != 2) {
        Say("GnuDB refused proto 6: %s", line);
        goto close;
    }

    cddb_query_cmd(toc, line, sizeof line);
    Say("Searching for disc %08lx ...", (unsigned long)cddb_disc_id(toc));
    if ((err = NetSendLine(&c, line)) || (err = Expect(&c, line, sizeof line, &code))) {
        NetFail("searching", err);
        goto close;
    }
    if (code == 200) {
        if (cddb_parse_match(line, &matches[0]) == 0)
            n = 1;
    } else if (code == 210 || code == 211) {
        for (;;) {
            if ((err = NetRecvLine(&c, line, sizeof line, kTimeout)) != noErr) {
                NetFail("reading the matches", err);
                goto close;
            }
            if (!strcmp(line, "."))
                break;
            if (n < kMaxChoices && cddb_parse_match(line, &matches[n]) == 0)
                n++;
        }
        if (code == 211)
            Say("No exact match; showing close matches.");
    } else if (code == 202) {
        Say("GnuDB doesn't know this disc.");
        goto close;
    } else {
        Say("GnuDB search failed: %s", line);
        goto close;
    }
    if (n == 0) {
        Say("GnuDB sent no usable matches.");
        goto close;
    }
    if (n > 1) {
        Say("%d matches; choose one.", n);
        pick = ChooseMatch(matches, n);
        if (pick < 0) {
            Say("Canceled.");
            goto close;
        }
    }

    cddb_read_cmd(&matches[pick], line, sizeof line);
    if ((err = NetSendLine(&c, line)) || (err = Expect(&c, line, sizeof line, &code))) {
        NetFail("reading the entry", err);
        goto close;
    }
    if (code != 210) {
        Say("GnuDB couldn't send the entry: %s", line);
        goto close;
    }
    cddb_entry_init(entry, toc_track_count(toc));
    for (;;) {
        if ((err = NetRecvLine(&c, line, sizeof line, kTimeout)) != noErr) {
            NetFail("reading the entry", err);
            goto close;
        }
        if (cddb_entry_line(entry, line))
            break;
    }
    cddb_disc_title(entry, kTitleFormat, title, titleMax);
    found = 1;
    NetSendLine(&c, "quit");  /* the server may hang up before answering: fine */
close:
    NetClose(&c);
    return found;
}

static void SaveTitles(const DiscTOC *toc, const CddbEntry *entry)
{
    static unsigned char strn[STRN_MAX];
    long len = strn_build_from_entry(entry, kTitleFormat, strn);
    const unsigned char *s;
    const char *step = "";
    SaveResult res;
    OSErr err;
    char msg[400];

    if (len < 0) {
        Say("Out of memory building the titles.");
        return;
    }
    gNewTitle[0] = (unsigned char)strn_get(strn, len, 0, &s);
    memcpy(gNewTitle + 1, s, gNewTitle[0]);

    for (;;) {
        err = CDRemoteSave(toc, strn, len, AskReplace, &res, &step);
        if (err != fBsyErr)
            break;
        InitCursor();
        if (CautionAlert(kPlayerAlert, NULL) != 1) {  /* 1 = Try Again */
            Say("Not saved: AppleCD Audio Player is open.");
            return;
        }
    }
    if (err) {
        if (err == -1)
            snprintf(msg, sizeof msg, "CD Remote Programs looks damaged, so TrackNamer "
                     "did not change it. (While %s.)", step);
        else
            snprintf(msg, sizeof msg, "Couldn't save the titles (error %d while %s). "
                     "CD Remote Programs was left as it was.", err, step);
        Say("%s", msg);
        ErrorAlert(msg);
        return;
    }
    switch (res) {
    case SAVE_ADDED: Say("Saved as a new disc."); break;
    case SAVE_FILLED: Say("Saved (replaced the player's default names)."); break;
    case SAVE_REPLACED: Say("Saved (replaced the old names)."); break;
    case SAVE_SKIPPED: Say("Kept the existing names; nothing changed."); return;
    }
    Say("Open AppleCD Audio Player to see the titles.");
}

static void DoLookup(int quietIfNoDisc)
{
    DiscTOC toc;
    static CddbEntry *entry;
    char title[2 * CDDB_TITLE_MAX + 4];
    Str255 p;
    OSErr osErr;
    int rc, secs;

    if (gBusy)
        return;
    gBusy = 1;
    if (!entry && !(entry = malloc(sizeof *entry))) {
        Say("Out of memory.");
        gBusy = 0;
        return;
    }
    ClearStatus();
    rc = CDReadTOC(&toc, &osErr);
    if (rc == cdErrNoDriver) {
        Say("No AppleCD driver found (error %d).", osErr);
    } else if (rc == cdErrNoDisc) {
        if (!quietIfNoDisc)
            SysBeep(5);
        Say("No audio CD in the drive.");
        Say("Insert one; TrackNamer looks it up automatically.");
    } else if (rc == cdErrBadTOC) {
        Say("Couldn't read the CD's table of contents.");
    } else if (rc == cdErrNoAudio) {
        Say("This CD has no audio tracks.");
    } else {
        secs = (int)(toc.leadout / 75);
        gLastDiscID = cddb_disc_id(&toc);
        Say("Audio CD: %d tracks, %d:%02d (disc ID %08lx).", toc_track_count(&toc),
               secs / 60, secs % 60, (unsigned long)gLastDiscID);
        if (Lookup(&toc, entry, title, sizeof title)) {
            ServerToP(title, p);
            SayP("\pFound:");
            SayP(p);
            SaveTitles(&toc, entry);
        }
    }
    gBusy = 0;
}

/* A disk was inserted: if it is a different audio CD, look it up. */
static void DiskInserted(void)
{
    DiscTOC toc;
    if (CDReadTOC(&toc, NULL) == noErr && cddb_disc_id(&toc) != gLastDiscID)
        DoLookup(1);
}

/* ------------------------------------------------------------ menus/events */

static void DoMenu(long choice)
{
    short menu = HiWord(choice), item = LoWord(choice);
    Str255 name;
    switch (menu) {
    case mApple:
        if (item == iAbout) {
            InitCursor();
            NoteAlert(kAboutAlert, NULL);
        } else {
            GetMenuItemText(GetMenuHandle(mApple), item, name);
            OpenDeskAcc(name);
        }
        break;
    case mFile:
        if (item == iLookUp)
            DoLookup(0);
        else if (item == iQuit)
            gQuit = 1;
        break;
    case mEdit:
        SystemEdit(item - 1);
        break;
    }
    HiliteMenu(0);
}

static void DoMouseDown(EventRecord *ev)
{
    WindowPtr w;
    short part = FindWindow(ev->where, &w);
    switch (part) {
    case inMenuBar:
        DoMenu(MenuSelect(ev->where));
        break;
    case inSysWindow:
        SystemClick(ev, w);
        break;
    case inDrag:
        DragWindow(w, ev->where, &qd.screenBits.bounds);
        break;
    case inGoAway:
        if (TrackGoAway(w, ev->where))
            gQuit = 1;
        break;
    case inContent:
        if (w != FrontWindow())
            SelectWindow(w);
        break;
    }
}

int main(void)
{
    EventRecord ev;
    Handle mbar;

    InitGraf(&qd.thePort);
    InitFonts();
    InitWindows();
    InitMenus();
    TEInit();
    InitDialogs(NULL);
    InitCursor();
    FlushEvents(everyEvent, 0);

    mbar = GetNewMBar(128);
    SetMenuBar(mbar);
    AppendResMenu(GetMenuHandle(mApple), 'DRVR');
    DrawMenuBar();

    gWin = GetNewWindow(128, NULL, (WindowPtr)-1);
    if (!gWin)
        ExitToShell();
    SetPort(gWin);
    DrawStatus();

    DoLookup(1);

    while (!gQuit) {
        if (!WaitNextEvent(everyEvent, &ev, 30, NULL))
            continue;
        switch (ev.what) {
        case mouseDown:
            DoMouseDown(&ev);
            break;
        case keyDown:
        case autoKey:
            if (ev.modifiers & cmdKey)
                DoMenu(MenuKey((char)(ev.message & charCodeMask)));
            break;
        case updateEvt:
            DoUpdate((WindowPtr)ev.message);
            break;
        case diskEvt:
            if (HiWord(ev.message) == noErr)
                DiskInserted();
            break;
        }
    }
    if (gNetReady)
        NetShutdown();
    return 0;
}
