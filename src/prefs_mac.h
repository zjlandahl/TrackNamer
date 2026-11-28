/* prefs_mac.h -- load/save "TrackNamer Prefs" in the Preferences folder. Mac-only. */
#ifndef PREFS_MAC_H
#define PREFS_MAC_H

#include <MacTypes.h>
#include "prefs.h"

/* Defaults, overlaid with whatever the file holds (missing file = defaults). */
void PrefsLoad(Prefs *p);
OSErr PrefsSave(const Prefs *p);

/* Open AppleCD Audio Player (Apple Menu Items alias first, then the
   Desktop Database). Returns fnfErr if it can't be found. */
OSErr OpenAppleCDPlayer(void);

/* Find an application by creator code in the Desktop Database of any
   mounted volume. Returns fnfErr if there is none. */
OSErr FindAppByCreator(OSType creator, FSSpec *app);

#endif
