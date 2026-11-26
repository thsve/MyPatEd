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

| Check | Cubase | Bitwig | Unify 2 |
|---|---|---|---|
| Plugin listed as an instrument and loads | | | |
| MIDI out reaches RealGuitar | | | |
| Test strum plays in Steel String | | | |
| Test strum plays in Classic | | | |
| No hanging notes on stop / loop | | | |
| MIDI in passes through | | | |
| Window size and setting saved with the project | | | |

**Also find out (open questions in PLAN.md):**
- In **Steel String**, which mode plays the strokes from MIDI (Multi mode, or Song mode). Note any setting it needs.
- In **Classic**, whether Pattern mode needs **Track** pressed.
