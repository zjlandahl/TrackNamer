/* Host tests for prefs.c. */
#include "testlib.h"
#include "prefs.h"

void test_prefs(void)
{
    Prefs p, q;
    char buf[512];
    long n;

    prefs_default(&p);
    CHECK_EQ_STR(p.server, "gnudb.gnudb.org");
    CHECK_EQ_INT(p.port, 8880);
    CHECK_EQ_INT(p.titleFormat, TITLE_ARTIST_ALBUM);  /* Burt's choice */
    CHECK_EQ_INT(p.openPlayer, 1);
    CHECK_EQ_INT(p.quitAfter, 1);
    CHECK(prefs_hello_cmd(&p, "0.4", buf, sizeof buf) > 0);
    CHECK_EQ_STR(buf, "cddb hello tracknamer localhost TrackNamer 0.4");  /* GnuDB accepted this */

    /* round trip through the file format (CR line endings) */
    strcpy(p.server, "freedb.example.org");
    p.port = 888;
    strcpy(p.user, "burt");
    p.titleFormat = TITLE_ALBUM_ONLY;
    p.openPlayer = 0;
    p.quitAfter = 0;
    n = prefs_format(&p, buf, sizeof buf);
    CHECK(n > 0 && !strchr(buf, '\n'));
    prefs_default(&q);
    prefs_parse(&q, buf, n);
    CHECK_EQ_STR(q.server, "freedb.example.org");
    CHECK_EQ_INT(q.port, 888);
    CHECK_EQ_STR(q.user, "burt");
    CHECK_EQ_STR(q.host, "localhost");
    CHECK_EQ_INT(q.titleFormat, TITLE_ALBUM_ONLY);
    CHECK_EQ_INT(q.openPlayer, 0);
    CHECK_EQ_INT(q.quitAfter, 0);
    CHECK_EQ_INT(prefs_format(&p, buf, 20), -1);

    /* LF / CRLF files, spaces, comments, unknown keys */
    prefs_default(&q);
    {
        const char *t = "# hi\n server = 10.0.0.143 \r\nport=8000\nfoo=bar\ntitle=album\n";
        prefs_parse(&q, t, (long)strlen(t));
    }
    CHECK_EQ_STR(q.server, "10.0.0.143");
    CHECK_EQ_INT(q.port, 8000);
    CHECK_EQ_INT(q.titleFormat, TITLE_ALBUM_ONLY);

    /* invalid values are ignored, defaults stay */
    prefs_default(&q);
    {
        const char *t = "server=bad host\rport=99999\ruser=has space\rtitle=weird\r"
                        "openplayer=yes\rquitafter=2\rport=0\rserver=..\r";
        prefs_parse(&q, t, (long)strlen(t));
    }
    CHECK_EQ_STR(q.server, "gnudb.gnudb.org");
    CHECK_EQ_INT(q.port, 8880);
    CHECK_EQ_STR(q.user, "tracknamer");
    CHECK_EQ_INT(q.titleFormat, TITLE_ARTIST_ALBUM);
    CHECK_EQ_INT(q.openPlayer, 1);
    CHECK_EQ_INT(q.quitAfter, 1);

    /* garbage / binary never crashes */
    prefs_default(&q);
    prefs_parse(&q, "\0\0=\xff\r==\r=", 9);
    CHECK_EQ_STR(q.server, "gnudb.gnudb.org");

    /* validators */
    CHECK(prefs_valid_server("gnudb.gnudb.org"));
    CHECK(!prefs_valid_server(""));
    CHECK(!prefs_valid_server("a..b"));
    CHECK(!prefs_valid_server("x.y."));
    CHECK(!prefs_valid_server("gn\xFC" "db.org"));
    CHECK_EQ_INT(prefs_parse_port("8880"), 8880);
    CHECK_EQ_INT(prefs_parse_port("65536"), -1);
    CHECK_EQ_INT(prefs_parse_port("88a"), -1);
    CHECK_EQ_INT(prefs_parse_port(""), -1);
    CHECK(prefs_valid_name("tracknamer"));
    CHECK(!prefs_valid_name("two words"));
    CHECK(!prefs_valid_name("0123456789012345678901234567890123"));
}
