/* cdremote.c -- see cdremote.h. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "cdremote.h"
#include "charset.h"

static unsigned get16(const uint8_t *p) { return (unsigned)(p[0] << 8 | p[1]); }
static void put16(uint8_t *p, unsigned v) { p[0] = (uint8_t)(v >> 8); p[1] = (uint8_t)v; }

long indx_new(uint8_t *out)
{
    put16(out, INDX_VERSION);
    put16(out + 2, 0);
    return 4;
}

int indx_count(const uint8_t *indx, long len)
{
    int n;
    if (len < 4)
        return -1;
    n = (int)get16(indx + 2);
    return len >= 4 + (long)n * INDX_ENTRY_SIZE ? n : -1;
}

int indx_get(const uint8_t *indx, long len, int i, IndxEntry *e)
{
    const uint8_t *p;
    int n = indx_count(indx, len);
    if (n < 0 || i < 0 || i >= n)
        return -1;
    p = indx + 4 + i * INDX_ENTRY_SIZE;
    e->ntracks = p[0];
    memcpy(e->length, p + 1, 3);
    e->id = (int16_t)get16(p + 4);
    return 0;
}

int indx_find(const uint8_t *indx, long len, int ntracks, const uint8_t length[3])
{
    int i, n = indx_count(indx, len);
    IndxEntry e;
    for (i = 0; i < n; i++)
        if (indx_get(indx, len, i, &e) == 0 && e.ntracks == ntracks &&
            !memcmp(e.length, length, 3))
            return i;
    return -1;
}

long indx_append(uint8_t *indx, long len, long cap, const IndxEntry *e)
{
    int n = indx_count(indx, len);
    long end;
    uint8_t *p;
    if (n < 0 || n >= 0xFFFF)
        return -1;
    end = 4 + (long)n * INDX_ENTRY_SIZE;  /* ignore any trailing junk */
    if (end + INDX_ENTRY_SIZE > cap)
        return -1;
    p = indx + end;
    p[0] = (uint8_t)e->ntracks;
    memcpy(p + 1, e->length, 3);
    put16(p + 4, (uint16_t)e->id);
    put16(indx + 2, (unsigned)n + 1);
    return end + INDX_ENTRY_SIZE;
}

long indx_remove(uint8_t *indx, long len, int i)
{
    int n = indx_count(indx, len);
    long end;
    if (n < 0 || i < 0 || i >= n)
        return -1;
    end = 4 + (long)n * INDX_ENTRY_SIZE;
    memmove(indx + 4 + i * INDX_ENTRY_SIZE, indx + 4 + (i + 1) * INDX_ENTRY_SIZE,
            end - (4 + (i + 1) * INDX_ENTRY_SIZE));
    put16(indx + 2, (unsigned)n - 1);
    return end - INDX_ENTRY_SIZE;
}

void indx_entry_for_toc(const DiscTOC *toc, IndxEntry *e)
{
    e->ntracks = toc_track_count(toc);
    apple_disc_length(toc, e->length);
    e->id = 0;
}

long prog_build_default(const DiscTOC *toc, uint8_t *out)
{
    int t, i = 0;
    put16(out, (unsigned)toc_track_count(toc));
    for (t = toc->first; t <= toc->last; t++, i++) {
        out[2 + 2 * i] = 1;
        out[3 + 2 * i] = int_to_bcd(t);
    }
    return 2 + 2L * i;
}

long strn_build(const uint8_t *const strs[], const int lens[], int count, uint8_t *out)
{
    long p = 2;
    int i;
    if (count > 100)
        count = 100;
    put16(out, (unsigned)count);
    for (i = 0; i < count; i++) {
        int n = lens[i] > 255 ? 255 : lens[i];
        out[p++] = (uint8_t)n;
        memcpy(out + p, strs[i], n);
        p += n;
    }
    return p;
}

int strn_get(const uint8_t *strn, long len, int i, const uint8_t **str)
{
    long p = 2;
    int k, n;
    if (len < 2 || i < 0 || i >= (int)get16(strn))
        return -1;
    for (k = 0;; k++) {
        if (p >= len)
            return -1;
        n = strn[p];
        if (p + 1 + n > len)
            return -1;
        if (k == i) {
            *str = strn + p + 1;
            return n;
        }
        p += 1 + n;
    }
}

static int default_track_name(int t, char *buf)
{
    return sprintf(buf, "Track %2d", t);  /* the player pads 1..9 with a space */
}

long strn_build_default(int ntracks, uint8_t *out)
{
    static const char disc[] = "Audio CD";
    char names[CDDB_MAX_TRACKS][12];
    const uint8_t *strs[CDDB_MAX_TRACKS + 1];
    int lens[CDDB_MAX_TRACKS + 1];
    int t;
    if (ntracks > CDDB_MAX_TRACKS)
        ntracks = CDDB_MAX_TRACKS;
    strs[0] = (const uint8_t *)disc;
    lens[0] = (int)strlen(disc);
    for (t = 1; t <= ntracks; t++) {
        lens[t] = default_track_name(t, names[t - 1]);
        strs[t] = (const uint8_t *)names[t - 1];
    }
    return strn_build(strs, lens, ntracks + 1, out);
}

int strn_is_default(const uint8_t *strn, long len)
{
    const uint8_t *s;
    char want[12];
    int i, n, count;
    if (len < 2)
        return 0;
    count = (int)get16(strn);
    if (count < 1)
        return 0;
    n = strn_get(strn, len, 0, &s);
    if (n != 8 || memcmp(s, "Audio CD", 8))
        return 0;
    for (i = 1; i < count; i++) {
        int w = default_track_name(i, want);
        n = strn_get(strn, len, i, &s);
        if (n != w || memcmp(s, want, w))
            return 0;
    }
    return 1;
}

int strn_fit_title(uint8_t *s, int n)
{
    if (n <= STRN_TITLE_MAX)
        return n;
    n = STRN_TITLE_MAX - 1;
    while (n > 0 && (s[n - 1] == ' ' || s[n - 1] == ',' || s[n - 1] == ':' ||
                     s[n - 1] == ';' || s[n - 1] == '-'))
        n--;
    s[n++] = 0xC9;  /* MacRoman ellipsis */
    return n;
}

long strn_build_from_entry(const CddbEntry *e, TitleFormat fmt, uint8_t *out)
{
    /* heap, not stack: ~26 KB of conversion buffers is a lot for a 68k stack */
    uint8_t (*mac)[255] = malloc((size_t)(CDDB_MAX_TRACKS + 1) * 255);
    char *title = malloc(2 * CDDB_TITLE_MAX + 4);
    const uint8_t *strs[CDDB_MAX_TRACKS + 1];
    int lens[CDDB_MAX_TRACKS + 1];
    int t, n = e->ntracks > CDDB_MAX_TRACKS ? CDDB_MAX_TRACKS : e->ntracks;
    long len = -1;

    if (mac && title) {
        cddb_disc_title(e, fmt, title, 2 * CDDB_TITLE_MAX + 4);
        lens[0] = text_to_macroman(title, (int)strlen(title), mac[0], 255);
        if (lens[0] == 0)
            lens[0] = sprintf((char *)mac[0], "Audio CD");
        lens[0] = strn_fit_title(mac[0], lens[0]);
        strs[0] = mac[0];
        for (t = 1; t <= n; t++) {
            const char *raw = e->ttitle[t - 1];
            lens[t] = text_to_macroman(raw, (int)strlen(raw), mac[t], 255);
            while (lens[t] > 0 && mac[t][lens[t] - 1] == ' ')
                lens[t]--;
            if (lens[t] == 0)
                lens[t] = default_track_name(t, (char *)mac[t]);
            lens[t] = strn_fit_title(mac[t], lens[t]);
            strs[t] = mac[t];
        }
        len = strn_build(strs, lens, n + 1, out);
    }
    free(mac);
    free(title);
    return len;
}
