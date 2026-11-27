/* discid.c -- see discid.h. Pure C; integer arithmetic only (no FPU). */
#include <stdio.h>
#include "discid.h"

int bcd_to_int(uint8_t b)
{
    if ((b >> 4) > 9 || (b & 0x0F) > 9)
        return -1;
    return (b >> 4) * 10 + (b & 0x0F);
}

uint8_t int_to_bcd(int n)
{
    if (n < 0)
        n = 0;
    n %= 100;
    return (uint8_t)(((n / 10) << 4) | (n % 10));
}

uint32_t msf_to_frames(int m, int s, int f)
{
    return ((uint32_t)m * 60 + (uint32_t)s) * 75 + (uint32_t)f;
}

int msf_bcd_to_frames(const uint8_t msf[3], uint32_t *frames)
{
    int m = bcd_to_int(msf[0]), s = bcd_to_int(msf[1]), f = bcd_to_int(msf[2]);
    if (m < 0 || s < 0 || f < 0 || s > 59 || f > 74)
        return -1;
    *frames = msf_to_frames(m, s, f);
    return 0;
}

int toc_track_count(const DiscTOC *toc)
{
    return toc->last - toc->first + 1;
}

int toc_valid(const DiscTOC *toc)
{
    int t;
    if (toc->first < 1 || toc->last > DISC_MAX_TRACKS || toc->first > toc->last)
        return 0;
    for (t = toc->first + 1; t <= toc->last; t++)
        if (toc->start[t] <= toc->start[t - 1])
            return 0;
    return toc->leadout > toc->start[toc->last];
}

static uint32_t digit_sum(uint32_t n)
{
    uint32_t s = 0;
    while (n) {
        s += n % 10;
        n /= 10;
    }
    return s;
}

uint32_t cddb_disc_id(const DiscTOC *toc)
{
    uint32_t n = 0, t;
    int i;
    for (i = toc->first; i <= toc->last; i++)
        n += digit_sum(toc->start[i] / 75);
    t = toc->leadout / 75 - toc->start[toc->first] / 75;
    return ((n % 0xFF) << 24) | (t << 8) | (uint32_t)toc_track_count(toc);
}

uint32_t cddb_disc_seconds(const DiscTOC *toc)
{
    return toc->leadout / 75;
}

int cddb_query_cmd(const DiscTOC *toc, char *buf, int bufSize)
{
    int len, t, n;
    len = snprintf(buf, bufSize, "cddb query %08lx %d", (unsigned long)cddb_disc_id(toc),
                   toc_track_count(toc));
    if (len < 0 || len >= bufSize)
        return -1;
    for (t = toc->first; t <= toc->last; t++) {
        n = snprintf(buf + len, bufSize - len, " %lu", (unsigned long)toc->start[t]);
        if (n < 0 || n >= bufSize - len)
            return -1;
        len += n;
    }
    n = snprintf(buf + len, bufSize - len, " %lu", (unsigned long)cddb_disc_seconds(toc));
    if (n < 0 || n >= bufSize - len)
        return -1;
    return len + n;
}

void apple_disc_length(const DiscTOC *toc, uint8_t out[3])
{
    uint32_t f = toc->leadout;
    out[0] = int_to_bcd((int)(f / 4500));
    out[1] = int_to_bcd((int)(f / 75 % 60));
    out[2] = int_to_bcd((int)(f % 75));
}
