/*
 * cdremote_mac.h -- save a disc into System Folder:Preferences:CD Remote Programs.
 * Mac-only; the byte layouts come from cdremote.c (pure, host-tested).
 */
#ifndef CDREMOTE_MAC_H
#define CDREMOTE_MAC_H

#include <MacTypes.h>
#include "discid.h"

typedef enum {
    SAVE_ADDED,      /* disc was not in the database */
    SAVE_FILLED,     /* disc was there with the player's default names */
    SAVE_REPLACED,   /* disc had names; the user chose to replace them */
    SAVE_SKIPPED     /* disc had names; the user chose to keep them */
} SaveResult;

/* Asked when the disc already has names. `oldTitle` is a Pascal string
   (MacRoman). Return nonzero to replace. */
typedef int (*AskReplaceProc)(ConstStringPtr oldTitle);

/* Nonzero if AppleCD Audio Player is running (it keeps the file open and
   would overwrite our changes when it quits). */
int CDRemotePlayerRunning(void);

/*
 * Save `strn` (a complete STR#: disc title + track titles) for this disc,
 * plus a default play program, and register it in IndX.
 *
 * Safety: refuses if the player is running (returns fBsyErr); first copies
 * the database to "CD Remote Programs.bak" (one copy kept); refuses to touch
 * a database whose IndX is damaged; checks ResError after every call; on any
 * failure after the backup, restores the backup. *step names the stage that
 * failed, for the error message.
 */
OSErr CDRemoteSave(const DiscTOC *toc, const unsigned char *strn, long strnLen,
                   AskReplaceProc ask, SaveResult *result, const char **step);

#endif
