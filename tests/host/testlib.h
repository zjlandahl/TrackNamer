/* testlib.h -- minimal host test helpers for TrackNamer's pure-C modules. */
#ifndef TESTLIB_H
#define TESTLIB_H

#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "discid.h"

extern int g_failures, g_checks;

#define CHECK(cond) do { g_checks++; if (!(cond)) { g_failures++; \
    printf("  FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); } } while (0)

#define CHECK_EQ_INT(a, b) do { long _a = (long)(a), _b = (long)(b); g_checks++; \
    if (_a != _b) { g_failures++; \
    printf("  FAIL %s:%d: %s == %ld, expected %ld\n", __FILE__, __LINE__, #a, _a, _b); } } while (0)

#define CHECK_EQ_STR(a, b) do { const char *_a = (a), *_b = (b); g_checks++; \
    if (strcmp(_a, _b)) { g_failures++; \
    printf("  FAIL %s:%d: %s\n    got      \"%s\"\n    expected \"%s\"\n", \
           __FILE__, __LINE__, #a, _a, _b); } } while (0)

#define CHECK_EQ_MEM(a, alen, b, blen) do { g_checks++; \
    if ((long)(alen) != (long)(blen) || memcmp((a), (b), (size_t)(alen))) { g_failures++; \
    printf("  FAIL %s:%d: %s (%ld bytes) != %s (%ld bytes)\n", __FILE__, __LINE__, \
           #a, (long)(alen), #b, (long)(blen)); } } while (0)

/* Path of a file in tests/fixtures (static buffer). */
const char *fixture(const char *name);

/* Whole file into a malloc'd buffer; aborts the run if missing. */
uint8_t *load_file(const char *path, long *len);

/* Parse a tocdump *.toc.txt file. */
void load_toc(const char *path, DiscTOC *toc);

/* Lines of a saved CDDBP session (tools/gnudb_lookup.py --save) that the
   server sent ("< " prefix stripped). Returns a malloc'd array of malloc'd
   strings, NULL-terminated. */
char **load_server_lines(const char *path);

#endif
