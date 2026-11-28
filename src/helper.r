/* helper.r -- TrackNamer Helper resources (background-only, no UI). */
#include "Processes.r"
#include "MacTypes.r"
#include "Finder.r"
#include "Icons.r"

#include "icon.r"

resource 'vers' (1) {
    0x00, 0x10, release, 0x00, verUS,
    "0.1",
    "0.1, opens TrackNamer when a new audio CD is inserted"
};

resource 'SIZE' (-1) {
    reserved, ignoreSuspendResumeEvents, reserved, canBackground,
    doesActivateOnFGSwitch, onlyBackground, dontGetFrontClicks,
    ignoreChildDiedEvents, is32BitCompatible, notHighLevelEventAware,
    onlyLocalHLEvents, notStationeryAware, dontUseTextEditServices,
    reserved, reserved, reserved,
    96 * 1024,   /* ~40 KB of code (mostly the C library) + stack + a little heap */
    96 * 1024
};

/* Finder bundle: same icon as TrackNamer, creator 'TrkH'. */
data 'TrkH' (0, "Owner resource") { $"15" "TrackNamer Helper 0.1" };
resource 'FREF' (128) { 'APPL', 0, "" };
resource 'BNDL' (128) {
    'TrkH', 0,
    {
        'ICN#', { 0, 128 };
        'FREF', { 0, 128 };
    }
};
