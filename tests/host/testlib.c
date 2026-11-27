/* testlib.c -- see testlib.h. */
#include <stdlib.h>
#include "testlib.h"

#ifndef FIXTURES
#define FIXTURES "tests/fixtures"
#endif

int g_failures, g_checks;

const char *fixture(const char *name)
{
    static char buf[512];
    snprintf(buf, sizeof buf, "%s/%s", FIXTURES, name);
    return buf;
}

uint8_t *load_file(const char *path, long *len)
{
    FILE *f = fopen(path, "rb");
    uint8_t *buf;
    if (!f) {
        printf("FATAL: cannot open fixture %s\n", path);
        exit(2);
    }
    fseek(f, 0, SEEK_END);
    *len = ftell(f);
    fseek(f, 0, SEEK_SET);
    buf = malloc(*len + 1);
    if (fread(buf, 1, *len, f) != (size_t)*len) {
        printf("FATAL: short read %s\n", path);
        exit(2);
    }
    buf[*len] = 0;
    fclose(f);
    return buf;
}

static uint32_t parse_msf(const char *s)
{
    int m, sec, f;
    if (sscanf(s, "%d:%d:%d", &m, &sec, &f) != 3)
        return 0;
    return msf_to_frames(m, sec, f);
}

void load_toc(const char *path, DiscTOC *toc)
{
    long len;
    char *text = (char *)load_file(path, &len), *line, *next;
    memset(toc, 0, sizeof *toc);
    for (line = text; line && *line; line = next) {
        char word[16], arg[32];
        int t;
        next = line + strcspn(line, "\r\n");
        if (*next) {
            *next++ = 0;
            next += strspn(next, "\r\n");
        }
        if (!line[0])
            continue;
        if (line[0] == '#')
            continue;
        if (sscanf(line, "first %d", &toc->first) == 1 || sscanf(line, "last %d", &toc->last) == 1)
            continue;
        if (sscanf(line, "leadout %31s", arg) == 1)
            toc->leadout = parse_msf(arg);
        else if (sscanf(line, "track %d %31s %15s", &t, arg, word) >= 2 && t >= 1 && t <= 99) {
            toc->start[t] = parse_msf(arg);
            toc->ctrl[t] = strcmp(word, "data") ? 0 : 4;
        }
    }
    free(text);
}

char **load_server_lines(const char *path)
{
    long len, i;
    int n = 0;
    char *text = (char *)load_file(path, &len), *p = text;
    char **out = malloc(sizeof(char *) * (len / 2 + 2));
    while (p < text + len) {
        char *eol = strchr(p, '\n');
        if (!eol)
            eol = text + len;
        *eol = 0;
        if (eol > p && eol[-1] == '\r')
            eol[-1] = 0;
        if (p[0] == '<' && p[1] == ' ') {
            out[n] = malloc(strlen(p + 2) + 1);
            strcpy(out[n++], p + 2);
        }
        p = eol + 1;
    }
    out[n] = NULL;
    (void)i;
    free(text);
    return out;
}
