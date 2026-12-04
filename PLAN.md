# My RG Pattern Editor — Project Plan

A VST3 plugin (Windows, 64-bit) for writing guitar rhythm patterns for **MusicLab RealGuitar 6**, both Steel String and Classic.
Its workflow copies the *Riffer* in Ample Sound's Ample Guitar (Riffer 4 manual: <https://www.amplesound.net/en/Guitar_Riffer.pdf>).
Ample's graphics and name are not used. The look is the same as MyLFO and VST3Mixer.

The plugin loads as an instrument with silent stereo out, like MyLFO. It plays the pattern as MIDI into RealGuitar on another track.

---

## 1. Environment

| Item | Value |
|---|---|
| IDE / compiler | Visual Studio 2026 Community, MSVC |
| CMake | 4.x (bundled with VS 2026), preset `vs2026` |
| JUCE | 9.0.6, git submodule at `external/JUCE` (pinned tag) |
| Language | C++20 |
| Formats | VST3 only |
| Folder / repo | `C:\Users\thsve\source\repos\MyPatEd` |
| Product name | **My RG Pattern Editor** |
| Codes | `COMPANY_NAME "MyPatEd"`, manufacturer `Mype`, plugin `Mrgp` (new, so hosts never mix it up with MyLFO) |
| Target hosts | Cubase, Bitwig, Unify 2 |

### Daily workflow
```
cmake --preset vs2026
cmake --build --preset debug      # or: release
ctest --preset debug              # builds + runs unit tests, then the VST3 + pluginval (if tools/pluginval is present)
```
- **Output:** `build/MyPatEd_artefacts/<Config>/VST3/My RG Pattern Editor.vst3`
- **pluginval:** unpack `pluginval.exe` into `tools/pluginval/` (git-ignored). It's copied from MyLFO.
- **Installing:** copy the `.vst3` bundle to `C:\Program Files\Common Files\VST3` (this needs admin).
- **git:** `http.sslBackend=schannel`, as in MyLFO.

---

## 2. Background: how RealGuitar patterns work

### The Stroke Map (RealGuitar manual, p. 100)
A RealGuitar pattern is **not** pitched notes. It's a rhythm of *strokes*, MIDI notes 1–22 at the bottom of the range.
The chord comes from notes held in RealGuitar's chord input range (its "Main zone", **E1–B4**, middle C = C3). RealGuitar builds the voicing itself.

| Note | Name | Stroke |
|---|---|---|
| 22 | A#-1 | Slow upstrum |
| 21 | A-1 | Slow downstrum |
| 20 | G#-1 | Muted upstrum |
| 19 | G-1 | Muted downstrum |
| 18 | F#-1 | Full upstrum |
| 17 | F-1 | Full downstrum |
| 16 | E-1 | Full downstrum 1 semitone lower |
| 15 | D#-1 | Full downstrum 2 semitones lower |
| 14 | D-1 | Full downstrum 3 semitones lower |
| 13 | C#-1 | 1st string |
| 12 | C-1 | 2nd string |
| 11 | B-2 | 3rd string |
| 10 | A#-2 | 4th string |
| 9 | A-2 | Bass I (root) |
| 8 | G#-2 | Bass II (alternate bass) |
| 7 | G-2 | Muted top upstrum |
| 6 | F#-2 | Muted top downstrum |
| 5 | F-2 | Top upstrum |
| 4 | E-2 | Top downstrum |
| 3 | D#-2 | Top downstrum 1 semitone lower |
| 2 | D-2 | Top downstrum 2 semitones lower |
| 1 | C#-2 | Top downstrum 3 semitones lower |

"Top" strums use only the 3–4 highest strings. The "semitones lower" strums are used for chord slides.

### The factory library (read-only)
`C:\Program Files (x86)\MusicLab\RealGuitar 6\Loops\Pattern Library`. It has 20 categories, Style subfolders and 1,253 `.mid` files. An analysis of every file found:
- **Format:** SMF **format 1, 2 tracks** (the manual says format 0, which is wrong). Track 1 holds tempo, time signature and key; track 2 holds the notes.
- **Resolution varies:** 480 (830 files), 120 (394), 192 (16) or 384 (13) ticks per quarter note.
- **Content:** only Stroke Map notes 1–22, with note-off sent as note-on velocity 0. The only controller is CC7 (26 events in total).
- **Channels:** 92% of the notes are on channel 1, and the rest are on channels 2–4. RealGuitar plays strokes on all of them (tested 2026-11-26), so the channel makes no difference to the sound.
- **Time signatures:** 4/4 (1,056 files), 3/4 (162), 6/4 (24), 6/8 (11). 21,003 strokes in total.
- **Length:** in 461 files the end-of-track marker sits on the last note-off, not on the bar line (e.g. tick 420 of a 480-tick bar). A pattern's length is therefore its end **rounded up to whole bars**.
- **Doubled strokes:** 16 files (BluesRock (El), BluesShuffle, JazzWaltz) have the same stroke twice at the same moment. Both copies are kept: note-offs are paired first in, first out.
- **Names carry metadata:** `Style = meter_style_technique_feel_tempo range`, e.g. `4'4_Basic_S_8th_90-250`. `S` = strum, `P` = pick, `B` = bass and chord. These drive the browser filters.
- Each category has a `*_ReadMe.txt`, shown as info in the browser.

---

## 3. Decisions (2026-11-26)

1. **The stroke pattern editor is the core.** A melody/tab lane for RealGuitar's Solo mode is an optional later phase.
2. **Chords come from both** a chord lane in the plugin and the DAW's MIDI input. Held DAW chords override the lane while held. Latch works for both.
3. **User patterns** go in `Documents\MyPatEd\Patterns`. The factory library is never written to.
4. **Steel String and Classic** are both supported. They share the Stroke Map. Voicings and effects may differ, so there's a Steel/Classic setting.
5. **Note names on String 1–4 and Bass I/II strokes**, worked out from the current chord (section 5).

---

## 4. Riffer feature mapping

| Riffer | My RG Pattern Editor |
|---|---|
| Strum Note (down/up/mute, velocity, length) | One stroke (full / muted / slow / top, down / up) |
| Tablature mode, strings as rows | Stroke grid: a row per stroke type, plus String 1–4, Bass II, Bass I. Rare rows (muted top, the "lower" strums) sit under a "more rows" toggle |
| Note properties in the title area | Properties bar: stroke type, start, length, velocity, note number. Click to type, drag or scroll to change |
| Chord track, chord settings, Key | Chord lane with a chord picker, transpose; sends chord notes to RealGuitar |
| Tools 1–7: Select, Strum, Split, Glue, Erase, Draw, Mute | Same, with the same keys |
| Velocity lane, default insert velocity, fix velocity, rounding | Same |
| Loop area (P = loop from selection), play, sync, metronome, tempo, time signature, snap (J), quantize (Q / Alt+Q) | Same. The metronome is optional (the plugin is silent; a click could go to RealGuitar as a muted stroke, or be skipped) |
| Thumbnail / scroll bar, zoom H/G, auto scroll F | Overview bar, same keys |
| History panel, undo/redo | Same (`juce::UndoManager`) |
| Dice (motif composer), humanize, time stretch, quantize swing | Same, adapted to strokes (Dice picks from strum/pick/bass rows) |
| Drag MIDI to host, import/export MIDI | Same. Exported files use the RealGuitar layout, so they also load in RealGuitar's own Pattern Manager |
| Preset window (category, time signature, key, BPM, type, author, rating) | Library browser: Factory / User, filters from the folder names, favorites, "used in this riff" |
| Feedback (hear a note when clicked) | Sends the stroke plus the current chord to RealGuitar while the host is stopped |
| Note display: fret / pitch / velocity | Off · Pitch · Fret · Pitch and fret · Velocity (section 5) |
| **Not carried over** | Free pitch editing, most of the 20 articulations, strum time, velocity gradient, expression and FX lanes, full CC editor (RealGuitar sets the strum speed and builds the chord itself). A small CC lane (sustain, mod wheel, pitch bend) is possible later |

---

## 5. Note names from the current chord

String 1–4 and Bass I/II strokes show the pitch RealGuitar will play for the chord in effect at that point.

- **Chord in effect:** held DAW chord if any, else the chord lane. No chord gives string numbers only.
- **Voicing model** (`Source/model/Voicing.*`, no JUCE GUI): a table based on RealGuitar's factory chords, with RealGuitar's rules copied:
  - Chord position I / II / III / IV / Kbd (highest note ranges from the manual: E3–G#3, G3–B3, A#3–D4, C#4–F4)
  - Drop Bass (Off / On / Kbd / Root), Wide Fingerings, Chord/Bass (X/Y chords)
  - 6-string or 7-string tuning; Steel or Classic variant
  - These are plugin settings that you set to match RealGuitar. They can't be read from RealGuitar.
- **Limit:** user chords made in RealGuitar's Chord Editor can't be detected, so their names are a best guess.
- **Naming:** middle C = C3 (RealGuitar/Cubase); a setting switches to C4. The low E string is E1.
- **Display:** a name is drawn on the note when it's wide enough. Otherwise it shows in the properties bar and on hover.
- **Check sheet:** `docs/VoicingCheck.md` lists about 10 chords to play in RealGuitar Steel and Classic. You compare its fretboard with the plugin's names, and fix the table where they differ.

---

## 6. Architecture (planned)

```
Source/
  PluginProcessor.*        AudioProcessor: APVTS, riff state, playback engine; silent stereo out, MIDI in/out
  PluginEditor.*           Main window: header, toolbar, library panel, editor area; resizable
  Parameters.*             Parameter IDs and layout (IDs never renamed)
  model/StrokeMap.h        The 22 strokes: note number, name, row, colour group (no JUCE GUI)
  model/Riff.*             Strokes, chord lane, key, time signature, length; ValueTree <-> model
  model/PatternFile.*      Read/write RealGuitar pattern .mid (any PPQ, format 0/1, channels kept)
  model/Voicing.*          Chord -> per-string pitches for note names (section 5)
  model/Library.*          Factory + user folders, name parsing for filters, favorites
  engine/PatternPlayer.*   Host sync / own transport, loop, chord pass-through and latch, note-offs, preview
  engine/TripleBuffer.h    Lock-free riff hand-over, message thread -> audio thread (from MyLFO)
  ui/PatLookAndFeel.h      Copy of MyLFO's LfoLookAndFeel (same palette and drawing)
  ui/StrokeGrid.*          The grid, tools, selection, drawing
  ui/VelocityLane.*, ui/ChordLane.*, ui/PropertiesBar.*, ui/LibraryPanel.*, ui/Overview.*
tests/                     juce::UnitTest console app (MyPatEdTests), registered with CTest
```

---

## 7. Phases

| Phase | Content | Done when |
|---|---|---|
| **0. Scaffold** ✅ | Repo, JUCE submodule, CMake presets, look and feel, empty editor in the MyLFO style, processor with MIDI in/out and silent stereo out, Stroke Map table, test project, pluginval | Builds, tests and pluginval pass. You load it in Cubase, Bitwig and Unify and route its MIDI to RealGuitar (it sends a test strum on transport start) |
| **1. Model and files** ✅ | Riff model, read/write pattern `.mid` | Round-trip test over all 1,253 factory files: same strokes, timing and velocities |
| **2. Playback** ✅ | Host sync, own transport, loop, chord pass-through and latch, sample-accurate output, note-offs on stop/loop/bypass, preview | A loaded factory pattern plays into RealGuitar in sync |
| **3. Editor** ✅ | Stroke grid, tools, velocity lane, properties bar, snap/quantize, zoom/overview, undo history, shortcut keys | Patterns can be drawn and edited with mouse and keys |
| **4. Library** ✅ | Browser for Factory / User, filters, ReadMe info, audition, previous/next, favorites, save to the user folder | Any factory pattern is found, auditioned and loaded in a few clicks |
| **5. Chords and note names** ✅ | Chord lane, chord picker, Key/transpose, chord output, voicing model, note display, check sheet | Names match RealGuitar on the check sheet for Steel and Classic |
| **6. Riffer extras** ✅ | Dice, humanize, swing, time stretch, drag MIDI to host, export. Presets: covered by the library (a pattern file is the preset) | — |
| **7. Tab view** ✅ | The pattern shown as tablature: the same strokes, on six strings with the frets of the chord lane's chords (Riffer's piano roll / tablature switch) | The Tab view shows what the Strokes view shows |
| **8. Release** ✅ | HTML manual (`docs/MyPatEd-Manual.html`), release checklist in `TESTING.md` | Release checklist passes |

### Phase 2: playback (2026-11-28)

**Parameters** (automatable, saved with the project; IDs never renamed)

| ID | Values | Default | Notes |
|---|---|---|---|
| `outChannel` | 1–16 | 1 | Every stroke goes out on this channel (section 8, channels) |
| `sync` | Off / On | On | Follow the host's transport. The pattern starts at bar 1 of the song and repeats |
| `loop` | Off / On | On | Off: the pattern plays once (from the song start, or from Play) |
| `latch` | Off / On | Off | Keeps the last chord held after its keys are released, until a new chord starts |
| `speed` | ½× / 1× / 2× | 1× | Half or double time, like RealGuitar's own Tempo box |

`sync`, `loop` and `latch` are Off/On *choices*, not `AudioParameterBool`. A bool keeps an in-between normalised value set by a host but restores it as 0 or 1, which pluginval's randomised state test flags (MyLFO hit the same with Tempo Sync).

**Behaviour** (`engine/PatternPlayer.*`, all covered by unit tests)
- **Timing:** strokes are sample-accurate. A block covers the ticks whose nearest sample is in the block, so a stroke exactly on a block boundary lands once, at the later block's sample 0. Tested at block sizes 1…50,000 and with random block sizes at 44.1 kHz / 97 BPM.
- **Own transport:** the **Play** button plays from the pattern start when the host isn't playing (or Sync is off), at the host tempo, or the pattern's tempo if the host reports none. With Loop off it switches itself off at the end.
- **No hanging notes:** what's sounding is released on stop, on a host jump (locate, cycle), at the loop point, when a new pattern is loaded, when the output channel changes, and on bypass. A stroke already under way at a jump isn't restarted.
- **Doubled strokes** (same note, same moment) are sent once. An overlapping repeat of the same stroke retriggers it and ends with one note-off.
- **Chords:** all incoming MIDI passes through. With Latch on, note-offs in RealGuitar's chord range (E1–B4) are held back until a new chord starts with all keys up. Switching Latch off, or bypass, releases the latched chord.
- **Preview:** clicking a row (label or grid) sends that stroke for ¼ second on the output channel, unless the pattern is playing the same stroke at that moment. RealGuitar needs a chord held to sound it.
- **Pattern state:** the riff is saved in the project (a `RIFF` child of the plugin state). **Load…** in the header opens any `.mid`, starting in the factory library. It stands in for the library browser until phase 4.
- **Window:** read-only view of the pattern (all bars, 16ths when there's room, brightness = velocity), playhead, and a status line: host/own, BPM, bar.beat of the pattern, the chord RealGuitar is holding, and MIDI in/out counts.
- The phase 0 test strum was removed (loading a pattern covers it).

### Phase 3: editor

Split in two steps, so the grid can be tried in a host first.

**3a (2026-11-28): grid, tools, properties, undo, keys** ✅ host-tested in Cubase and Unify 2 (Steel String)
- **Code:** `model/RiffEdit.*` (all edit operations on a riff with a selection; no GUI, unit-tested), `model/TimeFormat.*` (bar.beat.16th and note-value text; tested), `ui/EditContext.h` (working copy, settings, live/commit), `ui/StrokeGrid.*`, `ui/PropertiesBar.*`.
- **Undo:** every edit is one step in the processor's `juce::UndoManager` (whole riff before/after). It survives closing the window; loading a project clears it. Load, New and Save As (which renames the pattern after the file) are undoable too.
- **Header:** New, Load…, Save As… (starts in `Documents\MyPatEd\Patterns`; refuses the factory library).
- **Tool row:** Select / Draw / Erase; snap (off, 1/4…1/32, 1/4T…1/16T); velocity of new strokes; pattern length in bars; time signature; More rows.
- **Properties bar:** stroke type, start (bar.beat.16th, `+ticks` when off the grid), length (1/8, 1/8., 1/8T, n/16 or ticks), velocity. Type, drag up/down (snapped) or use the wheel. With several strokes selected: values of the first, changes apply to all, Start moves them together.
- **Grid mouse:**
  - **Select:** click, Ctrl-click (toggle), Shift-click (add / remove), drag an empty area for a box. Drag to move (snapped, rows keep the group's shape), Alt-drag copies, Shift-drag changes the row only, drag the right edge to resize. Double-click an empty cell draws.
  - **Draw:** click a cell to add a stroke (the length of the last one drawn or resized), drag right to set the length.
  - **Erase:** click or drag over strokes.
  - Clicking a row label, a stroke, or moving a stroke to another row plays it (Riffer's feedback).
  - Click the ruler (or anywhere in the grid) to set where Paste goes (the triangle). Wheel scrolls, Ctrl+wheel zooms at the mouse; scroll bar under the grid.
- **Keys (Riffer's):** 1 Select, 6 Draw, 5 Erase · Delete/Backspace delete, Ctrl+Delete clear all · Ctrl+A/C/X/V/D · Ctrl+Z undo, Ctrl+Shift+Z / Ctrl+Y redo · Up/Down change the row (= stroke type) · Left/Right previous/next stroke on the row · Shift+Left/Right move by the snap value · Ctrl+Up/Down velocity ±1, Ctrl+Shift ±10 · Q quantize note on, Alt+Q note off · J snap on/off · H/G zoom in/out (around the playhead while playing) · Shift+V default velocity · Esc deselect.
- **Window snapshot tool:** `MyPatEdSnapshot <out.png> [pattern.mid] [width height] [right]` renders the window offscreen, to check the layout without a host. Found and fixed: the window always opened at its minimum size (since phase 0), because `setResizeLimits` resized and saved the size before the default was applied.

**3b (2026-11-28): the rest of Riffer's editor** ✅ host-tested in Cubase and Unify 2 (Steel String)
- **Tools 1–7** (Riffer's keys): Select, **Strum** (click and drag up = down strum, down = up strum; Shift muted, Alt slow, Ctrl top strum), **Split** (cut at the grid line; also Ctrl+Alt-click with Select), **Glue** (join with the next stroke on the row), Erase, Draw, **Mute** (toggles the clicked stroke, or all selected when it's one of them).
- **Muted strokes** (`Stroke::muted`): drawn hollow with a slash, not played, kept in the plugin state, and left out of saved `.mid` files (Save As says how many).
- **Velocity lane** under the grid: drag a bar (the other selected strokes follow by the same amount); with Draw, drag across to draw velocities; Shift = steps of 10; wheel = selected ±1 (Shift ±10).
- **Overview** (Riffer's thumbnail, replaces the scroll bar): the whole pattern in small with the visible part as a frame. Drag the frame to scroll, its edges to zoom, click to jump, double-click for the whole pattern.
- **Loop area** (`Riff::loopStart/loopEnd`, saved with the project, not in files): drag in the ruler, P = from the selection, double-click the ruler to clear. The plugin's own **Play** loops it; host sync always plays the whole pattern (the song decides the position).
- **Follow** (F): auto scroll with the playhead. **Feedback** on/off: whether clicking, drawing or moving plays strokes.
- **History ▾** (header): the undo steps as a list; pick one to go back or forward to it.
- **Right-click menu**: undo/redo, cut/copy/duplicate/paste/delete/clear all/select all, mute/unmute selected, deoverlap, fix velocity (to New vel), round velocity to 5/10, quantize note on/off, loop area from selection, clear loop area.
- **Window:** default 1180 × 720, minimum 1000 × 580 (the tool row needs the room). The snapshot tool takes key presses: `MyPatEdSnapshot out.png pattern.mid 1180 720 right shift+right p 7`.

### Phase 4: library (2026-11-28) ✅ host-tested in Cubase and Unify 2

- **Code:** `model/Library.*` (scan, style-name parsing, filters, favorites; no GUI, tested against the real factory library), `ui/LibraryPanel.*`. The library is scanned once per host process (`juce::SharedResourcePointer`), about 60 ms for the factory library, and again with **Rescan** or after Save As.
- **Factory library:** 19 categories, 93 styles, 1,253 patterns. Style folder names give meter, technique (S strum, P pick, B bass and chord), feel (4th, 8th, 16th, 8T, 16T) and tempo range. 4 styles have no meter in the name (e.g. JazzWaltz, BluesShuffle): it's read from their first pattern file.
- **User library:** `Documents\MyPatEd\Patterns`. Files in the root show as "My patterns", first-level folders as categories, deeper folders as styles. Folder names in the factory style are parsed the same way.
- **Panel:** search (pattern, style or category name), filters for meter / technique / feel / tempo (a fixed BPM, or **Host tempo**, which follows the song and keeps only styles made for it), **Favorites** only. Tree: Factory library and User patterns, with counts. Info box: the pattern's style (meter · technique · feel · tempo) and the category's ReadMe.
- **Loading:** click a pattern (or move with Up/Down in the tree) to load it, double-click to load and play it with the own transport (when the host isn't playing). Each load is one undo step, so Ctrl+Z brings back the pattern you were editing.
- **Header:** **<** and **>** step through the patterns the filters show, wrapping around.
- **Favorites:** right-click a pattern → Add to / Remove from favorites (or Show in Explorer). Kept in `Documents\MyPatEd\Favorites.txt` (full paths), shared by all projects.
- **Current pattern file** is saved with the project (`patternFile`), so the tree and the arrows know where you are after reopening.
- **Window:** minimum 1040 × 600 (the library panel is 200–300 px wide).
- **Snapshot tool** runs the message loop for 300 ms before rendering, so the tree's layout is complete.

### Phase 5: chords and note names (2026-11-29)

- **Code:** `model/Chords.*` (chord types, symbols, keyboard notes, guitar voicings, keys; no GUI, tested), chord events in `Riff` (`ChordEvent`), `ui/ChordLane.*` (lane, picker, key, transpose), chord output in `engine/PatternPlayer.*`.
- **Chord types:** the 30 RealGuitar detects (manual, Chord Map p. 54): major, 6, add9, sus4, sus2, 6/9, maj7, maj9, maj7(b5), maj7(#5), m, m6, m(add9), m7, m(maj7), m7(b5), m9, m7(11), 7, 7sus4, 7(b5), 7(#5), 9, 9sus4, 7(b9), 7(#9), 9(b5), 7(add13), dim7, aug. Symbols are typed or picked; common spellings work (Cmin7, C-7, CM7, Cdim, C+, Csus, C69, F#m7b5, D/F#).
- **Chord lane** (above the grid): double-click to add (until the next chord or the bar end, starting from the chord before), double-click a chord (or right-click) for the picker (symbol, root, type, slash bass, Play, Delete), drag to move, drag the right edge to resize, Delete key, right-click: copy to the next bar, transpose one chord. **Key** box and **- / +** transpose all chords; changing the key moves the chords with it.
- **Sent to RealGuitar** while the pattern plays: the root-position chord with its root in E2..D#3 (slash bass below, in E1..D#2; RealGuitar needs its Chord/Bass option for slash chords). A chord change comes before a stroke at the same tick. A chord played into the track (or latched) takes over while held, and the lane chord comes back when it's released. Released on stop, at a jump, on bypass, and on a channel change.
- **Previews** (clicking strokes and row labels, arrow keys) hold the chord the lane has there, so you can audition without playing a chord. The picker's Play plays the chord with a full downstrum.
- **Saved** with the project, and in pattern files as text events (`MyPatEd chord Am7/G 1920`), which RealGuitar ignores.
- **Note names** on String 1–4 and Bass I/II strokes, from a guitar voicing in chord position I (highest note E3..G#3): Bass I on the lowest string that has the bass at fret 0–4, the upper strings searched for the best voicing (all essential notes, every string sounding, top note in E3..G#3, low frets). Open position when the bass is open, or the chord uses two open strings (one for chords of 4+ notes); else a barre at the bass fret. Bass II: the fifth (or the root of a slash chord) on a neighbouring bass string. Matches the standard shapes for C, G, D, A, E, F, Am, Em, Dm, Bm, Cm, G7, C7, D7, A7, E7 (tested).
- **Display** (right-click → Note names): Off, Pitch, Fret (string:fret on the basses), Pitch and fret, Velocity; middle C = C3 (RealGuitar, Cubase) or C4. The properties bar shows what a selected String/Bass stroke plays.
- **Check sheet:** `docs/VoicingCheck.md` (16 chords, Steel and Classic); `MyPatEdTests --print-voicings` prints the plugin's side. Chord position II–IV: phase 7c. Not done: Drop Bass and Wide Fingerings as settings (only if the check sheet shows they're needed).
- **Demo:** `docs/test-patterns/Chord names demo.mid` (C | Am picking, with its chord lane); `MyPatEdTests --write-chord-demo` writes it.

### Phase 6: Riffer extras (2026-11-29) ✅ host-tested in Cubase and Unify 2

- **Code:** `model/MidiTools.*` (humanize, quantize swing, time stretch, Dice; no GUI, tested), `ui/ToolsPanel.*` (Tools panel, Drag MIDI handle), `writePattern (..., includeChordNotes)`.
- **Tools ▾** (header) opens a panel; every action is one undo step.
  - **Dice:** new strokes for one bar (at the playhead while playing, else where you last clicked), replacing that bar. Styles: Strum (full down/up by the grid, now and then muted), Pick (Bass I on 1, alternating basses on 1 and 3, random strings between), Bass & chord (basses on 1 and 3, strums between), Funk (16ths, mostly muted, full accents). Density = strokes per 4/4 bar (same density per beat in other meters); 8ths, or 16ths for dense bars and Funk. The downbeat is always played, beats are three times as likely as off-beats. Velocity: New vel ± the range, +8 on beats. Press again for another idea.
  - **Humanize:** timing ± % of a 1/16, velocity ±; the selected strokes, or all.
  - **Quantize swing:** 1/8 or 1/16 grid, 0 = straight … 100 = triplet feel (every second line a third of a step later); selected or all; lengths kept.
  - **Time stretch ×2 / ×½:** strokes, chords, loop area; the length is rounded up to whole bars.
  - **Export MIDI…:** a .mid copy anywhere (the pattern keeps its name). **Include the chord lane as notes:** the chords are written as keyboard notes too (before the strokes at the same tick), so the file drives RealGuitar on its own from a DAW track (also for Drag MIDI).
- **⇲ Drag MIDI** (header): drag the pattern onto a DAW track. The file goes to `%TEMP%\MyPatEd\<name>.mid`. With chords included, put the clip on a RealGuitar track, not on this plugin's track (the plugin would send the chords a second time).
- **Presets:** not a separate format. A pattern file is the preset (strokes, chord lane, key, tempo), and the library browses them.
- **Header** fits the pattern name between the title and the buttons (checked at 1040 and 1180 px). The snapshot tool also writes `<out>-tools.png` with the Tools panel.

### Phase 7: Tab view (2026-11-29)

**Changed after the first try:** 7a first built a separate melody lane for a second RealGuitar (MIDI Guitar mode, channel per string, DAW channel filters). That wasn't the idea: the Tab view is **the same pattern presented as tablature**, like Riffer's piano roll / tablature switch. The melody lane was taken out again before it was committed (a copy of that work is not in the repo). There is one output and one RealGuitar, as before. 7b (techniques for the melody lane) is dropped with it.

- **What it shows** (`model/TabLayout.*`, tested): each stroke on the strings it plays with the chord lane's chord there, using the phase 5 voicing (checked against RealGuitar):
  - String 1–4: that string, the voicing's fret. Bass I / Bass II: the bass string and fret of the voicing (C: string 5 fret 3 and string 6 fret 3).
  - Full, muted and slow strums: the whole chord in a column (from the Bass I string up), with the pick sign (down ⊓ / up V); muted strums as **x**, slow strums with **~**.
  - Top strums: only the top 3–4 strings (the bass strings left out).
  - "Semitones lower" slide strums: the chord's frets 1–3 lower.
  - No chord at a stroke: its strings with a dot instead of a fret (a hint says the chord lane is empty).
- **Tab view** (`ui/TabView.*`): the **Strokes ▾ / Tab** switch below the Key box (or **T**, where the host lets the key through). It shares the selection, zoom, scroll, chord lane, velocity lane, overview, properties bar, keys and right-click menu with the Strokes view. Click selects and plays a stroke, Ctrl/Shift add, drag a box, drag to move in time, Erase deletes. Drawing new strokes is in the Strokes view (a string in the tab isn't one fixed stroke: Bass I is on string 5 for C, string 6 for G).
- **Played MIDI goes out on the strokes' channel** (found while testing 7a): chords and other MIDI played into the plugin's track are sent on the output channel (Ch).
- **Demo:** `docs/test-patterns/Strum demo.mid` (G | D with bass, full, muted, top, slow and slide strums); `MyPatEdTests --write-strum-demo` writes it. `Chord names demo.mid` shows picking.

### Phase 7c: chord position (2026-11-29)

RealGuitar's **Chord position** (I, II, III, IV) plays the chord higher up the neck. The plugin can set it (RealGuitar's fifth choice, Kbd, is left out on purpose: not needed):

- **Pattern position:** the **Pos** box in the second row (Pos I default). Saved in the pattern (`MyPatEd chord position N` text event, only when it isn't I) and in the plugin state.
- **Per chord:** the chord picker's position box: **Pattern pos.** (default: the pattern's), or I–IV. The chord lane shows it after the name, e.g. `C  (III)`. Saved in the chord's text event (`MyPatEd chord <sym> <len> <pos>`).
- **Sent as CC 111** on the strokes' channel, just before a chord and before a preview, only when it changes: I = 8, II = 32, III = 64, IV = 96 (RealGuitar: 0–15 I, 16–47 II, 48–79 III, 80–111 IV). RealGuitar needs **MIDI CC Automation** switched on in its Setup panel.
- **Note names and the Tab view follow the position** (`guitarVoicing (chord, position)`). Position I is the checked voicing. II–IV are a search: the chord shape up the neck whose highest note lies in RealGuitar's range for that position (I E3–G#3, II G3–B3, III A#3–D4, IV C#4–F4), bass on string 6/5 preferred. Check sheet: `docs/VoicingCheck.md`, section Chord positions II–IV.

### Phase 7d: scale awareness (2026-11-30)

Uses the pattern's key (the Key box at the top of the chord lane, saved as the file's key signature). The strokes themselves can't follow a scale (RealGuitar picks each string from the chord), so this is about the chords:

- **Key and scale** (changed after the first host test, at the user's request): the Key box at the top left of the chord lane has a submenu per tonic with 9 scales: major, natural / harmonic / melodic minor, Dorian, Phrygian, Lydian, Mixolydian, Locrian. It shows a short name (`C`, `Am`, `Am harm`, `D dor`); the status row shows the full one (**Key: A harmonic minor**), and the menu ticks the current tonic and scale. A new tonic transposes the chords as before; a new scale alone moves nothing. The transpose −/+ buttons moved to the chord lane's right-click menu ("Transpose all chords up / down a semitone") to make room.
- **Stored as** `keyTonic` + `keyScale` in the riff (`keyIndex = scale × 12 + tonic`, so 0–23 are the old major / minor keys). The file's key signature stays (modes use their parent major's: D Dorian = no sharps); scales a key signature can't say are kept in a `MyPatEd key N` text event. Old patterns and plugin states load as before (major or natural minor).
- **The scale's chords in the chord picker:** a row of buttons above the symbol field, one click sets the chord. The triad on each degree (a diminished one as m7b5, or dim7 when that is in the scale; augmented as aug), plus V7 when V is major and its seventh is in the scale. C major: C Dm Em F G Am Bm7b5 G7. A natural minor: Am Bm7b5 C Dm Em F G. A harmonic minor: Am Bdim7 Caug Dm E F G#dim7 E7. D Dorian: Dm Em F G Am Bm7b5 C. The tooltip shows the degree. No key: no row.
- **Chord lane:** the degree after each name, dimmed (I, vi, V7, iiø, vii°7, bVII, I/E …). Degrees are numbered from the major scale on the tonic, as usual for modes and pop: in A natural minor C is bIII, G is bVII. Chords with a note outside the scale get an amber frame and degree (E7 is amber in A natural minor, not in A harmonic minor). Chromatic chords are spelled from their degree: bVII in C is Bb, not A#.
- **Model** (`Chords.h`: `scaleSteps`, `keyChords`, `chordDegree`, `chordInKey`, `keyName`, `keyFullName`), unit-tested for all 108 keys. **Demo:** `docs/test-patterns/Key demo.mid` (C major: C | Am | F G7 | Bb); `MyPatEdTests --write-key-demo <file> [keyIndex]` writes it (e.g. 33 = A harmonic minor).
- **Later, if needed:** keep the degrees when the key changes (C major → A minor), Dice for chord progressions.

### Phase 7g: RealGuitar user chord banks (2026-11-30)

RealGuitar plays its own fingering for every chord it gets, and with a **User Chord bank** selected in RealGuitar (its Chord Editor) that is the user's fingering. Playback already followed it; now the note names and the Tab view can too.

- **Read-only** from RealGuitar's file `%APPDATA%\MusicLab\RealGuitar[Steel]\6\UserChords.kgl` (undocumented binary; format in `model/UserChords.h`: banks with name and chords; per chord root, RealGuitar type number, bass, position 1–4 and the fret of each string). Editing and saving chords stays in RealGuitar.
- **Choosing the bank:** chord lane right-click → **RealGuitar user chord bank** → None, or a bank of RealGuitar Classic or Steel String (RealGuitar's default bank is marked). It should be the bank selected in RealGuitar: the plugin can't see that, and RealGuitar has no MIDI command to switch banks. **Read the banks again** after editing chords in RealGuitar. Saved with the plugin state (not in patterns).
- **What follows:** a chord with a user fingering in the bank for its position is marked `*` in the chord lane (as RealGuitar's Info bar does). Its note names and Tab view frets use that fingering: Bass I = its lowest string (as RealGuitar's manual says), Bass II = the next string up (a guess, to be checked). Other chords keep the plugin's own voicing.
- **Chord picker:** a list of the bank's chords (name, position, shape); one click sets the chord and its position (Pattern pos. when it is the pattern's).
- **Chord types:** RealGuitar numbers its types its own way (0 major, 1 6, 2 7 … 36 m … 69 sus2). All 30 were found with two test banks (`docs/UserChordTypes.md`); an unknown number is still recognised from the fingering when it fits exactly one type.

### Phase 7h: chords stay, simpler bank choice (2026-12-01)

- **A changed chord reaches RealGuitar at once:** while playing, the chord lane's chord is sent again when it is edited in place (other notes) or gets another position (RealGuitar builds a chord when its keys go down). Before, the old chord was held until the next chord in the lane, or a stop and start.
- **Loading a pattern keeps the chord lane** with its key, scale and Pos (`edit::keepChordLane`). A pattern shorter than the chords is repeated to cover them (a 1-bar pattern under 4 bars of chords plays 4 times; the message says so). A pattern's own chords and key count only when the lane is empty and there is no key, so saved patterns still open with their chords in a fresh plugin.
- **The chord picker chooses the bank:** a row with the RealGuitar bank (No user chord bank, or a Classic / Steel String bank) and that bank's chords next to it. The banks are read again each time the picker opens, so edits in RealGuitar show up without "Read the banks again". The right-click menu keeps the bank choice too.

---

### Phase 8: release (2026-12-01) ✅ release checklist passed in Cubase and Unify 2

- **User manual:** `docs/MyPatEd-Manual.html`, one page in the plugin's colours (MyLFO's manual style, light and dark, prints cleanly), with screenshots in `docs/manual/` made by the snapshot tool (`main.png`: Chord names demo; `tab.png`: Key demo with `t`; `chord-picker.png`: Key demo with `picker`; `tools.png`). Sections: what it does, installation, RealGuitar setup (Strum Silent in Steel Multi mode, Track in Classic, MIDI CC Automation, Chord/Bass), the window, playing, library, editing, chords, key and scale, chord position, note names and Tab view, user chords, tools, saving, shortcuts, Stroke Map, troubleshooting.
- **Release checklist:** `TESTING.md`, section Phase 8. A short pass through everything in one host session, on the release build.
- **Not done (open questions):** Bitwig untested; no installer (copy the .vst3 folder, as with MyLFO).

---

### Phase 9: chord bank editor (2026-12-01)

RealGuitar's own Chord Editor is awkward to use, so the plugin gets its own editor for the user chord banks. It writes RealGuitar's `UserChords.kgl`.

- **Writing the file** (`writeUserChords`, `saveUserChords` in `model/UserChords.*`): the same format as read. The user's real file writes back byte for byte (unit test, on every run where the file exists). Saving copies the old file to `Documents\MyPatEd\UserChord backups\UserChords <date time>.kgl` first, writes `UserChords.kgl.new`, reads it back and compares, then swaps it in; on any error the old file stays. A file that exists but can't be read is never overwritten. Bank names are one byte per character (Windows Latin-1), as RealGuitar writes them.
- **Chord Map rules** (`model/ChordRules.*`, unit-tested): a fingering is valid when it has the root and every degree of the type except a set the Chord Map lets RealGuitar omit (major: V or III; maj7: V or V+III; 7: V or III+V; m7(b5): III; m7(11): VII or V; dim7: III, VII or both; most others: V), no foreign notes, and a slash chord's bass as its lowest note. Remarks (not errors): which degrees are left out, an inversion (the lowest note becomes Bass I), a top note outside the position's usual range, a stretch over 5+ frets. And what the notes form ("The notes form: D/A").
- **Text import** (`parseChordList`): `<chord> [pos<N>|<N>] <shape>` per line, shape string 6 first (`x32010`, `x 12 11 9 10 x`, `x(10)9787`), `#` comments at a line start or after a space. For chord charts as images or PDFs: Claude reads them in chat and writes this text.
- **Window** (`ui/ChordBankEditor.*`): opened from the chord picker's **Edit...** button or the chord lane's right-click menu (RealGuitar user chord bank → Edit the banks...). Left: edition (Classic / Steel String) and banks (New, Rename, Delete, Default). Middle: the bank's chords with ✓ / ⚠. Right: root, type, bass, position, a fretboard (click a fret; click again to mute; the nut column for open / muted), the shape as text, the checks; **Put in bank** adds or replaces (same chord and position); **Play** plays RealGuitar's current fingering. Bottom: **Reload**, **Save to RealGuitar** (an amber dot while unsaved). Closing with unsaved changes asks first.
- **Fretboard marks (2026-12-01):** each finger shows its degree in the chord (`degreeLabel`: R, b3, 3, 5, b7, 9, #9, bb7 …) in teal, or its note name in red when it isn't in the chord; the lowest played string (Bass I) has a ring; the note name stands under the degree inside the dot (made larger after the first look: the small labels were hard to read). Hints for the chord's notes not under a finger: amber filled dots (degree and note name) for notes still needed, green rings (degree and note name) for notes that may be left out but aren't played (e.g. the 5th; added at the user's request), grey rings (degree and note name) for notes already played on another string; amber dots for the notes the check says are still needed (`FingeringCheck::missingRequired`: the root, degrees the Chord Map doesn't let RealGuitar omit, a slash bass).
- **Undo / redo** in the editor: Ctrl+Z, Ctrl+Shift+Z / Ctrl+Y and Undo / Redo buttons. Every edit (fretboard, shape, chord boxes, New chord, Put in bank, Delete, Import, bank New / Rename / Delete / Default) saves the banks, the selection and the chord being edited first (up to 200 steps). Choosing another chord isn't a step; undo goes back to where the edit was. Undoing back to what was read or last saved clears the unsaved mark. Loading another edition or Reload clears the history.
- **RealGuitar and the saved file (host test 2026-12-01):** RealGuitar uses the saved chords at once, no restart. If RealGuitar's own Chord Editor is open on the same bank, it keeps its old copy and, when the bank is switched or the editor closed, asks whether to save: **No** keeps the plugin's changes, Yes writes the old chords back. The status line after saving, the Save tooltip and the manual say so.

---

### Phase 10: chord shape over the pattern (2026-12-02)

At the user's sketch: the chord's fingering superimposed on the String / Bass rows of the Strokes view.

- **Shape** button in the tool row (and right-click → Show the chord shape). The tool row was tightened to make room (tool buttons 49 px, snap 82, New vel 94, Follow 80, Feedback 96); checked at 1040 and 1180 px.
- **What it draws** (`StrokeGrid::paintShape`): a small fretboard over the String 1–4, Bass II and Bass I rows. Each string lies on the row of the stroke that plays it: String 1–4 on strings 1–4, Bass II and Bass I on the strings of the voicing's basses (C: Bass I = C on string 5, Bass II = G on string 6). Fingers only (no hints): teal dots with degree and note name and their fret number beside them, open strings as rings at the left, muted strings as x, Bass I ringed. After the first host test (at the user's request): more transparent, no chord name and no fret grid; the dots keep their places along the neck (from the nut when the shape lies within fret 5, else from its lowest fret).
- **Which chord:** the chord lane's **selected chord** (shared as `EditContext::selectedChord`). While playing, the editor's timer selects the chord at the playhead, so the lane's highlight and the shape follow the transport; stopped, a click in the lane selects one. No chord selected: no shape. The fingering is the one the note names use (the user chord bank's, else the plugin's own voicing, in the chord's position).
- **Where:** left-aligned with the selected chord's start (kept inside the grid). Clicks go through it to the strokes (no dragging; changed after the second host test, at the user's request, from following the mouse / selected stroke and a drag offset).
- The snapshot tool takes `shape`.

---

### Phase 10b: RealStrat user chords (2026-12-04)

RealStrat (MusicLab's Stratocaster, installed next to RealGuitar) uses the same Stroke Map (notes 1–22), the same chord positions I–IV with the same CC 111 values, the same factory pattern library, and the same user chord file: `%APPDATA%\MusicLab\RealStrat\6\UserChords.kgl`, same format, same type numbers (checked with the user's RealStrat file: it reads and writes back byte for byte). So the only change is a third **edition** for the user chord banks:

- `numEditions = 3`, `editionName` / `editionPrefix` / `editionOfBankId`, `userChordFile (edition)` in `model/UserChords.*`; bank ids `classic:`, `steel:`, `strat:`.
- The chord picker's bank box and the chord lane menu list RealStrat's banks under their own heading; the chord bank editor has RealStrat in its instrument box, and its Save button says "Save to RealStrat" there.
- **Copy bank to...** (chord bank editor, user's choice of "copy a bank" with "merge"): copies the selected bank, as the editor shows it, to another instrument or to all others (`mergeBank`, tested): a bank with the same name there gets the chords merged in (added, or replacing the one for the same chord and position; the target's other chords stay), else it is added. The target's file is saved at once with `saveUserChords` (backup first; an unreadable file is left alone).

---

## 8. Open questions


- Whether the metronome is worth having in a silent plugin.
- Bitwig hasn't been tested yet (not available on 2026-11-26).

### Answered
- **Phase 0 host test (2026-11-26):** routing, test strum, no hanging notes, MIDI pass-through and state saving all OK in Cubase and Unify 2 (see `TESTING.md`).
- **Steel String** plays Stroke Map notes from MIDI in both Solo and Multi mode, with no extra setting.
- **Classic** needs Pattern mode with **Track** pressed. The manual and the phase 8 user manual should say so.
- **Steel String, Multi mode (2026-11-29):** the chord keys themselves sound unless Layout → **Strum** is **Silent** (Bass plays the root on every chord press, Chord strums it). This affects the chord lane, previews and chords on the track. With Silent only the strokes sound (confirmed). It goes in the user manual's RealGuitar setup section, and the chord lane's tooltip says it.
- **Phase 2 host test (2026-11-28):** all 12 playback checks passed in Cubase and Unify 2, Steel String and Classic (see `TESTING.md`).
- **MIDI channels in RealGuitar (2026-11-29):** the only channel-dependent feature in the RealGuitar 6 manual is MIDI Guitar mode (Classic, Solo mode): channels 1–6 = strings 1–6. Stroke Map patterns don't depend on the channel (tested), so the channels 2–4 in factory files have no effect. Useful for phase 7.
- **Channels 2–4 in patterns (2026-11-26):** Steel String and Classic both play strokes on channels 1–4 (`docs/test-patterns/Channel test 1-4.mid`).
  **Decision for phase 2:** playback sends every stroke on the plugin's output channel, so RealGuitar can listen on one channel. The file's channels stay in the riff and are written back on save and export. Strokes that end up identical on one channel (same note, same time) are sent once, so no note-on/note-off pair gets mixed up.
