/* prefs.c -- see prefs.h. */
#include <stdio.h>
#include <string.h>
#include "prefs.h"

void prefs_default(Prefs *p)
{
    memset(p, 0, sizeof *p);
    strcpy(p->server, "gnudb.gnudb.org");
    p->port = 8880;
    strcpy(p->user, "tracknamer");
    strcpy(p->host, "localhost");
    p->titleFormat = TITLE_ARTIST_ALBUM;
    p->openPlayer = 1;
    p->quitAfter = 1;
}

int prefs_valid_server(const char *s)
{
    size_t n = strlen(s), i;
    if (n == 0 || n >= PREFS_SERVER_MAX || s[0] == '.' || s[0] == '-' || s[n - 1] == '.')
        return 0;
    for (i = 0; i < n; i++) {
        char c = s[i];
        if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ||
              c == '.' || c == '-'))
            return 0;
        if (c == '.' && s[i + 1] == '.')
            return 0;
    }
    return 1;
}

int prefs_valid_name(const char *s)
{
    size_t n = strlen(s), i;
    if (n == 0 || n >= PREFS_NAME_MAX)
        return 0;
    for (i = 0; i < n; i++)
        if ((unsigned char)s[i] <= ' ' || (unsigned char)s[i] >= 0x7F)
            return 0;
    return 1;
}

int prefs_parse_port(const char *s)
{
    long v = 0;
    if (!*s)
        return -1;
    for (; *s; s++) {
        if (*s < '0' || *s > '9')
            return -1;
        v = v * 10 + (*s - '0');
        if (v > 65535)
            return -1;
    }
    return v >= 1 ? (int)v : -1;
}

/* Trim spaces/tabs at both ends, in place. */
static char *trim(char *s)
{
    char *e;
    while (*s == ' ' || *s == '\t')
        s++;
    e = s + strlen(s);
    while (e > s && (e[-1] == ' ' || e[-1] == '\t'))
        *--e = 0;
    return s;
}

static void apply(Prefs *p, char *key, char *val)
{
    key = trim(key);
    val = trim(val);
    if (!strcmp(key, "server")) {
        if (prefs_valid_server(val))
            strcpy(p->server, val);
    } else if (!strcmp(key, "port")) {
        int port = prefs_parse_port(val);
        if (port > 0)
            p->port = (unsigned short)port;
    } else if (!strcmp(key, "user")) {
        if (prefs_valid_name(val))
            strcpy(p->user, val);
    } else if (!strcmp(key, "host")) {
        if (prefs_valid_name(val) && strlen(val) < PREFS_SERVER_MAX)
            strcpy(p->host, val);
    } else if (!strcmp(key, "title")) {
        if (!strcmp(val, "artist-album"))
            p->titleFormat = TITLE_ARTIST_ALBUM;
        else if (!strcmp(val, "album"))
            p->titleFormat = TITLE_ALBUM_ONLY;
    } else if (!strcmp(key, "openplayer")) {
        if (!strcmp(val, "0") || !strcmp(val, "1"))
            p->openPlayer = val[0] == '1';
    } else if (!strcmp(key, "quitafter")) {
        if (!strcmp(val, "0") || !strcmp(val, "1"))
            p->quitAfter = val[0] == '1';
    }
}

void prefs_parse(Prefs *p, const char *text, long len)
{
    char line[256];
    long i = 0;
    while (i < len) {
        int n = 0;
        char *eq;
        while (i < len && text[i] != '\r' && text[i] != '\n') {
            if (n < (int)sizeof line - 1)
                line[n++] = text[i];
            i++;
        }
        while (i < len && (text[i] == '\r' || text[i] == '\n'))
            i++;
        line[n] = 0;
        if (line[0] == '#' || !(eq = strchr(line, '=')))
            continue;
        *eq = 0;
        apply(p, line, eq + 1);
    }
}

long prefs_format(const Prefs *p, char *out, long max)
{
    int n = snprintf(out, (size_t)max,
                     "# TrackNamer settings\r"
                     "server=%s\rport=%u\ruser=%s\rhost=%s\rtitle=%s\ropenplayer=%d\r"
                     "quitafter=%d\r",
                     p->server, (unsigned)p->port, p->user, p->host,
                     p->titleFormat == TITLE_ALBUM_ONLY ? "album" : "artist-album",
                     p->openPlayer ? 1 : 0, p->quitAfter ? 1 : 0);
    return (n < 0 || n >= max) ? -1 : n;
}

int prefs_hello_cmd(const Prefs *p, const char *version, char *buf, int bufSize)
{
    int n = snprintf(buf, (size_t)bufSize, "cddb hello %s %s TrackNamer %s",
                     p->user, p->host, version);
    return (n < 0 || n >= bufSize) ? -1 : n;
}
