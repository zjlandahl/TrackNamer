/* Host tests for cdremote.c, against the real database from Burt's LC 575
   (resources extracted by tools/extract_resources.py into fixtures/cdrp1). */
#include <stdlib.h>
#include "testlib.h"
#include "cdremote.h"
#include "charset.h"

static uint8_t *res(const char *name, long *len)
{
    char path[64];
    snprintf(path, sizeof path, "cdrp1/%s", name);
    return load_file(fixture(path), len);
}

/* Rebuild a STR# from the strings it contains. */
static long rebuild_strn(const uint8_t *strn, long len, uint8_t *out)
{
    const uint8_t *strs[100];
    int lens[100], i, n = strn[0] << 8 | strn[1];
    for (i = 0; i < n; i++)
        lens[i] = strn_get(strn, len, i, &strs[i]);
    return strn_build(strs, lens, n, out);
}

void test_cdremote(void)
{
    long ilen, plen, slen, n;
    uint8_t *indx = res("IndX_128.bin", &ilen), *buf = malloc(STRN_MAX);
    uint8_t built[64];
    DiscTOC aire, xmas, unnamed;
    IndxEntry e[3], x;
    const uint8_t *s;
    int i, t;
    static const int ids[3] = {32027, 20459, 30752};
    char name[32];

    load_toc(fixture("christmas_in_the_aire.toc.txt"), &aire);
    load_toc(fixture("christmas.toc.txt"), &xmas);
    memset(&unnamed, 0, sizeof unnamed);  /* the 14-track disc never named */
    unnamed.first = 1;
    unnamed.last = 14;

    /* IndX: parse */
    CHECK_EQ_INT(indx_count(indx, ilen), 3);
    CHECK_EQ_INT(indx[0] << 8 | indx[1], INDX_VERSION);
    for (i = 0; i < 3; i++) {
        CHECK_EQ_INT(indx_get(indx, ilen, i, &e[i]), 0);
        CHECK_EQ_INT(e[i].id, ids[i]);
    }
    CHECK_EQ_INT(e[0].ntracks, 14);
    CHECK_EQ_INT(indx_count(indx, 10), -1);         /* truncated buffer */
    CHECK_EQ_INT(indx_get(indx, ilen, 3, &x), -1);

    /* IndX: find each disc from its TOC */
    indx_entry_for_toc(&aire, &x);
    CHECK_EQ_INT(indx_find(indx, ilen, x.ntracks, x.length), 1);
    indx_entry_for_toc(&xmas, &x);
    CHECK_EQ_INT(indx_find(indx, ilen, x.ntracks, x.length), 2);
    x.ntracks = 13;                                  /* same length, other count */
    CHECK_EQ_INT(indx_find(indx, ilen, x.ntracks, x.length), -1);

    /* IndX: rebuild byte-for-byte from scratch */
    n = indx_new(built);
    for (i = 0; i < 3; i++)
        n = indx_append(built, n, sizeof built, &e[i]);
    CHECK_EQ_MEM(built, n, indx, ilen);
    CHECK_EQ_INT(indx_append(built, n, n + 5, &e[0]), -1);   /* no room */

    /* IndX: remove the middle entry */
    n = indx_remove(built, n, 1);
    CHECK_EQ_INT(indx_count(built, n), 2);
    CHECK_EQ_INT(indx_get(built, n, 1, &x), 0);
    CHECK_EQ_INT(x.id, 30752);

    /* ProG: default programs equal the player's own */
    {
        const DiscTOC *tocs[3] = {&unnamed, &aire, &xmas};
        for (i = 0; i < 3; i++) {
            uint8_t *prog;
            snprintf(name, sizeof name, "ProG_%d.bin", ids[i]);
            prog = res(name, &plen);
            n = prog_build_default(tocs[i], buf);
            CHECK_EQ_MEM(buf, n, prog, plen);
            free(prog);
        }
    }

    /* STR#: every real one round-trips through strn_get/strn_build */
    for (i = 0; i < 3; i++) {
        uint8_t *strn;
        snprintf(name, sizeof name, "STR#_%d.bin", ids[i]);
        strn = res(name, &slen);
        n = rebuild_strn(strn, slen, buf);
        CHECK_EQ_MEM(buf, n, strn, slen);
        CHECK_EQ_INT(strn[0] << 8 | strn[1], 1 + e[i].ntracks);
        CHECK_EQ_INT(strn_is_default(strn, slen), i == 0);  /* only the unnamed disc */
        if (i == 0) {
            n = strn_build_default(14, buf);                /* the player's defaults */
            CHECK_EQ_MEM(buf, n, strn, slen);
        }
        if (i == 1) {
            CHECK_EQ_INT(strn_get(strn, slen, 0, &s), 44);
            CHECK(!memcmp(s, "Mannheim Steamroller - Christmas in the Aire", 44));
        }
        free(strn);
    }
    CHECK_EQ_INT(strn_get(buf, 2, 0, &s), -1);

    /* STR# from a GnuDB entry, in Burt's "Artist - Album" format */
    {
        CddbEntry *ce = malloc(sizeof *ce);
        static char longt[600];
        cddb_entry_init(ce, 12);
        cddb_entry_line(ce, "DTITLE=Mannheim Steamroller / Christmas In The Aire");
        cddb_entry_line(ce, "TTITLE3=Herbei, Oh Ihr Gl\xC3\xA4ubigen (O Come All Ye Faithful)");
        cddb_entry_line(ce, "TTITLE5=O\xE2\x80\x99 Little Town Of Bethlehem   ");
        memset(longt, 'x', 599);
        memcpy(longt, "TTITLE11=", 9);
        cddb_entry_line(ce, longt);
        n = strn_build_from_entry(ce, TITLE_ARTIST_ALBUM, buf);
        CHECK_EQ_INT(buf[0] << 8 | buf[1], 13);
        CHECK_EQ_INT(strn_get(buf, n, 0, &s), 44);
        CHECK(!memcmp(s, "Mannheim Steamroller - Christmas In The Aire", 44));
        CHECK_EQ_INT(strn_get(buf, n, 4, &s), 49);
        CHECK(!memcmp(s, "Herbei, Oh Ihr Gl\x8A" "ubigen (O Come All Ye Faithful)", 49));
        CHECK_EQ_INT(strn_get(buf, n, 6, &s), 27);              /* trailing spaces trimmed */
        CHECK(!memcmp(s, "O\xD5 Little Town Of Bethlehem", 27));
        CHECK_EQ_INT(strn_get(buf, n, 1, &s), 8);               /* missing -> default */
        CHECK(!memcmp(s, "Track  1", 8));
        CHECK_EQ_INT(strn_get(buf, n, 12, &s), STRN_TITLE_MAX); /* long title fitted */
        CHECK_EQ_INT(s[STRN_TITLE_MAX - 1], 0xC9);
        CHECK(!strn_is_default(buf, n));
        n = strn_build_from_entry(ce, TITLE_ALBUM_ONLY, buf);
        CHECK_EQ_INT(strn_get(buf, n, 0, &s), 21);
        CHECK(!memcmp(s, "Christmas In The Aire", 21));
        free(ce);
    }

    /* titles the player can hold: the real title it damaged on the LC 575 */
    {
        uint8_t m[256];
        const char *cb = "A Charlie Brown Christmas: The Original Sound Track "
                         "Recording of the CBS Television Special";
        int k = (int)strlen(cb);
        CHECK_EQ_INT(k, 91);
        memcpy(m, cb, k);
        k = strn_fit_title(m, k);
        CHECK(k <= STRN_TITLE_MAX);
        CHECK_EQ_INT(k, 62);  /* 61 chars, trailing space dropped, + ellipsis */
        CHECK(!memcmp(m, "A Charlie Brown Christmas: The Original Sound Track Recording\xC9", 62));
        memcpy(m, cb, 63);
        CHECK_EQ_INT(strn_fit_title(m, 63), 63);  /* exactly 63: unchanged */
        CHECK(!memcmp(m, cb, 63));
        CHECK_EQ_INT(strn_fit_title(m, 0), 0);
    }

    (void)t;
    free(indx);
    free(buf);
}
