# Instant resume

**SETTINGS > DEFAULTS > STARTUP SONG > INSTANT RESUME** powers the Deluge on into the song as it was when it was
switched off, saved or not, with the transport stopped.

## How it works

- **Snapshots:** about 5 s after the song last changed, while **stopped**, with no menu or browser open and nothing
  held, the whole song is written to `RESUME/SLOT_A.XML` or `RESUME/SLOT_B.XML` on the card. Never to your own song
  file, never into `SONGS/`, and recorded samples aren't moved. Nothing is written while playing (to keep sample
  streaming safe until the write time is measured on hardware); a change made while playing is written after STOP.
- **Two slots:** each snapshot goes to the slot that doesn't hold the last good one, so a power cut while writing
  still leaves the previous complete snapshot. A slot counts only if its file ends like a song file (`</song>`).
- **Power-on:** the newest complete snapshot taken since you last loaded or saved a song is loaded. SAVE then goes to
  the song it came from (asking before overwriting, as ever); a new song never saved stays unnamed. The display says
  `Resumed (unsaved)`. With no newer snapshot, the last song loaded or saved opens, as LAST OPENED would.
- **Boot-loop safe:** a slot being loaded has a `.BAD` marker beside it. If the Deluge crashes while loading it, the
  marker is still there next time and that slot is skipped (`Resume failed`); the older slot is tried, then the last
  song. A new snapshot into that slot removes the marker.

What can be lost: changes made in the last ~5 s before power-off, plus the write time (unmeasured); changes made
while playing if the power goes before STOP. Unsaved audio recordings come back only if their temporary files survive.

## Controls

- **Off:** choose another STARTUP SONG mode. Snapshots stop; the files stay.
- **Skip once:** hold **BACK** while powering on (`Resume skipped`); the last song opens instead.
- **Back to the saved version:** load the song as usual. That also makes older snapshots stop counting.
- **Clear:** SETTINGS > RESET SETTINGS > CLEAR RESUME DATA (asks first) deletes the two slot files and markers in
  `RESUME/` only. Songs, kits, synths and samples are never deleted.

## Startup song fix (all modes)

The startup song used to be overwritten with the current song on every exit from the settings menu, even an unsaved
new song, so the next power-on said `Song missing` and started empty. It's now set only when a song is loaded (LAST
OPENED, INSTANT RESUME) or saved (LAST SAVED, INSTANT RESUME). `SETTINGS/CommunityFeatures.XML` is written as
`CommunityFeatures.new` and then renamed into place, so a power cut can't leave no settings file.

Older firmware reads the INSTANT RESUME mode as BLANK and ignores the new attributes.

Code: `src/deluge/storage/instant_resume.{h,cpp}`; boot in `setupStartupSong` (`deluge.cpp`); changes noted by
`ActionLogger::getNewAction` / `revert`, `Instrument::beenEdited` and leaving the sound editor.

## Hardware test (not yet done)

1. STARTUP SONG = INSTANT RESUME. Load a song, change a few steps, stop, wait 10 s, switch off. Power on: the changes
   are back, `Resumed (unsaved)`, transport stopped, SAVE offers the original name.
2. Make a change, switch off within 2 s: the previous state comes back (expected loss).
3. Hold BACK while powering on: `Resume skipped`, the last saved/loaded song opens.
4. Load a different song, don't edit, power cycle: that song opens (older snapshot ignored).
5. Pull the power during a snapshot (watch the card LED ~5 s after a change): the next boot still resumes.
6. RESET SETTINGS > CLEAR RESUME DATA: the `RESUME/` files are gone, nothing else on the card changed.
7. With LAST OPENED: open a new empty song, go in and out of SETTINGS, power cycle: the last opened song still opens.
8. Listen while a snapshot is written: any button lag or audio glitch during the ~5 s-after-edit write?
