# Phase 5: test TrackNamer Helper 0.1 (for Burt at the LC 575)

TrackNamer Helper has no window and no menu. It watches the CD drive and
opens TrackNamer when you insert a disc that doesn't have names yet.

You'll need one audio CD that has **never** been in this Mac (so it isn't in
CD Remote Programs) and one that already has names, like A Charlie Brown
Christmas.

1. Quit TrackNamer and AppleCD Audio Player.
2. Reload `http://10.0.0.143:8000/` and download **TrackNamer Helper.hqx**.
   Decode it with StuffIt Expander. Keep TrackNamer 0.6.1 where it is; the
   helper finds it on its own.
3. Drag **TrackNamer Helper** into `System Folder:Startup Items`.
4. Double-click it once to start it now (after this it starts by itself at
   every restart). **Nothing will appear; that's expected.**
   - Apple menu > About This Macintosh should list "TrackNamer Helper" using
     96K. Tell me if it isn't listed.
5. **Named disc:** insert A Charlie Brown Christmas. Wait 15 seconds.
   Nothing should happen: no TrackNamer, no alert.
6. **New disc:** eject it and insert a disc that has never been in this
   Mac. Within a few seconds TrackNamer should open, look it up, save it,
   open AppleCD Audio Player and quit. Roughly how long did it take for
   TrackNamer to appear?
7. **Same disc again:** quit the player, eject the disc and insert it
   again. Nothing should happen now, since it has names.
8. **Restart test:** restart the Mac with a new (unnamed) disc already in
   the drive, if you have a second one. TrackNamer should open by itself
   after the Finder appears. (Skip this if you have no second new disc.)
9. **Data CD (optional):** insert a data CD-ROM. Nothing should happen.

To turn the helper off: drag it out of Startup Items and restart.

If TrackNamer never opens in step 6, tell me, and whether an "Audio CD"
icon appears on the desktop when you insert a disc.
