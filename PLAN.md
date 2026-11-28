# TrackNamer — Project Plan

A small classic Mac OS application for a **Macintosh LC 575** that looks up the
inserted audio CD in **GnuDB** (the free CDDB/FreeDB successor) and writes the
disc and track titles into Apple's own **"CD Remote Programs"** database, so
**AppleCD Audio Player** shows real names with no changes to the player.

This file is the source of truth for the project. Claude Code: read it fully
before starting, work phase by phase, and update the **Status** and
**Decisions log** sections as you go.

---

## 1. Goals and non-goals

**Goals**
- One-click flow: insert CD → launch TrackNamer → titles saved → open AppleCD Audio Player.
- Runs on real hardware: LC 575 (68LC040, **no FPU**), System 7.6.1 or Mac OS 8.1, Ethernet.
- Writes valid `IndX` / `ProG` / `STR#` resources exactly as AppleCD Audio Player expects.
- Never corrupts an existing "CD Remote Programs" file (back it up, write safely).

**Non-goals (v1)**
- No HTTPS, no MusicBrainz, no proxy server.
- No submitting data back to GnuDB.
- No startup extension (INIT) that runs automatically on CD insert. Possible v2.
- No PowerPC build. 68k only (a 68k app also runs on PPC Macs).

---

## 2. Target environment

| Item | Value |
|---|---|
| Machine | Macintosh LC 575, 68LC040 @ 33 MHz, no FPU |
| OS | System 7.6.1 or Mac OS 8.1 (max for this machine) |
| Networking | Open Transport preferred; MacTCP API as fallback (see Phase 1 spike) |
| CD drive | Internal AppleCD, driver `.AppleCD` |
| Toolchain | **Retro68** (GCC cross-compiler for 68k classic Mac), built on the dev Mac |
| Emulator for dev | QEMU `q800` (Quadra 800, 68040) with Mac OS 7.6.1/8.1 for networking + UI; Basilisk II as an alternative |

**Compiler rules:** no floating point anywhere (build with soft-float or just avoid
`float`/`double`). Plain C (C99 subset Retro68 handles well). Keep the binary small.

---

## 3. Architecture

```
src/
  main.c          App shell: menu bar, one window, status text, event loop
  cdtoc.c/.h      Read TOC from .AppleCD driver -> struct DiscTOC
  discid.c/.h     CDDB disc ID + Apple disc length from DiscTOC (pure logic)
  net.c/.h        TCP connect/send/recv-line abstraction (OT or MacTCP backend)
  cddb.c/.h       CDDB protocol client: hello, proto, query, read; xmcd parser (pure logic)
  charset.c/.h    UTF-8 -> MacRoman conversion table (pure logic)
  cdremote.c/.h   Read/modify "CD Remote Programs" via Resource Manager
  prefs.c/.h      Server host/port, hello user string, title format
tests/
  host/           Native (macOS/Linux) unit tests for the pure-logic modules
  fixtures/       Saved TOCs, server responses, sample CD Remote Programs files
docs/
  research.md     Notes and confirmed facts (see Phase 0)
```

Keep everything that isn't Toolbox-dependent (`discid`, `cddb` parsing, `charset`,
the byte-level resource builders in `cdremote`) **pure C with no Mac headers**, so
it compiles and is unit-tested on the host machine. This is where most bugs will be,
and testing on the LC 575 is slow.

---

## 4. Reference specs

### 4.1 Reading the TOC (`.AppleCD` driver)
- `OpenDriver("\p.AppleCD", &refNum)`, then `PBControl` with `csCode = 100` (ReadTOC).
  - type 1 → first and last track numbers (BCD)
  - type 2 → lead-out address, MSF (BCD)
  - type 3 → start address (MSF, BCD) for each track
- Apple sample code that does this: **Sprocket Invaders `CD_Utils.c`** (Apple developer archive). Use it as the reference.
- Convert all BCD → binary right away; `DiscTOC` stores frames (1/75 s) as integers.

### 4.2 CDDB disc ID (standard algorithm)
- `offset[i]` = track start in frames, **including the 150-frame (2 s) lead-in**.
- `n = Σ digitsum(offset[i] / 75)` across tracks
- `t = leadout_secs − first_track_secs`
- `discid = ((n % 0xFF) << 24) | (t << 8) | num_tracks`
- Test against known IDs (several real discs + published examples) before going near the network.

### 4.3 CDDB protocol (GnuDB)
- Host `gnudb.gnudb.org`, CDDBP on TCP **8880** (888 also documented). HTTP mode
  `GET /~cddb/cddb.cgi?cmd=...&hello=...&proto=...` on port 80 is an alternative.
- Session: banner (`200`/`201`) → `cddb hello <user> <host> TrackNamer <ver>` →
  `proto 6` → `cddb query <discid> <ntrks> <off1> … <offN> <nsecs>` → `cddb read <categ> <discid>` → `quit`.
- Query responses: `200` exact match (single line), `210`/`211` multiple/inexact list
  ending in a `.` line, `202` no match, `4xx/5xx` errors.
- Read response: xmcd format ending in `.` line. Keys: `DTITLE=Artist / Album`,
  `TTITLEn=` (0-based). **Keys can repeat. Concatenate values for repeated keys.**
  Ignore `#` comment lines.
- Use `proto 6` (UTF-8) and convert to MacRoman in `charset.c`. Characters with no
  MacRoman equivalent become `?`.
- **Verify in Phase 0:** whether GnuDB wants a particular `hello` user format (some
  servers ask for an email address). Make it a pref.

### 4.4 "CD Remote Programs" (Apple Technote DV 25)
File: `System Folder:Preferences:CD Remote Programs` (find with `FindFolder(kOnSystemDisk, kPreferencesFolderType, …)`). Resource file, big-endian.

**`IndX` ID 128**, only one in the file:
| Offset | Size | Field |
|---|---|---|
| 0 | 2 | Version (example `$1214`, meaning undocumented. **Keep the existing value; use `$1214` for new files**) |
| 2 | 2 | Number of CDs |
| 4+6i | 1 | Track count (binary) |
| 5+6i | 3 | Disc length: minutes, seconds, blocks (1/75 s), **BCD** |
| 8+6i | 2 | Resource ID shared by this CD's `ProG` and `STR#` (from `Unique1ID`) |

**`ProG`**, ID = the CD's ID: 2-byte track count (binary), then per position 1 byte
play flag (`01` play / `00` skip) + 1 byte track number (BCD). Default: tracks 1…n, all `01`.

**`STR#`**, same ID: 2-byte count, then Pascal strings. String 1 = disc title;
strings 2…n+1 = track titles in `ProG` play order. Count is presumably `1 + n`.
Max 255 bytes per string.

**Unconfirmed: settle in Phase 0 against a real file, not the technote:**
1. Exactly which "length" goes in `IndX`: the lead-out address, or lead-out minus the
   2 s lead-in, or lead-out minus the first track start. The technote also has a
   template that labels it "Number of blocks on CD" as hex, which conflicts with
   the BCD text.
2. That the `STR#` count is `1 + n`.
3. The `IndX` version value the LC 575's AppleCD Audio Player writes.

---

## 5. Phases

Each phase ends with its acceptance criteria met and a short note in **Status**.

### Phase 0: Ground truth (needs Burt at the LC 575)
- [ ] Burt enters titles for 2–3 real CDs by hand in AppleCD Audio Player, then copies
      "CD Remote Programs" off the Mac (keep the resource fork: StuffIt, MacBinary, or
      a disk image) into `tests/fixtures/`.
- [ ] For the same CDs, capture the TOC (a tiny TOC-dump test app, or an existing tool) → `tests/fixtures/*.toc.txt`.
- [ ] Write a host-side dumper (Python is fine) that parses the resource fork and prints
      `IndX`/`ProG`/`STR#`. Use it to settle the three unknowns in §4.4.
- [ ] Look up those same discs on GnuDB from a modern machine (`nc gnudb.gnudb.org 8880`),
      save the transcripts to `tests/fixtures/`. Confirm the `hello` requirements.
- **Done when:** `docs/research.md` records confirmed answers to the §4.4 unknowns and the
  hello format, with fixtures that prove them.

### Phase 1: Toolchain and networking spike
- [ ] Retro68 builds a 68k "Hello" app that runs in QEMU q800 and on the LC 575.
- [ ] Spike: open a TCP connection to `gnudb.gnudb.org:8880` and show the banner line.
      Try **Open Transport** first. If linking OT for 68k under Retro68 is a problem,
      switch to the **MacTCP** driver API (`.IPP`), which also works on OT systems.
      Write the choice in the Decisions log.
- [ ] Settle the build-to-Mac transfer method (see §7) and write it in the README.
- **Done when:** the banner appears on the real LC 575.

### Phase 2: Pure-logic core (host-tested)
- [x] `discid.c`: CDDB ID + Apple length, tested against Phase 0 fixtures.
- [x] `cddb.c`: response-code handling, multi-match list parsing, xmcd parsing
      (repeated keys, comments, missing tracks, `DTITLE` without ` / `).
- [x] `charset.c`: UTF-8 → MacRoman, including malformed input.
- [x] `cdremote` builders: produce `IndX` entry / `ProG` / `STR#` byte buffers; round-trip
      the Phase 0 fixture files byte-for-byte.
- **Done when:** `make test` passes on the host with every fixture covered.

### Phase 3: Mac integration
- [x] `cdtoc.c`: read the real TOC; show the disc ID and track count in the window.
- [x] `net.c` + `cddb.c`: full lookup with a timeout and the ability to cancel (Cmd-.).
- [x] Multiple matches: show a simple list dialog to pick one.
- [x] `cdremote.c` write path:
  - Refuse to write while AppleCD Audio Player is running (check the Process Manager); tell the user to quit it.
  - Back up the file first (`CD Remote Programs.bak`, one copy kept).
  - Create the file with an empty `IndX` (version `$1214`) if it doesn't exist.
  - If the disc is already present (same length + track count): ask to replace or skip.
  - Get a new ID with `Unique1ID` for both `ProG` and `STR#`. Call `ChangedResource`/`UpdateResFile`. Check `ResError` after every call.
- **Done when:** on the LC 575, a disc looked up by TrackNamer shows correct names in
  AppleCD Audio Player, and the discs Burt entered by hand are untouched.

### Phase 4: Polish
- [x] Prefs dialog: server, port, hello user, disc title format (`Album` vs `Artist – Album`).
- [x] Clear errors: no CD, audio-less CD, no network/DNS, server error, no match.
- [x] Truncate titles over 255 bytes cleanly (never split a multi-byte character before conversion).
      Then fit them to 63 characters, the most AppleCD Audio Player keeps intact.
- [x] About box, icon, `SIZE` resource with a sensible memory partition (aim for ≤ 512 KB).
- [x] README: install, usage, building.

### Phase 5 (optional, later)
- [x] Background-only helper that runs on CD insert (TrackNamer Helper).
- [ ] Batch mode: queue several discs (not needed: the helper covers it).
- [ ] Optional HTTP mode as a fallback if port 8880 is ever blocked.

---

## 6. Risks

| Risk | Mitigation |
|---|---|
| `IndX` length field meaning differs from the technote | Phase 0 settles it against real files before any write code |
| Corrupting the user's existing database | Backup, refuse while the player is running, round-trip tests, `ResError` checks |
| OT linking for 68k is awkward under Retro68 | MacTCP fallback, decided in the Phase 1 spike |
| GnuDB changes rules or goes away | Server/port in prefs; HTTP mode later; a modern-side proxy is a possible v2 |
| CD audio/TOC doesn't work in the emulator | TOC code is tested only on real hardware; everything else in the emulator or on the host |
| Apple length collisions between two discs | Also match on track count; ask before overwriting |

---

## 7. Open questions for Burt
1. How will builds get onto the LC 575? (AppleShare via Netatalk, FTP with Fetch, a SCSI2SD/BlueSCSI
   image, floppy…) The Phase 1 workflow depends on it.
2. Which OS is on the LC 575 now: 7.6.1 or 8.1? Is Open Transport installed?
3. Disc title format: just the album, or `Artist – Album`? (AppleCD has no artist field.)
4. Is there an Ethernet card in the Comm Slot, or is the network over LocalTalk?

---

## 8. Instructions for Claude Code
- Work one phase at a time. Don't start Phase 3 write code before Phase 0's unknowns are settled.
- Keep pure logic free of Mac headers. Add a host test for every bug fixed.
- Before anything that needs the real Mac or Burt's hands, stop and write a short, numbered checklist of what he should do.
- Never write to a real "CD Remote Programs" without the backup step in place.
- Keep commits small, with messages that name the phase.

## Status
**Project done for now (2026-11-27).** TrackNamer 0.6.1 and TrackNamer Helper
0.1 are in daily use on the LC 575. Still open, optional: an HTTP lookup
fallback in case GnuDB's port 8880 is ever blocked.

- Phase 0: **done 2026-11-27.** All §4.4 unknowns settled against a real database
  from the LC 575 (`docs/research.md` §4): IndX length = lead-out address as
  BCD M:S:F; STR# count = 1 + n; version `$1214`. TOCDump runs on the LC 575
  (drive 5); a real GnuDB lookup is captured. Host tools: `tools/` (self-tests:
  `python tools/test_tools.py`). Still open from §7: OS version / OT (Q2) and
  disc title format (Q3).
- Phase 1: **done 2026-11-27.** NetSpike (`src/net.c`, MacTCP API + DNR on
  System 7.6.1 + Open Transport) resolved gnudb.gnudb.org, showed the banner
  and ran hello/proto 6/query on the real LC 575
  (`tests/fixtures/netspike_lc575.log.txt`). Build transfer:
  `tools/xfer_server.py`. Note for Phase 3: the server may drop the
  connection right after `quit` (-23012) before `230` arrives; treat as normal.
- Phase 2: **done 2026-11-27.** `src/discid.c`, `charset.c`, `cddb.c`, `cdremote.c`
  (pure C, no Mac headers). `make test` (Windows: `mingw32-make test`) runs 118
  C checks plus the Python tool tests, all against the LC 575 fixtures: disc
  IDs and query string as GnuDB accepted them; the real match list/entry; IndX,
  all 3 ProG and all 3 STR# rebuilt byte-for-byte (including the player's
  "Audio CD"/"Track %2d" defaults). Also cross-compiles for 68k with no
  warnings and no floating point (~6.4 KB).
- Phase 3: **done 2026-11-27.** Burt's hardware test passed every step, and the
  database TrackNamer wrote (`tests/fixtures/CD_Remote_Programs_2_tracknamer.bin`,
  from the .bak) checks out byte-for-byte: untouched discs identical, IndX
  appended correctly, replaced titles exactly as built from GnuDB (MacRoman),
  new disc added with a fresh ID and default program.
  TrackNamer 0.3d (`./build-mac.sh` in WSL; 66 KB): status window, auto
  lookup at launch and on disc insert, Cmd-L, Cmd-./Esc cancel (async MacTCP
  calls + abort), pick-one dialog for multiple matches, Keep/Replace alert for
  named discs (Keep is the default), player-running guard with Try Again,
  backup to `CD Remote Programs.bak` before every save, automatic restore on
  any failure, damaged IndX = refuse. Replacing titles also resets that
  disc's play program to default, because titles are stored in play order.
- Phase 4: **done 2026-11-27.** TrackNamer 0.6.1 (75 KB) passed every step
  of `docs/phase4-checklist.md` on the LC 575.
  - 0.4: Preferences dialog + `TrackNamer Prefs` text file (`src/prefs.c`,
    host-tested); opens AppleCD Audio Player after saving (Apple Menu Items
    alias first, then Desktop DB creator 'aucd'); friendlier network error
    hints; Finder icon (all sizes/depths, `tools/make_icon.py`) with BNDL,
    bundle bit set by `tools/stage_app.py`; README.
  - 0.5 (Burt's request): quits itself after a successful save ("Quit
    TrackNamer after saving" pref, on by default).
  - 0.6: titles cut to 63 characters, because the player damages longer ones
    when it saves (see Decisions log). The cut title survives the player's
    save intact.
  - 0.6.1: the Keep/Replace alert is tall enough for two 3-line titles.
  - 164 C checks + 8 Python tests pass.
- Phase 5 (optional): auto-lookup **done 2026-11-27.** TrackNamer Helper 0.1
  passed `docs/phase5-checklist.md` on the LC 575. Background-only app (`src/helper.c`,
  96K partition, ~40 KB code) for Startup Items: polls the CD drive every
  2 s (mounted volume or disk-in-place flag), reads the TOC of a new disc,
  checks CD Remote Programs read-only, and launches TrackNamer only for
  discs that are missing or still have the player's default names.
  164 C checks + 9 Python tests pass.

## Decisions log
- 2026-11-27: Phase 0 host tooling in Python (stdlib only); TOC fixtures are a
  small text format (`docs/research.md` §5) written directly by TOCDump.
- 2026-11-27: Networking uses the **MacTCP driver API** (`.IPP`) + the `dnrp`
  resolver, not native OT: this Retro68 install has OT libraries only for PPC,
  and OT on 7.6.1 runs MacTCP-API apps (Netscape 2.02 on the LC 575 does).
  Structs are declared in `src/net.c` with static offset asserts; the DNR is
  called through an asm shim (MPW C convention, D2 clobbered).
- 2026-11-27: Default disc title format is **`Artist - Album`** (Burt's choice;
  matches what he typed by hand). `Album` only is a pref. If DTITLE has no
  " / ", the whole DTITLE is used once.
- 2026-11-27: Text that isn't valid UTF-8 is decoded as Windows-1252 rather
  than turned into '?'s (mis-submitted CDDB entries are usually Latin-1).
  Missing track titles get the player's own "Track %2d" default.
- 2026-11-27: Unnamed entries (player defaults) are filled in without asking;
  named entries ask Keep/Replace, default Keep.
- 2026-11-27: Prefs are a plain `key=value` text file (type TEXT/ttxt) so they
  can be fixed in SimpleText; invalid values fall back to defaults.
- 2026-11-27: "Open AppleCD Audio Player after saving" defaults to on (the
  one-click flow in the goals). AppleCD's creator code is unconfirmed, so the
  launcher looks for "AppleCD Audio Player" in Apple Menu Items first.
- 2026-11-27: TrackNamer quits after a successful save (Burt's request), so the
  player is left in front. Pref `quitafter`, default on. Keep, errors and
  "not found" leave the window open so the message can be read.
- 2026-11-27: Titles are cut to **63 characters** (ending in "…" when cut).
  AppleCD Audio Player shows longer titles but keeps them in a Str63-sized
  buffer: a 91-character disc title written by 0.4 came back from the player
  with the right length byte but only 67 bytes intact
  (`transfer/uploads/CD Remote Programs.bak-174400.bin`, disc 32027).
  Titles up to 49 characters are confirmed safe; 63 is the Str63 limit.
- 2026-11-27: Phase 5 auto-lookup is a background-only **launcher**, not an
  INIT and not a second copy of the lookup: it can't show dialogs, so all
  choices, writes and safety checks stay in TrackNamer. It skips discs that
  already have names (no Keep/Replace prompt on every insert) and never
  writes. Burt chose this over an INIT (crash risk) and a full background
  lookup (~400K resident, no dialogs).
- 2026-11-27: Phase 2 round-trip target is resource *contents* (IndX/ProG/STR#
  bytes), not whole-fork layout, which the Resource Manager owns.
- 2026-11-27: A disc entry still holding the player's defaults ("Audio CD",
  "Track %2d") counts as unnamed; overwrite it without the replace/skip prompt.
- 2026-11-27: Default CDDB hello is `tracknamer localhost`; GnuDB accepts it
  (no email required). Still a pref.
- 2026-11-27: Find the CD's drive number from the drive queue rather than
  hard-coding 1 as Sprocket Invaders does.
- 2026-11-27: Build/file transfer to the LC 575 = `tools/xfer_server.py`, a tiny
  HTTP/1.0 server on the dev PC (download + upload form). Basilisk II AppleShare
  was ruled out: it runs on slirp NAT, which can't carry AppleTalk, and bridging
  needs a TAP driver install. Files from the Mac go up as .hqx/.bin.

## References
- Apple Technote DV 25, "CD Remote Programs Database": https://developer.apple.com/library/archive/technotes/dv/dv_25.html
- Sprocket Invaders `CD_Utils.c` (`.AppleCD` driver usage): https://developer.apple.com/library/archive/samplecode/SprocketInvadersOld/Listings/Source_CD_Utils_c.html
- GnuDB: https://gnudb.org
- Retro68: https://github.com/autc04/Retro68
- Audio CD Mover (classic Mac tool for editing CD Remote Programs) — useful for checking output by hand.
