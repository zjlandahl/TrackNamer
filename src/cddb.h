/*
 * cddb.h -- CDDB protocol responses and xmcd entries (pure C, no Mac headers).
 *
 * Strings here are raw server text (UTF-8 with proto 6); conversion to
 * MacRoman happens when titles are built (cdremote.c / charset.c).
 */
#ifndef CDDB_H
#define CDDB_H

#define CDDB_MAX_TRACKS 99
#define CDDB_TITLE_MAX 1024   /* raw bytes kept per title (4x the 255 MacRoman limit) */

/* Response code of a server line ("200 ..." -> 200), or -1. */
int cddb_code(const char *line);

/* 1 for codes followed by a list/entry ending in a "." line. */
int cddb_code_has_body(int code);

typedef struct CddbMatch {
    char categ[32];
    char discid[16];          /* as the server lists it -- use THIS for "cddb read" */
    char title[256];          /* "Artist / Album", raw */
} CddbMatch;

/* Parse "categ discid title" (a 210/211 list line) or, if the line starts
   with "200 ", an exact-match line. Returns 0 on success, -1 if malformed. */
int cddb_parse_match(const char *line, CddbMatch *m);

/* "cddb read <categ> <discid>" for a match. Returns length or -1. */
int cddb_read_cmd(const CddbMatch *m, char *buf, int bufSize);

typedef struct CddbEntry {
    int ntracks;                                    /* expected, from the TOC */
    char dtitle[CDDB_TITLE_MAX];
    char ttitle[CDDB_MAX_TRACKS][CDDB_TITLE_MAX];   /* 0-based like TTITLEn */
    int done;                                       /* "." seen */
} CddbEntry;   /* ~100 KB: allocate on the heap */

void cddb_entry_init(CddbEntry *e, int ntracks);

/* Feed one line of a "cddb read" body (without CR/LF). Comments and unknown
   keys are ignored; repeated keys are concatenated; xmcd escapes (\n \t \\)
   are decoded. Returns 1 once the terminating "." line arrives, else 0. */
int cddb_entry_line(CddbEntry *e, const char *line);

/* Split DTITLE "Artist / Album". Without " / ", both are the whole title
   (the freedb convention). Outputs are NUL-terminated and truncated. */
void cddb_split_dtitle(const char *dtitle, char *artist, int artistMax,
                       char *album, int albumMax);

typedef enum { TITLE_ARTIST_ALBUM = 0, TITLE_ALBUM_ONLY = 1 } TitleFormat;

/* Disc title for AppleCD Audio Player: "Artist - Album" (default, the format
   Burt uses) or just "Album". If artist and album are the same (no " / "
   in DTITLE), the title is used once. */
void cddb_disc_title(const CddbEntry *e, TitleFormat fmt, char *out, int outMax);

#endif
