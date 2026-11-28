/*
 * prefs.h -- TrackNamer settings (pure C, no Mac headers).
 *
 * Stored as a small text file, one "key=value" per line, so it can also be
 * read or fixed in SimpleText:
 *     server=gnudb.gnudb.org
 *     port=8880
 *     user=tracknamer
 *     host=localhost
 *     title=artist-album        (or: album)
 *     openplayer=1
 *     quitafter=1
 */
#ifndef PREFS_H
#define PREFS_H

#include "cddb.h"

#define PREFS_SERVER_MAX 64
#define PREFS_NAME_MAX 32

typedef struct Prefs {
    char server[PREFS_SERVER_MAX];
    unsigned short port;
    char user[PREFS_NAME_MAX];      /* CDDB hello user name */
    char host[PREFS_SERVER_MAX];    /* CDDB hello host name */
    TitleFormat titleFormat;
    int openPlayer;                 /* open AppleCD Audio Player after saving */
    int quitAfter;                  /* quit TrackNamer after a successful save */
} Prefs;

void prefs_default(Prefs *p);

/* Apply "key=value" lines (CR, LF or CRLF) on top of *p. Unknown keys,
   comments (#) and invalid values are ignored, so a damaged file can never
   produce unusable settings. */
void prefs_parse(Prefs *p, const char *text, long len);

/* Write *p as text with CR line endings (Mac). Returns the length, or -1
   if it doesn't fit. */
long prefs_format(const Prefs *p, char *out, long max);

/* Validation used by both the parser and the Preferences dialog. */
int prefs_valid_server(const char *s);   /* host name or dotted quad */
int prefs_valid_name(const char *s);     /* hello user/host: no spaces */
int prefs_parse_port(const char *s);     /* 1..65535, else -1 */

/* "cddb hello <user> <host> TrackNamer <version>". Returns length or -1. */
int prefs_hello_cmd(const Prefs *p, const char *version, char *buf, int bufSize);

#endif
