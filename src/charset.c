/* charset.c -- see charset.h. Table generated from Python's mac_roman codec. */
#include "charset.h"

/* Unicode code point for MacRoman bytes 0x80..0xFF. */
static const uint16_t kMacRoman[128] = {
    0x00C4, 0x00C5, 0x00C7, 0x00C9, 0x00D1, 0x00D6, 0x00DC, 0x00E1,
    0x00E0, 0x00E2, 0x00E4, 0x00E3, 0x00E5, 0x00E7, 0x00E9, 0x00E8,
    0x00EA, 0x00EB, 0x00ED, 0x00EC, 0x00EE, 0x00EF, 0x00F1, 0x00F3,
    0x00F2, 0x00F4, 0x00F6, 0x00F5, 0x00FA, 0x00F9, 0x00FB, 0x00FC,
    0x2020, 0x00B0, 0x00A2, 0x00A3, 0x00A7, 0x2022, 0x00B6, 0x00DF,
    0x00AE, 0x00A9, 0x2122, 0x00B4, 0x00A8, 0x2260, 0x00C6, 0x00D8,
    0x221E, 0x00B1, 0x2264, 0x2265, 0x00A5, 0x00B5, 0x2202, 0x2211,
    0x220F, 0x03C0, 0x222B, 0x00AA, 0x00BA, 0x03A9, 0x00E6, 0x00F8,
    0x00BF, 0x00A1, 0x00AC, 0x221A, 0x0192, 0x2248, 0x2206, 0x00AB,
    0x00BB, 0x2026, 0x00A0, 0x00C0, 0x00C3, 0x00D5, 0x0152, 0x0153,
    0x2013, 0x2014, 0x201C, 0x201D, 0x2018, 0x2019, 0x00F7, 0x25CA,
    0x00FF, 0x0178, 0x2044, 0x20AC, 0x2039, 0x203A, 0xFB01, 0xFB02,
    0x2021, 0x00B7, 0x201A, 0x201E, 0x2030, 0x00C2, 0x00CA, 0x00C1,
    0x00CB, 0x00C8, 0x00CD, 0x00CE, 0x00CF, 0x00CC, 0x00D3, 0x00D4,
    0xF8FF, 0x00D2, 0x00DA, 0x00DB, 0x00D9, 0x0131, 0x02C6, 0x02DC,
    0x00AF, 0x02D8, 0x02D9, 0x02DA, 0x00B8, 0x02DD, 0x02DB, 0x02C7
};

/* Windows-1252 bytes 0x80..0x9F (0xFFFD = undefined). */
static const uint16_t kCP1252[32] = {
    0x20AC, 0xFFFD, 0x201A, 0x0192, 0x201E, 0x2026, 0x2020, 0x2021,
    0x02C6, 0x2030, 0x0160, 0x2039, 0x0152, 0xFFFD, 0x017D, 0xFFFD,
    0xFFFD, 0x2018, 0x2019, 0x201C, 0x201D, 0x2022, 0x2013, 0x2014,
    0x02DC, 0x2122, 0x0161, 0x203A, 0x0153, 0xFFFD, 0x017E, 0x0178
};

/* Characters with no MacRoman glyph but an obvious stand-in. */
static const struct { uint16_t cp; uint8_t mac; } kFallback[] = {
    {0x00A4, 0xDB},  /* currency sign: slot 0xDB before Mac OS 8.5 */
    {0x2010, '-'}, {0x2011, '-'}, {0x2012, '-'}, {0x2015, 0xD1},
    {0x2032, '\''}, {0x2033, '"'}, {0x2212, '-'}, {0x00D7, 'x'},
    {0x2000, ' '}, {0x2001, ' '}, {0x2002, ' '}, {0x2003, ' '}, {0x2009, ' '},
    {0x200A, ' '}, {0x202F, ' '}, {0x3000, ' '},
    {0x0160, 'S'}, {0x0161, 's'}, {0x017D, 'Z'}, {0x017E, 'z'},
};

uint8_t unicode_to_macroman(uint32_t cp)
{
    unsigned i;
    if (cp == '\t')
        return ' ';
    if (cp < 0x20 || cp == 0x7F)
        return 0;
    if (cp < 0x80)
        return (uint8_t)cp;
    if ((cp >= 0x0300 && cp <= 0x036F) || cp == 0x200B || cp == 0x200C ||
        cp == 0x200D || cp == 0xFEFF || (cp >= 0x80 && cp < 0xA0))
        return 0;  /* combining marks, zero-width chars, BOM, C1 controls */
    for (i = 0; i < 128; i++)
        if (kMacRoman[i] == cp)
            return (uint8_t)(0x80 + i);
    for (i = 0; i < sizeof kFallback / sizeof kFallback[0]; i++)
        if (kFallback[i].cp == cp)
            return kFallback[i].mac;
    return '?';
}

/* Decode one UTF-8 sequence. Returns its length, or 0 if malformed. */
static int utf8_decode(const uint8_t *s, int n, uint32_t *cp)
{
    int len, i;
    uint32_t c;
    if (s[0] < 0x80) {
        *cp = s[0];
        return 1;
    } else if (s[0] >= 0xC2 && s[0] <= 0xDF) {
        len = 2;
        c = s[0] & 0x1F;
    } else if (s[0] >= 0xE0 && s[0] <= 0xEF) {
        len = 3;
        c = s[0] & 0x0F;
    } else if (s[0] >= 0xF0 && s[0] <= 0xF4) {
        len = 4;
        c = s[0] & 0x07;
    } else {
        return 0;
    }
    if (n < len)
        return 0;
    for (i = 1; i < len; i++) {
        if ((s[i] & 0xC0) != 0x80)
            return 0;
        c = (c << 6) | (s[i] & 0x3F);
    }
    if ((len == 3 && c < 0x800) || (len == 4 && (c < 0x10000 || c > 0x10FFFF)) ||
        (c >= 0xD800 && c <= 0xDFFF))
        return 0;
    *cp = c;
    return len;
}

int utf8_valid(const char *in, int inLen)
{
    const uint8_t *s = (const uint8_t *)in;
    int i = 0, n;
    uint32_t cp;
    while (i < inLen) {
        if ((n = utf8_decode(s + i, inLen - i, &cp)) == 0)
            return 0;
        i += n;
    }
    return 1;
}

/* Length of `in` without a UTF-8 sequence cut off at the very end (from an
   earlier truncation), so that such a tail doesn't make the whole string
   look like Latin-1. */
static int utf8_trim_tail(const uint8_t *s, int n)
{
    int i = n, back = 0;
    while (i > 0 && back < 3 && (s[i - 1] & 0xC0) == 0x80) {
        i--;
        back++;
    }
    if (i > 0 && s[i - 1] >= 0xC0) {
        int need = s[i - 1] >= 0xF0 ? 4 : s[i - 1] >= 0xE0 ? 3 : 2;
        if (back + 1 < need)
            return i - 1;
    }
    return n;
}

int text_to_macroman(const char *in, int inLen, uint8_t *out, int outMax)
{
    const uint8_t *s = (const uint8_t *)in;
    int trimmed = utf8_trim_tail(s, inLen);
    int utf8 = utf8_valid(in, trimmed);
    if (utf8)
        inLen = trimmed;
    int i = 0, o = 0, n;
    uint32_t cp;
    uint8_t m;

    while (i < inLen && o < outMax) {
        if (utf8) {
            n = utf8_decode(s + i, inLen - i, &cp);
        } else {
            n = 1;
            cp = (s[i] >= 0x80 && s[i] < 0xA0) ? kCP1252[s[i] - 0x80] : s[i];
        }
        i += n;
        if ((m = unicode_to_macroman(cp)) != 0)
            out[o++] = m;
    }
    return o;
}
