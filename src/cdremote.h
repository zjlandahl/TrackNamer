/*
 * cdremote.h -- byte-level builders/parsers for AppleCD Audio Player's
 * "CD Remote Programs" resources (pure C, no Mac headers).
 *
 * Format confirmed against a real LC 575 file (docs/research.md section 4):
 *   IndX 128: u16 version ($1214), u16 count, then per CD 6 bytes:
 *             u8 tracks, 3 bytes lead-out BCD M:S:F, s16 resource ID
 *   ProG id:  u16 n, then n x (u8 play flag 01/00, u8 track number BCD)
 *   STR# id:  u16 count (= 1 + tracks), Pascal strings: disc, track 1..n
 * The Mac side (cdremote_mac.c) moves these buffers in and out of handles.
 */
#ifndef CDREMOTE_H
#define CDREMOTE_H

#include <stdint.h>
#include "cddb.h"
#include "discid.h"

#define INDX_VERSION 0x1214
#define INDX_ENTRY_SIZE 6
#define CDREMOTE_FILE_TYPE 0x50726F47UL     /* 'ProG' */
#define CDREMOTE_FILE_CREATOR 0x53616D42UL  /* 'SamB' */

/* Max STR# size: count + 100 strings of 1+255 bytes. */
#define STRN_MAX (2 + 100 * 256)

/* Longest title AppleCD Audio Player keeps intact. It holds titles in a
   Str63-sized buffer: a 91-character disc title came back from the player
   with only the first 67 bytes intact (LC 575, 2026-11-27). */
#define STRN_TITLE_MAX 63

/* Shorten a MacRoman title in place to STRN_TITLE_MAX, ending it with an
   ellipsis (0xC9) if anything was cut. Returns the new length. */
int strn_fit_title(uint8_t *s, int n);

typedef struct IndxEntry {
    int ntracks;
    uint8_t length[3];
    int16_t id;
} IndxEntry;

/* An empty IndX (4 bytes). */
long indx_new(uint8_t *out);

/* -1 if the buffer is malformed (too short for its count). */
int indx_count(const uint8_t *indx, long len);
int indx_get(const uint8_t *indx, long len, int i, IndxEntry *e);

/* Index of the CD with this track count and length, or -1. */
int indx_find(const uint8_t *indx, long len, int ntracks, const uint8_t length[3]);

/* Append an entry in place; `cap` is the buffer size. Returns the new length,
   or -1 if it doesn't fit or the buffer is malformed. */
long indx_append(uint8_t *indx, long len, long cap, const IndxEntry *e);

/* Remove entry i in place. Returns the new length or -1. */
long indx_remove(uint8_t *indx, long len, int i);

/* The IndX entry describing this disc (id left for the caller). */
void indx_entry_for_toc(const DiscTOC *toc, IndxEntry *e);

/* Default program: every track, in order, all playing. Returns its length
   (2 + 2n). `out` needs 2 + 2*99 bytes. */
long prog_build_default(const DiscTOC *toc, uint8_t *out);

/* Build a STR# from `count` MacRoman strings (each truncated to 255).
   Returns the length. `out` needs STRN_MAX bytes. */
long strn_build(const uint8_t *const strs[], const int lens[], int count, uint8_t *out);

/* Get string i (0-based) of a STR#. Returns its length, or -1. */
int strn_get(const uint8_t *strn, long len, int i, const uint8_t **str);

/* 1 if this STR# still holds AppleCD Audio Player's defaults for an
   unnamed disc ("Audio CD", "Track  1" ...), i.e. safe to overwrite. */
int strn_is_default(const uint8_t *strn, long len);

/* The player's own default STR# for an n-track disc. */
long strn_build_default(int ntracks, uint8_t *out);

/* STR# for a looked-up disc: disc title in `fmt`, then each track title.
   Converts to MacRoman, truncates to 255 bytes, and uses the player's
   "Track %2d" default for missing track titles. */
long strn_build_from_entry(const CddbEntry *e, TitleFormat fmt, uint8_t *out);

#endif
