# Phase 4: test TrackNamer 0.4 (for Burt at the LC 575)

1. Quit TrackNamer 0.3d and AppleCD Audio Player. Throw away the old
   TrackNamer app, or keep it in a separate folder.
2. Reload `http://10.0.0.143:8000/` and download **TrackNamer.hqx**. Decode
   it with StuffIt Expander.
3. **Icon:** the new TrackNamer should show a silver CD with a music note.
   If it shows a generic app icon, the Finder hasn't picked up the icon yet;
   rebuilding the desktop (hold Cmd-Option at startup) fixes that. Tell me
   either way.
4. **About:** Apple menu > About TrackNamer… should say 0.4.
5. **Preferences:** File > Preferences… The fields should show
   `gnudb.gnudb.org`, `8880`, `tracknamer`, "Artist - Album" selected, and
   the "Open AppleCD Audio Player after saving" box checked.
   - Type `99999` as the port and click Save. It should beep and select the
     port field. Put back `8880`.
   - Click Save. A `TrackNamer Prefs` file should appear in
     `System Folder:Preferences` and open in SimpleText.
6. **Opening the player:** insert a disc (or press Cmd-L), Replace or Keep
   as you like. After a save, AppleCD Audio Player should open by itself.
   Did it? (If not, tell me the error number shown in the window.)
7. **Album only:** in Preferences, choose "Album only", save, look up a
   disc, choose Replace. The disc title in the player should be just the
   album. Switch back to "Artist - Album" afterward if you prefer it.
8. **Error messages (optional):** set the server to `nosuch.example` and
   look up. The window should say the host name wasn't found and suggest
   checking Preferences. Click Defaults, then Save, to restore.

## TrackNamer 0.5: quits after saving

9. Download **TrackNamer.hqx** again and replace 0.4 with it (About should
   say 0.5).
   - Preferences should have a new box, "Quit TrackNamer after saving",
     already checked.
   - Look up a disc and choose Replace (or use one that still has the
     default names). After it saves, TrackNamer should quit by itself and
     leave AppleCD Audio Player in front.
   - Choosing **Keep**, or a disc GnuDB doesn't know, should leave
     TrackNamer open so you can read the message.

## TrackNamer 0.6: long titles

10. Download **TrackNamer.hqx** again (About should say 0.6). Keep
    Preferences on **Album only** for this test.
    - Insert A Charlie Brown Christmas, pick the entry with the long title,
      and choose **Replace** (the old name in the alert will look garbled,
      which is expected).
    - The player should open showing
      "A Charlie Brown Christmas: The Original Sound Track Recording…".
    - **Quit the player** (this is when it saves), then look up the disc
      again with TrackNamer. The "already has names" alert should show the
      same title with no garbage after it. Click Keep.
    - Switch back to "Artist - Album" if you prefer it.
