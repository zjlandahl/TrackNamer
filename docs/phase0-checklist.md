# Phase 0 — checklist for Burt (at the LC 575)

Goal: give us a real "CD Remote Programs" file plus the TOCs of the same discs,
so we can confirm the file format before TrackNamer ever writes to it.

You need: 2–3 audio CDs (ideally different track counts), and a way to move
files between the LC 575 and the modern machine.

1. **Get TOCDump onto the LC 575.** On the PC run
   `python tools/xfer_server.py` (it prints its URL, e.g. `http://10.0.0.143:8000/`).
   On the LC 575, open that URL in the web browser and download
   `TOCDump.hqx` (or `TOCDump.bin`), then decode it with StuffIt Expander.
2. **Make a safety copy first:** duplicate
   `System Folder:Preferences:CD Remote Programs` (if it exists) to the desktop.
3. For **each** CD:
   1. Insert it. Open **AppleCD Audio Player**, open the track list, type the
      disc title and every track title by hand. Use something easy to recognise
      (e.g. the real titles). Optionally, on one disc, change the play order and
      switch one track off. Quit the player.
   2. Run **TOCDump**, type a short label for the disc (e.g. `Abbey Road`),
      press Return, then Return again to quit. It appends to `TOC dump.txt`
      in the same folder as TOCDump.
4. Note whether the LC 575 runs **System 7.6.1 or Mac OS 8.1**, and whether
   **Open Transport** is installed (Control Panels: "TCP/IP" = OT, "MacTCP" = not).
5. Note the **network setup**: Ethernet card in the Comm Slot, or LocalTalk?
6. Copy **`CD Remote Programs`** off the Mac **keeping its resource fork**:
   StuffIt it into a `.sit`, then BinHex it (`.hqx`), or save it as MacBinary
   (`.bin`). A plain copy to a PC disk loses the resource fork, which is where
   all the data lives.
7. Copy **`TOC dump.txt`** off too (plain text is fine).
8. Tell us how you moved the files (floppy, FTP with Fetch, AppleShare,
   SCSI2SD/BlueSCSI…). That becomes the build-transfer method for Phase 1.
9. Your preference for the disc title: just `Album`, or `Artist – Album`?

Then on the modern machine (Claude can do this part):
```
python tools/cdrp_dump.py tests/fixtures/CD_Remote_Programs.hqx --toc tests/fixtures/*.toc.txt
python tools/gnudb_lookup.py tests/fixtures/<disc>.toc.txt --save tests/fixtures/<disc>.gnudb.txt
```
(Split `TOC dump.txt` into one `<disc>.toc.txt` per disc first.)
