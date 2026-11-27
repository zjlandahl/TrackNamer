/* Host tests for cddb.c, driven by a real GnuDB session transcript. */
#include <stdlib.h>
#include "testlib.h"
#include "cddb.h"

static CddbEntry *feed(int ntracks, const char *const lines[])
{
    CddbEntry *e = malloc(sizeof *e);
    int i;
    cddb_entry_init(e, ntracks);
    for (i = 0; lines[i]; i++)
        cddb_entry_line(e, lines[i]);
    return e;
}

void test_cddb(void)
{
    char **lines = load_server_lines(fixture("christmas_in_the_aire.gnudb.txt"));
    CddbMatch m[4];
    CddbEntry *e;
    char buf[2100];
    int i, nm = 0, code, in_list = 0;

    /* response codes */
    CHECK_EQ_INT(cddb_code("200 gnudb.org CDDBP server v2.0.1 ready"), 200);
    CHECK_EQ_INT(cddb_code("202 No match for disc ID d50ad513."), 202);
    CHECK_EQ_INT(cddb_code("data 880a4388 x"), -1);
    CHECK_EQ_INT(cddb_code("2000 x"), -1);
    CHECK(cddb_code_has_body(210) && cddb_code_has_body(211) && !cddb_code_has_body(200));

    /* walk the real transcript: the 210 match list, then the first entry */
    for (i = 0; lines[i] && nm < 4; i++) {
        code = cddb_code(lines[i]);
        if (code == 210 && strstr(lines[i], "exact matches")) {
            in_list = 1;
        } else if (in_list) {
            if (!strcmp(lines[i], "."))
                break;
            CHECK_EQ_INT(cddb_parse_match(lines[i], &m[nm]), 0);
            nm++;
        }
    }
    CHECK_EQ_INT(nm, 2);
    CHECK_EQ_STR(m[0].categ, "data");
    CHECK_EQ_STR(m[0].discid, "880a4388");    /* NOT our computed 880a430c */
    CHECK_EQ_STR(m[0].title, "Mannheim Steamroller / Christmas In The Aire");
    CHECK_EQ_STR(m[1].discid, "880a4494");
    CHECK(cddb_read_cmd(&m[0], buf, sizeof buf) > 0);
    CHECK_EQ_STR(buf, "cddb read data 880a4388");

    e = malloc(sizeof *e);
    cddb_entry_init(e, 12);
    for (; lines[i] && strncmp(lines[i], "210 data 880a4388", 17); i++)
        ;
    CHECK(lines[i] != NULL);
    for (i++; lines[i]; i++)
        if (cddb_entry_line(e, lines[i]))
            break;
    CHECK(e->done);
    CHECK_EQ_STR(e->dtitle, "Mannheim Steamroller / Christmas In The Aire");
    CHECK_EQ_STR(e->ttitle[0], "Joy To The World");
    CHECK_EQ_STR(e->ttitle[3], "Herbei, Oh Ihr Gl\xC3\xA4ubigen (O Come All Ye Faithful)");
    CHECK_EQ_STR(e->ttitle[11], "Jingle Bells");
    cddb_disc_title(e, TITLE_ARTIST_ALBUM, buf, sizeof buf);
    CHECK_EQ_STR(buf, "Mannheim Steamroller - Christmas In The Aire");
    cddb_disc_title(e, TITLE_ALBUM_ONLY, buf, sizeof buf);
    CHECK_EQ_STR(buf, "Christmas In The Aire");
    free(e);

    /* single exact match line */
    CHECK_EQ_INT(cddb_parse_match("200 rock 9e0a5d0c Artist / Album", &m[0]), 0);
    CHECK_EQ_STR(m[0].categ, "rock");
    CHECK_EQ_STR(m[0].discid, "9e0a5d0c");
    CHECK_EQ_INT(cddb_parse_match("garbage", &m[0]), -1);

    /* repeated keys concatenate; comments ignored; escapes; bad keys ignored;
       DTITLE without " / " */
    {
        static const char *const l[] = {
            "# TTITLE0=not me", "DTITLE=Various Hits", "TTITLE0=Part one",
            "TTITLE0= and two", "TTITLE1=Tab\\there\\nnewline \\\\ slash",
            "TTITLE99=out of range", "TTITLEx=bad", "TTITLE=bad", "EXTT0=", "PLAYORDER=",
            ".", "TTITLE2=after the end", NULL};
        e = feed(3, l);
        CHECK(e->done);
        CHECK_EQ_STR(e->ttitle[0], "Part one and two");
        CHECK_EQ_STR(e->ttitle[1], "Tab here newline \\ slash");
        CHECK_EQ_STR(e->ttitle[2], "");
        cddb_disc_title(e, TITLE_ARTIST_ALBUM, buf, sizeof buf);
        CHECK_EQ_STR(buf, "Various Hits");
        free(e);
    }

    /* an overlong value is capped without splitting a UTF-8 character */
    {
        static char longline[2 * CDDB_TITLE_MAX + 16];
        const char *l[2] = {longline, NULL};
        int k, n = sprintf(longline, "TTITLE0=a");
        for (k = 0; k < CDDB_TITLE_MAX; k++, n += 2) {
            longline[n] = (char)0xC3;
            longline[n + 1] = (char)0xA4;
        }
        longline[n] = 0;
        e = feed(1, l);
        n = (int)strlen(e->ttitle[0]);
        CHECK(n <= CDDB_TITLE_MAX - 1);
        CHECK((n - 1) % 2 == 0);  /* "a" + whole 2-byte characters */
        free(e);
    }

    for (i = 0; lines[i]; i++)
        free(lines[i]);
    free(lines);
}
