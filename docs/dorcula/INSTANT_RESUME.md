# Instant resume

**SETTINGS > DEFAULTS > STARTUP SONG > INSTANT RESUME** powers the Deluge on into the song as it was when it was
switched off, saved or not, with the transport stopped and PLAY ready to carry on from where it was.

## How it works

- **Snapshots:** about 5 s after the song last changed, playing or stopped, with no menu or browser open and nothing
  held, the whole song is written to `RESUME/SLOT_A.XML` or `RESUME/SLOT_B.XML` on the card. Never to your own song
  file, never into `SONGS/`, and recorded samples aren't moved. Not while recording audio. Audio keeps running during
  the write, the way SAVE does while playing; buttons pressed during it act once it's done.
- **Two slots:** each snapshot goes to the slot that doesn't hold the last good one, so a power cut while writing
  still leaves the previous complete snapshot. A slot counts only if its file ends like a song file (`</song>`).
- **Power-on:** the newest complete snapshot taken since you last loaded or saved a song is loaded. SAVE then goes to
  the song it came from (asking before overwriting, as ever); a new song never saved stays unnamed. The display says
  `Resumed (unsaved)`. With no newer snapshot, the last song loaded or saved opens, as LAST OPENED would.
- **Boot-loop safe:** a slot being loaded has a `.BAD` marker beside it. If the Deluge crashes while loading it, the
  marker is still there next time and that slot is skipped (`Resume failed`); the older slot is tried, then the last
  song. A new snapshot into that slot removes the marker.

What can be lost: changes made in the last ~5 s before power-off, plus the write time (unmeasured). Unsaved audio
recordings come back only if their temporary files survive.

## Playback position

The song opens stopped, and the first PLAY carries on from where it was last playing instead of from the beginning.
This works in every STARTUP SONG mode, and also when the song is opened again from the song browser.

- **Kept on the card:** the Deluge gets no warning before its power goes, so the position can't be saved at
  power-off. It's written to `RESUME/POS_A.BIN` / `RESUME/POS_B.BIN` (28 bytes, alternating, checksummed) every 2 s
  while playing and as soon as playback stops. Switching off while playing brings you back to within 2 s of where
  it was; switching off after STOP, to where it stopped.
- **Which song:** the position is kept with the song's folder and name, for the last song that played. Open another
  song and PLAY starts from the beginning as usual.
- **Only the first PLAY** after the song is opened resumes. Stop and PLAY again starts from the beginning (or the
  screen, in the arranger), as always. <> + PLAY, a held arranger pad, and PLAY with RECORD on are unchanged too.
- **Arranger and song view:** a position kept while the arranger was playing resumes when PLAY starts the arranger;
  one kept in song (session) view is the number of ticks played, so every clip is back at its own place in its loop.
  If the song reopens in the other view, PLAY starts from the beginning.
- Internal clock only. Not written while recording audio or exporting stems.
- **Off:** SETTINGS > COMMUNITY FEATURES > RESUME PLAY POSITION.

Code: `src/deluge/storage/resume_position.{h,cpp}`, `resume_position_record.h` (tested in
`tests/unit/resume_position_record_tests.cpp`); `PlaybackHandler::setupPlaybackUsingInternalClock` / `endPlayback`.

## Controls

- **Off:** choose another STARTUP SONG mode. Snapshots stop; the files stay.
- **Skip once:** hold **BACK** while powering on (`Resume skipped`); the last song opens instead.
- **Back to the saved version:** load the song as usual. That also makes older snapshots stop counting.
- **Clear:** SETTINGS > RESET SETTINGS > CLEAR RESUME DATA (asks first) deletes the two slot files, their markers and the
  kept playback position, in `RESUME/` only. Songs, kits, synths and samples are never deleted.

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
8. Play a song for a while, STOP mid-song, wait 2 s, switch off. Power on, PLAY: it carries on from there.
9. Switch off while playing. Power on, PLAY: it carries on from within 2 s of where it was.
10. Same two in the arranger and in song view; then load another song: PLAY starts from the beginning.
11. Listen while playing for a click every 2 s (the position write); COMMUNITY FEATURES > RESUME PLAY POSITION off
    stops the writes.
12. Listen while a snapshot is written: any button lag or audio glitch during the ~5 s-after-edit write?
