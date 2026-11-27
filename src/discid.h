/*
 * discid.h -- disc identity from a CD table of contents (pure C, no Mac headers).
 *
 * All addresses are absolute frames (1/75 s) exactly as the .AppleCD driver
 * reports them, i.e. including the 150-frame (2 s) lead-in. Track 1 normally
 * starts at frame 150.
 */
#ifndef DISCID_H
#define DISCID_H

#include <stdint.h>

#define DISC_MAX_TRACKS 99

typedef struct DiscTOC {
    int first, last;                      /* track numbers, 1..99 */
    uint32_t start[DISC_MAX_TRACKS + 1];  /* start[t] for t = first..last */
    uint32_t leadout;
    uint8_t ctrl[DISC_MAX_TRACKS + 1];    /* control byte; bit 2 ($04) = data */
} DiscTOC;

int bcd_to_int(uint8_t b);                /* returns -1 if not valid BCD */
uint8_t int_to_bcd(int n);                /* 0..99 */
uint32_t msf_to_frames(int m, int s, int f);

/* Fill a track/lead-out address from the driver's BCD M,S,F bytes.
   Returns 0 on success, -1 on invalid BCD. */
int msf_bcd_to_frames(const uint8_t msf[3], uint32_t *frames);

int toc_track_count(const DiscTOC *toc);

/* Basic sanity: 1 <= first <= last <= 99, starts increasing, lead-out last. */
int toc_valid(const DiscTOC *toc);

/* Standard CDDB/freedb disc ID. */
uint32_t cddb_disc_id(const DiscTOC *toc);

/* Total playing time in whole seconds as CDDB uses it (lead-out / 75). */
uint32_t cddb_disc_seconds(const DiscTOC *toc);

/* "cddb query <id> <n> <off1> ... <offN> <secs>" (no CR/LF).
   Returns the length, or -1 if it does not fit in bufSize. */
int cddb_query_cmd(const DiscTOC *toc, char *buf, int bufSize);

/* The 3-byte disc length AppleCD Audio Player stores in IndX: the lead-out
   address as BCD minutes, seconds, frames (docs/research.md section 4). */
void apple_disc_length(const DiscTOC *toc, uint8_t out[3]);

#endif
