# Host test checklist

## Phase 0: routing to RealGuitar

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
