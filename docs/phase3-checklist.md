# Phase 3: first hardware test of TrackNamer 0.3d (for Burt at the LC 575)

TrackNamer writes to the real "CD Remote Programs". It makes its own backup
(`CD Remote Programs.bak`, next to the file) before every save, but make
your own copy too for this first test.

1. **Safety copy:** in `System Folder:Preferences`, Option-drag
   `CD Remote Programs` to the desktop.
2. **Quit AppleCD Audio Player** if it's open.
3. Reload `http://10.0.0.143:8000/` and download **TrackNamer.hqx**
   (or `.bin`). Decode it with StuffIt Expander.
4. **Already-named disc, Keep:** insert *Christmas in the Aire* and launch
   TrackNamer. It should read the CD, contact GnuDB, and show a list of
   **2 matches**. Pick one and click **Use**. It should then say the disc
   already has names. Click **Keep**. The window should end with "Kept the
   existing names; nothing changed."
5. **Replace:** choose **File > Look Up CD** (Cmd-L), pick a match, then
   click **Replace**. It should end with "Saved (replaced the old names)."
6. **Check in the player:** open AppleCD Audio Player. The disc should show
   "Mannheim Steamroller - Christmas In The Aire" with GnuDB's track names,
   for example "Herbei, Oh Ihr Gläubigen (O Come All Ye Faithful)".
7. **Player-open guard:** leave the player open, switch to TrackNamer and
   press Cmd-L. Before saving it should ask you to quit AppleCD Audio Player
   (**Try Again** / **Cancel**). Quit the player, click **Try Again**, and
   choose **Keep** at the replace question.
8. **Cancel:** press Cmd-L, and while it says "Connecting…" or "Searching…",
   press **Cmd-.** It should say "Canceled." and stay usable.
9. **New disc (optional):** with TrackNamer still open, insert a CD that
   isn't in the database yet (or the unnamed 14-track one). It should look
   it up by itself and save without asking ("Saved as a new disc." or
   "Saved (replaced the player's default names).").
10. **Send back for checking:** quit TrackNamer, BinHex or MacBinary both
    `CD Remote Programs` and `CD Remote Programs.bak`, and upload them. A
    screenshot or note of anything odd in the TrackNamer window helps too.

If anything goes wrong, restore your desktop copy from step 1 by putting it
back into Preferences (quit the player first).
