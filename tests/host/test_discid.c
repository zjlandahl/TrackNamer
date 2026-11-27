/* Host tests for discid.c, against TOCs read on the real LC 575. */
#include "testlib.h"

void test_discid(void)
{
    DiscTOC toc;
    char q[1024];
    uint8_t len[3];
    uint32_t fr;
    static const uint8_t lo_aire[3] = {0x43, 0x49, 0x08};
    static const uint8_t lo_xmas[3] = {0x34, 0x04, 0x59};
    static const uint8_t bad[3] = {0x4A, 0x00, 0x00};
    static const uint32_t offs19[] = {150, 4087, 15325, 24312, 30905, 33395, 46027, 61637,
                                      75657, 85125, 92720, 103587, 113487, 123352, 139150,
                                      150700, 157435, 167735, 177262};
    int t;

    /* BCD helpers */
    CHECK_EQ_INT(bcd_to_int(0x59), 59);
    CHECK_EQ_INT(bcd_to_int(0x5A), -1);
    CHECK_EQ_INT(int_to_bcd(12), 0x12);
    CHECK_EQ_INT(msf_bcd_to_frames(lo_aire, &fr), 0);
    CHECK_EQ_INT(fr, msf_to_frames(43, 49, 8));
    CHECK_EQ_INT(msf_bcd_to_frames(bad, &fr), -1);

    /* Christmas in the Aire: ID and query string exactly as GnuDB accepted them */
    load_toc(fixture("christmas_in_the_aire.toc.txt"), &toc);
    CHECK(toc_valid(&toc));
    CHECK_EQ_INT(toc_track_count(&toc), 12);
    CHECK_EQ_INT(cddb_disc_id(&toc), 0x880a430c);
    CHECK(cddb_query_cmd(&toc, q, sizeof q) > 0);
    CHECK_EQ_STR(q, "cddb query 880a430c 12 150 16632 30955 45620 61705 83458 101255 "
                    "119028 132678 150111 168732 176906 2629");
    apple_disc_length(&toc, len);
    CHECK_EQ_MEM(len, 3, lo_aire, 3);            /* = IndX bytes in Burt's file */
    CHECK_EQ_INT(cddb_query_cmd(&toc, q, 20), -1); /* too small */

    /* Mannheim Steamroller Christmas (ID from the Python tool, which matches GnuDB) */
    load_toc(fixture("christmas.toc.txt"), &toc);
    CHECK_EQ_INT(cddb_disc_id(&toc), 0x8c07fa0b);
    apple_disc_length(&toc, len);
    CHECK_EQ_MEM(len, 3, lo_xmas, 3);

    /* 19-track disc whose ID GnuDB itself reported (fixtures/gnudb_session_nomatch.txt) */
    memset(&toc, 0, sizeof toc);
    toc.first = 1;
    toc.last = 19;
    for (t = 1; t <= 19; t++)
        toc.start[t] = offs19[t - 1];
    toc.leadout = 2775 * 75;
    CHECK_EQ_INT(cddb_disc_id(&toc), 0xd50ad513);

    /* validation */
    toc.start[5] = toc.start[4];
    CHECK(!toc_valid(&toc));
    toc.start[5] = offs19[4];
    toc.leadout = toc.start[19];
    CHECK(!toc_valid(&toc));
    toc.first = 0;
    CHECK(!toc_valid(&toc));
}
