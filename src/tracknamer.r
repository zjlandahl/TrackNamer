/* tracknamer.r -- TrackNamer resources (Rez, Retro68 RIncludes).
   Line breaks inside dialog text are written as \0x0D (a real CR). */
#include "Dialogs.r"
#include "Menus.r"
#include "Processes.r"
#include "Windows.r"
#include "MacTypes.r"
#include "Finder.r"
#include "Icons.r"

#include "icon.r"

resource 'vers' (1) {
    0x00, 0x61, release, 0x00, verUS,
    "0.6.1",
    "0.6.1, looks up audio CDs on GnuDB"
};

resource 'MBAR' (128) { { 128, 129, 130 } };

resource 'MENU' (128) {
    128, textMenuProc, 0x7FFFFFFD, enabled, apple,
    {
        "About TrackNamer...", noIcon, noKey, noMark, plain;
        "-", noIcon, noKey, noMark, plain;
    }
};

resource 'MENU' (129) {
    129, textMenuProc, 0x7FFFFFFB, enabled, "File",
    {
        "Look Up CD", noIcon, "L", noMark, plain;
        "Preferences...", noIcon, noKey, noMark, plain;
        "-", noIcon, noKey, noMark, plain;
        "Quit", noIcon, "Q", noMark, plain;
    }
};

resource 'MENU' (130) {
    130, textMenuProc, 0x7FFFFFFD, enabled, "Edit",
    {
        "Undo", noIcon, "Z", noMark, plain;
        "-", noIcon, noKey, noMark, plain;
        "Cut", noIcon, "X", noMark, plain;
        "Copy", noIcon, "C", noMark, plain;
        "Paste", noIcon, "V", noMark, plain;
        "Clear", noIcon, noKey, noMark, plain;
    }
};

resource 'WIND' (128) {
    { 50, 20, 280, 500 }, noGrowDocProc, visible, goAway, 0,
    "TrackNamer", noAutoCenter
};

/* About */
resource 'ALRT' (128) {
    { 0, 0, 130, 360 }, 128,
    { OK, visible, silent; OK, visible, silent; OK, visible, silent; OK, visible, silent },
    alertPositionMainScreen
};
resource 'DITL' (128) {
    {
        { 95, 270, 115, 340 }, Button { enabled, "OK" };
        { 12, 20, 85, 340 }, StaticText { disabled,
            "TrackNamer 0.6.1\0x0D\0x0DLooks up the inserted audio CD on GnuDB and saves "
            "the disc and track titles for AppleCD Audio Player." };
    }
};

/* Choose one of several matches. ^0 = number of matches. */
resource 'DLOG' (129) {
    { 0, 0, 250, 440 }, dBoxProc, visible, noGoAway, 0, 129, "", alertPositionMainScreen
};
resource 'DITL' (129) {
    {
        { 218, 350, 238, 425 }, Button { enabled, "Use" };
        { 218, 260, 238, 335 }, Button { enabled, "Cancel" };
        { 10, 15, 28, 425 }, StaticText { disabled, "GnuDB has ^0 entries for this disc. Choose one:" };
        { 36, 25, 54, 425 }, RadioButton { enabled, "1" };
        { 58, 25, 76, 425 }, RadioButton { enabled, "2" };
        { 80, 25, 98, 425 }, RadioButton { enabled, "3" };
        { 102, 25, 120, 425 }, RadioButton { enabled, "4" };
        { 124, 25, 142, 425 }, RadioButton { enabled, "5" };
        { 146, 25, 164, 425 }, RadioButton { enabled, "6" };
        { 168, 25, 186, 425 }, RadioButton { enabled, "7" };
        { 190, 25, 208, 425 }, RadioButton { enabled, "8" };
    }
};

/* Disc already named. ^0 = current title, ^1 = GnuDB title.
   Item 1 (default) = Keep: the safe choice. */
resource 'ALRT' (130) {
    { 0, 0, 196, 400 }, 130,
    { OK, visible, sound1; OK, visible, sound1; OK, visible, sound1; OK, visible, sound1 },
    alertPositionMainScreen
};
/* Text box: 9 lines of Chicago 12 (16 px each). A 63-character title
   (STRN_TITLE_MAX) wraps to at most 3 lines: 1 + 3 + 1 + 1 + 3 = 9. */
resource 'DITL' (130) {
    {
        { 164, 300, 184, 385 }, Button { enabled, "Keep" };
        { 164, 200, 184, 285 }, Button { enabled, "Replace" };
        { 10, 70, 154, 385 }, StaticText { disabled,
            "This disc already has names:\0x0D\"^0\"\0x0D\0x0DReplace them with GnuDB's titles?\0x0D\"^1\"" };
    }
};

/* Error. ^0 = message. */
resource 'ALRT' (131) {
    { 0, 0, 120, 380 }, 131,
    { OK, visible, sound1; OK, visible, sound1; OK, visible, sound1; OK, visible, sound1 },
    alertPositionMainScreen
};
resource 'DITL' (131) {
    {
        { 88, 290, 108, 365 }, Button { enabled, "OK" };
        { 10, 70, 80, 365 }, StaticText { disabled, "^0" };
    }
};

/* AppleCD Audio Player is running. */
resource 'ALRT' (132) {
    { 0, 0, 120, 380 }, 132,
    { OK, visible, sound1; OK, visible, sound1; OK, visible, sound1; OK, visible, sound1 },
    alertPositionMainScreen
};
resource 'DITL' (132) {
    {
        { 88, 270, 108, 365 }, Button { enabled, "Try Again" };
        { 88, 170, 108, 255 }, Button { enabled, "Cancel" };
        { 10, 70, 80, 365 }, StaticText { disabled,
            "AppleCD Audio Player is open. Quit it so TrackNamer can save the titles, "
            "then click Try Again." };
    }
};

resource 'SIZE' (-1) {
    reserved, acceptSuspendResumeEvents, reserved, canBackground,
    doesActivateOnFGSwitch, backgroundAndForeground, dontGetFrontClicks,
    ignoreChildDiedEvents, is32BitCompatible, notHighLevelEventAware,
    onlyLocalHLEvents, notStationeryAware, dontUseTextEditServices,
    reserved, reserved, reserved,
    512 * 1024,
    384 * 1024
};

/* Preferences */
resource 'DLOG' (133) {
    { 0, 0, 275, 360 }, dBoxProc, visible, noGoAway, 0, 133, "", alertPositionMainScreen
};
resource 'DITL' (133) {
    {
        { 240, 270, 260, 345 }, Button { enabled, "Save" };
        { 240, 180, 260, 255 }, Button { enabled, "Cancel" };
        { 240, 15, 260, 95 }, Button { enabled, "Defaults" };
        { 15, 15, 31, 115 }, StaticText { disabled, "GnuDB server:" };
        { 15, 120, 31, 345 }, EditText { enabled, "" };
        { 43, 15, 59, 115 }, StaticText { disabled, "Port:" };
        { 43, 120, 59, 180 }, EditText { enabled, "" };
        { 71, 15, 87, 115 }, StaticText { disabled, "Hello name:" };
        { 71, 120, 87, 260 }, EditText { enabled, "" };
        { 101, 15, 117, 115 }, StaticText { disabled, "Disc title:" };
        { 101, 120, 119, 345 }, RadioButton { enabled, "Artist - Album" };
        { 121, 120, 139, 345 }, RadioButton { enabled, "Album only" };
        { 149, 15, 167, 345 }, CheckBox { enabled, "Open AppleCD Audio Player after saving" };
        { 199, 15, 229, 345 }, StaticText { disabled,
            "GnuDB asks for a name with each lookup. It doesn't need to be a real one." };
        { 171, 15, 189, 345 }, CheckBox { enabled, "Quit TrackNamer after saving" };
    }
};

/* Finder bundle: ties the icon to creator 'TrkN'. */
data 'TrkN' (0, "Owner resource") { $"10" "TrackNamer 0.6.1" };
resource 'FREF' (128) { 'APPL', 0, "" };
resource 'BNDL' (128) {
    'TrkN', 0,
    {
        'ICN#', { 0, 128 };
        'FREF', { 0, 128 };
    }
};
