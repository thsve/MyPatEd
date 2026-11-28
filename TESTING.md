# Host test checklist

## Phase 0: routing to RealGuitar

*(Done. The Test strum switch was removed in phase 2; loading a pattern covers the routing now.)*

Install `build/MyPatEd_artefacts/Release/VST3/My RG Pattern Editor.vst3` in `C:\Program Files\Common Files\VST3\`.

For each host:
1. Add **My RG Pattern Editor** on an instrument track, and **RealGuitar** (Steel String, then Classic) on another.
2. Route the plugin's MIDI output to RealGuitar's track (channel 1).
3. Leave **Test strum** on and start playback.
   - Expected: RealGuitar strums a C chord, down on the beat and up on every "and". The toolbar shows *Playing*, BPM, bar.beat and the MIDI out count rising.
4. Stop: the sound must stop, with no hanging notes. Start again in a loop range: no hanging notes at the loop point.
5. Play a chord into the plugin's track: it must reach RealGuitar (MIDI in count rises).
6. Resize the window, save and reopen the project: the size and the Test strum setting come back.

**Result 2026-11-26 (phase 0 build `966f630`):** all checks OK in Cubase and Unify 2. Bitwig was not available, so it's untested.

| Check | Cubase | Bitwig | Unify 2 |
|---|---|---|---|
| Plugin listed as an instrument and loads | OK | not tested | OK |
| MIDI out reaches RealGuitar | OK | not tested | OK |
| Test strum plays in Steel String | OK | not tested | OK |
| Test strum plays in Classic | OK | not tested | OK |
| No hanging notes on stop / loop | OK | not tested | OK |
| MIDI in passes through | OK | not tested | OK |
| Window size and setting saved with the project | OK | not tested | OK |

**RealGuitar modes (answered):**
- **Steel String:** the strokes play in both **Solo** and **Multi** mode. No extra setting is needed.
- **Classic:** Pattern mode needs **Track** pressed.

## Phase 1: MIDI channels in patterns

Some factory patterns put strokes on MIDI channels 2–4. This test shows whether RealGuitar plays them.

The plugin isn't needed for this test. If My RG Pattern Editor is still routed to RealGuitar, switch **Test strum** off, or its own strums on channel 1 will mix with the test.

1. Import `docs/test-patterns/Channel test 1-4.mid` into a MIDI track that goes to RealGuitar. It's 4 bars of full downstrums on every quarter: bar 1 on channel 1, bar 2 on channel 2, bar 3 on channel 3, bar 4 on channel 4.
2. Hold a chord (C) on the same track, or play one in. In Classic, press **Track** in Pattern mode.
3. Note which bars sound. If the track forces one channel, set it to "Any"/"Original" so the file's channels reach RealGuitar.

**Result 2026-11-26:** the chord plays in all four bars, in both Steel String and Classic.

| Bar (channel) | Steel String | Classic |
|---|---|---|
| 1 (ch 1) | plays | plays |
| 2 (ch 2) | plays | plays |
| 3 (ch 3) | plays | plays |
| 4 (ch 4) | plays | plays |

The file can be written again with `build\MyPatEdTests_artefacts\Debug\MyPatEdTests.exe --write-channel-test "<file>.mid"`.

## Phase 2: playback

Setup as in phase 0: the plugin on an instrument track, its MIDI out to RealGuitar (Steel String, then Classic with **Track** pressed in Pattern mode). Play chords into the plugin's track, or put them on that track's MIDI clip.

1. **Load…** (top right) opens the factory library. Load e.g. `Basic_Strumming\4'4_Basic_S_8th_90-250\S11_Basic_4'4.mid`. The pattern shows in the grid and its name in the header.
2. **Host sync:** hold a chord and start the host. RealGuitar plays the pattern in time, starting at bar 1 of the song and repeating. The playhead moves; the status shows *▶ Host*, the bar.beat and the chord.
3. **Stop / locate / cycle:** stop, start in the middle of a bar, and loop a range in the host. No hanging notes, and the pattern stays in time after a jump.
4. **Loop off:** the pattern plays once from the song start, then stays silent.
5. **Speed ½× / 2×:** half and double time, still in sync.
6. **Own transport:** with the host stopped, press **Play**. The pattern plays from its start at the host tempo. Press Play again to stop. With Loop off, Play switches itself off at the end.
7. **Latch:** turn Latch on, play a chord and release it. The chord keeps sounding in the pattern (status shows it). Play a new chord: it replaces the old one. Turn Latch off: the held chord is released.
8. **Preview:** with a chord held (or latched) and the transport stopped, click a row label, e.g. *Full ↓*, *String 1*, *Bass I*. RealGuitar plays that stroke once.
9. **Output channel:** set Ch 2 and set RealGuitar to channel 2 (if it has a channel setting). Strokes still play.
10. **Bypass** the plugin while it plays: no hanging notes.
11. **Save and reopen** the project: the pattern, the settings and the window size come back.
12. **Patterns that aren't 4/4:** load a 3/4 pattern (e.g. from `Basic_Strumming\3'4_Basic_S_8th_90-250`) and a 6/8 one (from `Blues Slow\6'8_BritBlues_8th_80-150`). With the host in the same meter, the bars line up.

**Result 2026-11-28:** all checks passed in Cubase and Unify 2, with Steel String and Classic. Bitwig not tested (not available).

| Check | Cubase Steel | Cubase Classic | Unify Steel | Unify Classic |
|---|---|---|---|---|
| 1 Load, grid and name | OK | OK | OK | OK |
| 2 Plays in sync with the host | OK | OK | OK | OK |
| 3 No hanging notes on stop / locate / cycle | OK | OK | OK | OK |
| 4 Loop off plays once | OK | OK | OK | OK |
| 5 Speed ½× / 2× | OK | OK | OK | OK |
| 6 Own transport (Play) | OK | OK | OK | OK |
| 7 Latch | OK | OK | OK | OK |
| 8 Preview by clicking a row | OK | OK | OK | OK |
| 9 Output channel 2 | OK | OK | OK | OK |
| 10 Bypass while playing | OK | OK | OK | OK |
| 11 Saved with the project | OK | OK | OK | OK |
| 12 3/4 and 6/8 patterns | OK | OK | OK | OK |
