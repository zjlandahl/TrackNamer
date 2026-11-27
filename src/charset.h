/*
 * charset.h -- text conversion to MacRoman (pure C, no Mac headers).
 */
#ifndef CHARSET_H
#define CHARSET_H

#include <stdint.h>

/* Map one Unicode code point to a MacRoman byte. Returns '?' when there is
   no equivalent, and 0 for characters that should be dropped silently
   (combining marks, control characters other than tab). */
uint8_t unicode_to_macroman(uint32_t cp);

/* 1 if `in` is well-formed UTF-8 (no overlongs, no surrogates, <= U+10FFFF). */
int utf8_valid(const char *in, int inLen);

/*
 * Convert server text to MacRoman.
 *
 * Normally `in` is UTF-8 (CDDB proto 6). If it is not valid UTF-8 it is
 * treated as Windows-1252/Latin-1 instead, which is what mis-submitted
 * CDDB entries usually are. Tabs become spaces. Output is NOT
 * NUL-terminated; at most outMax bytes are written, always ending on a
 * whole character (each output character is one byte). Returns the number
 * of bytes written.
 */
int text_to_macroman(const char *in, int inLen, uint8_t *out, int outMax);

#endif
