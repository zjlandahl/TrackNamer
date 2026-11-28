# TrackNamer

A small classic Mac OS application that looks up the inserted audio CD in
[GnuDB](https://gnudb.org) (the free successor to CDDB/freedb) and saves the
disc and track titles into Apple's **CD Remote Programs** database, so
**AppleCD Audio Player** shows real names. The player itself is not changed.

Built for a Macintosh LC 575 (68LC040, no FPU) running System 7.6.1 with
Open Transport. Any 68k or PowerPC Mac with System 7.x, an AppleCD drive and
TCP/IP (Open Transport or MacTCP) should work.

## Install

1. Download `TrackNamer.hqx` (and optionally `TrackNamer-Helper.hqx`) from
   [Releases](https://github.com/zjlandahl/TrackNamer/releases/latest), decode
   it on the Mac with StuffIt Expander, and put **TrackNamer** anywhere.
2. Make sure TCP/IP works (for example, a web browser can load a page).
3. Make sure your network allows outgoing TCP to `gnudb.gnudb.org` port 8880.

## Use

1. Insert an audio CD and open TrackNamer.
2. It reads the CD, looks it up on GnuDB and saves the titles. If GnuDB has
   several entries for the disc, pick one from the list.
3. When it's done it opens AppleCD Audio Player and quits. You can turn
   either of these off in Preferences.

If a lookup doesn't end in a save (you chose Keep, or GnuDB doesn't know the
disc), TrackNamer stays open. While it's open, inserting another CD looks
that one up as well.
**File > Look Up CD** (Cmd-L) repeats the lookup. **Cmd-.** or **Esc**
cancels a lookup.

### Automatic lookups (TrackNamer Helper)

Put **TrackNamer Helper** in `System Folder:Startup Items`. It's a tiny
background-only app (96K, no window or menu) that watches the CD drive. When
you insert a disc that isn't in CD Remote Programs yet, or still has the
player's default names, it opens TrackNamer. Discs that already have names
are left alone. The helper only reads the database; TrackNamer does all the
writing. To turn it off, drag it out of Startup Items and restart.

### Settings

Disc titles are saved as `Artist - Album` by default. **File > Preferences…**
switches this to just `Album`. The dialog also sets the server, port, and
the name sent to GnuDB. GnuDB asks for a name with each lookup; it doesn't
need to be a real one, and the default is `tracknamer`.

## How it protects your titles

- It **won't write while AppleCD Audio Player is open**. The player keeps the
  database open and would overwrite the changes when it quits. TrackNamer
  asks you to quit the player and click **Try Again**.
- Before every save it copies the database to
  `System Folder:Preferences:CD Remote Programs.bak` (one copy is kept).
- If anything fails partway through a save, it puts that backup back.
- Discs you've already named ask **Keep** or **Replace**. Keep is the default.
  Discs that still have the player's own names ("Audio CD", "Track  1") are
  filled in without asking.
- Replacing a disc's titles also resets that disc's play program to all
  tracks in order. AppleCD Audio Player stores the titles in play order, so a
  custom program would no longer line up with them.
- If the database looks damaged, TrackNamer leaves it alone.
- Titles longer than 63 characters are shortened and end in "…".
  AppleCD Audio Player displays longer titles, but it damages them when it
  saves the database.

## Settings file

`System Folder:Preferences:TrackNamer Prefs` is a plain text file (it opens
in SimpleText):

```
server=gnudb.gnudb.org
port=8880
user=tracknamer
host=localhost
title=artist-album        (or: album)
openplayer=1
quitafter=1
```

Invalid lines are ignored and the defaults are used instead.

## Troubleshooting

| Message | What to check |
|---|---|
| No audio CD in the drive | Insert a CD. Data-only CDs can't be looked up. |
| Can't start networking | Open the TCP/IP (or MacTCP) control panel and set it up. |
| Host name not found / no name server | The name server address in TCP/IP, and the server name in Preferences. |
| Could not connect | GnuDB may be down, or port 8880 may be blocked. Try again later. |
| GnuDB doesn't know this disc | Nobody has submitted it yet. Enter the titles in AppleCD Audio Player by hand. |
| AppleCD Audio Player is open | Quit it, then click Try Again. |

## Building

The pure-logic modules are tested on a modern machine. The app itself is
cross-compiled with [Retro68](https://github.com/autc04/Retro68).

```
make test          # host unit tests (Windows: mingw32-make test)
./build-mac.sh     # in WSL/Linux with Retro68 built at ~/Retro68-build
```

`build-mac.sh` builds both apps and stages `transfer/TrackNamer.bin`,
`transfer/TrackNamer Helper.bin` and their `.hqx` copies, with the Finder bundle flag set.
`tools/xfer_server.py` serves `transfer/` to the Mac's web browser and
accepts uploads. Use BinHex or MacBinary for files with resource forks.

### Layout

| Path | What |
|---|---|
| `src/discid.c` | CDDB disc ID, query string, AppleCD disc length (pure C) |
| `src/cddb.c` | CDDB responses and xmcd entries (pure C) |
| `src/charset.c` | UTF-8 / Windows-1252 to MacRoman (pure C) |
| `src/cdremote.c` | `IndX` / `ProG` / `STR#` byte builders (pure C) |
| `src/prefs.c` | Settings file parsing (pure C) |
| `src/main.c` | App shell, status window, dialogs |
| `src/cdtoc.c` | Reads the TOC from the `.AppleCD` driver |
| `src/net.c` | TCP and name lookup through the MacTCP API (works on Open Transport) |
| `src/cdremote_mac.c` | Safe database writes through the Resource Manager |
| `src/prefs_mac.c` | Prefs file; finding and launching AppleCD Audio Player |
| `src/helper.c` | TrackNamer Helper: background-only, opens TrackNamer for new discs |
| `tests/host/` | C unit tests against real fixtures from the LC 575 |
| `tools/` | Host tools (resource-fork dumper, GnuDB lookup, transfer server, icon generator) plus the TOCDump and NetSpike test apps |
| `docs/research.md` | Confirmed format facts, with the fixtures that prove them |

## Credits

Disc data comes from GnuDB. The "CD Remote Programs" format follows Apple
Technote DV 25, checked against real files written by AppleCD Audio Player.

## License

MIT. See [LICENSE](LICENSE).
