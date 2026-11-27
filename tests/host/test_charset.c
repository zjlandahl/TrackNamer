/* Host tests for charset.c. */
#include "testlib.h"
#include "charset.h"

static int conv(const char *in, char *out, int outMax)
{
    int n = text_to_macroman(in, (int)strlen(in), (uint8_t *)out, outMax);
    out[n] = 0;
    return n;
}

void test_charset(void)
{
    char out[300], big[1200];
    int i, n;

    conv("Jingle Bells", out, 255);
    CHECK_EQ_STR(out, "Jingle Bells");

    /* real GnuDB titles (UTF-8): a-umlaut, o-umlaut, right single quote, i-acute */
    conv("Herbei, oh ihr Gl\xC3\xA4ubigen", out, 255);
    CHECK_EQ_STR(out, "Herbei, oh ihr Gl\x8A" "ubigen");
    conv("Kling, Gl\xC3\xB6" "ckchen", out, 255);
    CHECK_EQ_STR(out, "Kling, Gl\x9A" "ckchen");
    conv("O\xE2\x80\x99 Little Town", out, 255);
    CHECK_EQ_STR(out, "O\xD5 Little Town");
    conv("Los peces en el r\xC3\xADo", out, 255);
    CHECK_EQ_STR(out, "Los peces en el r\x92o");

    /* euro, en dash, ellipsis, Apple logo */
    conv("\xE2\x82\xAC \xE2\x80\x93 \xE2\x80\xA6 \xEF\xA3\xBF", out, 255);
    CHECK_EQ_STR(out, "\xDB \xD0 \xC9 \xF0");

    /* no MacRoman equivalent -> '?'; combining accent dropped; tab -> space */
    conv("\xE4\xB8\xAD\xE6\x96\x87", out, 255);
    CHECK_EQ_STR(out, "??");
    conv("Cafe\xCC\x81\tX", out, 255);
    CHECK_EQ_STR(out, "Cafe X");

    /* not UTF-8 at all: treated as Windows-1252 / Latin-1 */
    CHECK(!utf8_valid("Gl\xE4ubigen", 9));
    conv("Gl\xE4ubigen \x93hi\x94", out, 255);
    CHECK_EQ_STR(out, "Gl\x8A" "ubigen \xD2hi\xD3");

    /* malformed UTF-8 variants never crash and never pass as UTF-8 */
    CHECK(!utf8_valid("\xC0\x80", 2));          /* overlong */
    CHECK(!utf8_valid("\xED\xA0\x80", 3));      /* surrogate */
    CHECK(!utf8_valid("\xF4\x90\x80\x80", 4));  /* > U+10FFFF */
    CHECK(utf8_valid("\xF0\x9F\x8E\xB5", 4));   /* emoji is valid... */
    conv("a\xF0\x9F\x8E\xB5" "b", out, 255);
    CHECK_EQ_STR(out, "a?b");                   /* ...but has no MacRoman glyph */

    /* a UTF-8 sequence cut off at the end (earlier truncation) is dropped,
       and does not flip the whole string to Latin-1 */
    conv("Gl\xC3\xA4" "ck \xC3", out, 255);
    CHECK_EQ_STR(out, "Gl\x8A" "ck ");

    /* truncation to 255 output bytes on a character boundary */
    for (i = 0; i < 400; i++) {
        big[2 * i] = (char)0xC3;
        big[2 * i + 1] = (char)0xA4;
    }
    big[800] = 0;
    n = conv(big, out, 255);
    CHECK_EQ_INT(n, 255);
    CHECK((uint8_t)out[254] == 0x8A);
}
