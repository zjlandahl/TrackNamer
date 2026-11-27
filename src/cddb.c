/* cddb.c -- see cddb.h. */
#include <stdio.h>
#include <string.h>
#include "cddb.h"

int cddb_code(const char *line)
{
    if (line[0] < '1' || line[0] > '5' || line[1] < '0' || line[1] > '9' ||
        line[2] < '0' || line[2] > '9' || (line[3] != ' ' && line[3] != 0 && line[3] != '-'))
        return -1;
    return (line[0] - '0') * 100 + (line[1] - '0') * 10 + (line[2] - '0');
}

int cddb_code_has_body(int code)
{
    /* 210 list/entry, 211 inexact list, 212/213 lscat/sites style lists */
    return code == 210 || code == 211 || code == 212 || code == 213;
}

static void copy_trunc(char *dst, int dstMax, const char *src, int len)
{
    if (len > dstMax - 1)
        len = dstMax - 1;
    memcpy(dst, src, len);
    dst[len] = 0;
}

int cddb_parse_match(const char *line, CddbMatch *m)
{
    const char *p = line, *q;
    memset(m, 0, sizeof *m);
    if (!strncmp(p, "200 ", 4))
        p += 4;
    q = strchr(p, ' ');
    if (!q || q == p)
        return -1;
    copy_trunc(m->categ, sizeof m->categ, p, (int)(q - p));
    p = q + 1;
    q = strchr(p, ' ');
    if (!q)
        q = p + strlen(p);
    if (q == p)
        return -1;
    copy_trunc(m->discid, sizeof m->discid, p, (int)(q - p));
    if (*q)
        copy_trunc(m->title, sizeof m->title, q + 1, (int)strlen(q + 1));
    return 0;
}

int cddb_read_cmd(const CddbMatch *m, char *buf, int bufSize)
{
    int n = snprintf(buf, bufSize, "cddb read %s %s", m->categ, m->discid);
    return (n < 0 || n >= bufSize) ? -1 : n;
}

void cddb_entry_init(CddbEntry *e, int ntracks)
{
    memset(e, 0, sizeof *e);
    e->ntracks = ntracks;
}

/* Append value to dst (NUL-terminated, capacity CDDB_TITLE_MAX), decoding
   xmcd escapes. Never splits a UTF-8 sequence when truncating. */
static void append_value(char *dst, const char *v)
{
    int len = (int)strlen(dst);
    while (*v) {
        char c = *v++;
        int clen = 1;
        if (c == '\\' && *v) {
            char e = *v++;
            c = (e == 'n' || e == 't') ? ' ' : e;
        } else if ((unsigned char)c >= 0xC0) {
            clen = (unsigned char)c >= 0xF0 ? 4 : (unsigned char)c >= 0xE0 ? 3 : 2;
        }
        if (len + clen > CDDB_TITLE_MAX - 1)
            break;
        dst[len++] = c;
        while (--clen > 0 && *v)
            dst[len++] = *v++;
    }
    dst[len] = 0;
}

int cddb_entry_line(CddbEntry *e, const char *line)
{
    const char *eq;
    if (e->done)
        return 1;
    if (line[0] == '.' && line[1] == 0) {
        e->done = 1;
        return 1;
    }
    if (line[0] == '#')
        return 0;
    eq = strchr(line, '=');
    if (!eq)
        return 0;
    if (eq - line == 6 && !strncmp(line, "DTITLE", 6)) {
        append_value(e->dtitle, eq + 1);
    } else if (eq - line > 6 && !strncmp(line, "TTITLE", 6)) {
        int n = 0;
        const char *p = line + 6;
        for (; p < eq; p++) {
            if (*p < '0' || *p > '9')
                return 0;
            n = n * 10 + (*p - '0');
            if (n >= CDDB_MAX_TRACKS)
                return 0;
        }
        append_value(e->ttitle[n], eq + 1);
    }
    return 0;
}

void cddb_split_dtitle(const char *dtitle, char *artist, int artistMax,
                       char *album, int albumMax)
{
    const char *sep = strstr(dtitle, " / ");
    if (!sep) {
        copy_trunc(artist, artistMax, dtitle, (int)strlen(dtitle));
        copy_trunc(album, albumMax, dtitle, (int)strlen(dtitle));
        return;
    }
    copy_trunc(artist, artistMax, dtitle, (int)(sep - dtitle));
    copy_trunc(album, albumMax, sep + 3, (int)strlen(sep + 3));
}

void cddb_disc_title(const CddbEntry *e, TitleFormat fmt, char *out, int outMax)
{
    char artist[CDDB_TITLE_MAX], album[CDDB_TITLE_MAX];
    cddb_split_dtitle(e->dtitle, artist, sizeof artist, album, sizeof album);
    if (fmt == TITLE_ALBUM_ONLY || !strcmp(artist, album) || !artist[0])
        snprintf(out, outMax, "%s", album);
    else
        snprintf(out, outMax, "%s - %s", artist, album);
}
