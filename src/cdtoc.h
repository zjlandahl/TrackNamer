/*
 * cdtoc.h -- read the inserted CD's table of contents from the .AppleCD driver.
 * Mac-only. Layouts confirmed on the LC 575 (docs/research.md section 3).
 */
#ifndef CDTOC_H
#define CDTOC_H

#include <MacTypes.h>
#include "discid.h"

enum {
    cdErrNoDriver = 1,   /* .AppleCD not installed (positive: not an OS error) */
    cdErrNoDisc,         /* no disc, or not readable */
    cdErrBadTOC,         /* driver returned nonsense */
    cdErrNoAudio         /* only data tracks */
};

/* Fills `toc`. Returns noErr, one of the cdErr codes above, or the OS error
   from the driver in *osErr (may be NULL). */
int CDReadTOC(DiscTOC *toc, OSErr *osErr);

/* Number of audio tracks (control bit 2 clear). */
int CDAudioTrackCount(const DiscTOC *toc);

#endif
