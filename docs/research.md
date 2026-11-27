# TrackNamer — Research notes (Phase 0)

Confirmed facts only, each with the fixture or source that proves it.
Open items are marked **OPEN**.

## 1. CDDB disc ID algorithm — CONFIRMED
PLAN §4.2 is correct as written (offsets include the 150-frame lead-in;
`t = leadout_secs − first_track_secs`; `n % 0xFF`).

Proof: GnuDB recomputes the ID from the offsets in `cddb query` and reports it.
For the offsets in `tests/fixtures/gnudb_session_nomatch.txt` it reported
`d50ad513`; our implementation (`tools/gnudb_lookup.py: disc_id`) gives the
same value. Locked in by `test_disc_id_matches_gnudb`.

Side effect worth knowing: the server trusts the offsets, not the ID we send.

## 2. GnuDB CDDBP session — CONFIRMED (partially)
- Server `gnudb.gnudb.org:8880` banner: `200 gnudb.org CDDBP server v2.0.1 ready …`
- `cddb hello tracknamer localhost TrackNamer 0.1` → `200 Hello and welcome …`.
  **An anonymous user/host is accepted; no email address needed.** Keep it a pref anyway.
- `proto 6` → `201 OK, CDDB protocol level now: 6`.
- No-match reply: `202 No match for disc ID <id>.`
- `quit` → `230 … Goodbye.`
- HTTP mode (`http://gnudb.gnudb.org/~cddb/cddb.cgi?cmd=…`) answers 200 on port 80.
- Real lookup, 2026-11-27 (`tests/fixtures/christmas_in_the_aire.gnudb.txt`,
  TOC from the LC 575): `210 Found exact matches` with **two** entries.
  - **The match list's IDs differ from the computed ID** (we computed `880a430c`;
    listed `880a4388` and `880a4494`). `cddb read` must use the category and
    ID from the match line, never our own ID.
  - Categories are not limited to the 11 classic freedb ones (here: `data`).
  - Entries can disagree on titles; Phase 3 needs the pick-one dialog.
  - `proto 6` returns real UTF-8 (`C3 A4` = ä, `E2 80 99` = ’). Both exist in
    MacRoman, so they make good `charset.c` tests.
  - Repeated `EXTTn=`/`PLAYORDER=` keys with empty values appear; ignore them.

## 3. `.AppleCD` ReadTOC (csCode 100) layout
Sources: Apple sample code CDTool `cd.h` (`ReadTOCRec`) / `cd.c` (`TrackInfo`),
Sprocket Invaders `CD_Utils.c` (`CD_GetNumTracks`).

| type | in | out |
|---|---|---|
| 1 | `csParam[0]=1` | byte 0 = first track, byte 1 = last track (BCD) |
| 2 | `csParam[0]=2` | bytes 0–2 = lead-out M,S,F (BCD). **CONFIRMED on the LC 575**: raw `43 49 08 00 00` = 43:49:08 |
| 3 | `csParam[0]=3`, long ptr at bytes 2–5, word length at 6–7, start track (BCD) at byte 8 | buffer: 4 bytes per track = control, M, S, F (BCD) |

Control byte bit 2 (`$04`) set = data track.
`ioVRefNum` must be the CD's drive number; we find it by walking the drive
queue for `dQRefNum == driver refNum` (Sprocket hard-codes 1).
**On the LC 575 the driver refNum is −36 and the CD is drive 5**, so
hard-coding 1 would have failed. TOCDump ran correctly on real hardware
(`tests/fixtures/christmas_in_the_aire.toc.txt`).

## 4. "CD Remote Programs" unknowns (PLAN §4.4) — all OPEN
1. Meaning/encoding of the `IndX` length field.
2. `STR#` count = 1 + tracks.
3. `IndX` version written by the LC 575's AppleCD Audio Player.

`tools/cdrp_dump.py <file> --toc *.toc.txt` answers all three automatically:
it prints the version, checks the `STR#` count, and tests each candidate
length meaning (lead-out address / lead-out − 150 / lead-out − track 1 start,
as BCD or as a binary frame count) against the TOC of the same disc.

## 5. TOC text format (`*.toc.txt`, written by TOCDump)
```
# tocdump v1
# disc: <label typed by the user>
first 1
last 12
track 1 00:02:00 audio  # ctrl $00
...
leadout 52:13:40
```
All addresses are absolute MSF as the driver reports them (they include the
2 s lead-in). `#` starts a comment. Line endings may be CR (Mac) or LF.

## 6. Tooling notes
- Retro68 is built in WSL Ubuntu at `~/Retro68-build/toolchain` (multiversal
  headers). `add_application` needs `project(... C CXX)`. `GetDrvQHdr()` has no
  glue; use `&LMGetDrvQHdr()`.
- `tools/rsrcfork.py` reads MacBinary, AppleSingle/AppleDouble, BinHex and raw
  forks. Cross-checked both ways against Retro68: forks built by `Rez` parse
  correctly, and forks we build are read by `ResInfo`.

## 7. LC 575 environment (observed 2026-11-27)
- Ethernet, TCP/IP working; browser is Netscape Navigator 2.02.
- Netscape is set to use an HTTP proxy at 10.0.0.192 (a modernizing proxy,
  identifies as Chrome 91). It **drops POST bodies**, so file uploads need
  "No Proxy for: 10.0.0.143" in Network Preferences → Proxies.
