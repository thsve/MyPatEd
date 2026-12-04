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

## Phase 3a: editing

Steel String is enough for these (editing doesn't depend on the RealGuitar edition). Some hosts take keys for themselves: click in the grid first so the plugin has the keyboard. Note any key that does nothing.

1. **Window:** it opens at 1100 × 680 the first time (not at the minimum size). Resize it; reopen: the size comes back.
2. **Draw:** press 6 (or click Draw). Click cells: strokes appear and you hear them (hold a chord). Drag right while drawing: the length follows the snap. Double-click an empty cell with Select: draws too.
3. **Select and move:** press 1. Click a stroke: it's outlined and the properties bar shows it. Drag it: it moves on the grid and to other rows. Alt-drag copies it. Shift-drag changes only the row. Drag a box around several strokes and move them together.
4. **Resize:** drag a stroke's right edge.
5. **Erase:** press 5, click and drag over strokes.
6. **Properties bar:** with a stroke selected, change the stroke type, type a start (e.g. `2.3.1`), a length (`1/8.`, `1/8T`, `3/16`), a velocity. Drag the boxes up/down.
7. **Undo:** Ctrl+Z steps back through the edits, Ctrl+Shift+Z (or Ctrl+Y) forward. Close and reopen the window: undo still works.
8. **Keys:** Delete, Ctrl+A, Ctrl+C / Ctrl+V (pastes at the triangle in the ruler), Ctrl+D, arrows (Up/Down row, Left/Right next stroke, Shift+Left/Right move), Ctrl+Up/Down velocity, Q / Alt+Q, J, H / G zoom, Esc.
9. **Zoom and scroll:** Ctrl+wheel zooms at the mouse, the wheel and the scroll bar scroll.
10. **Pattern:** change the number of bars and the time signature. New starts an empty pattern (Ctrl+Z brings the old one back).
11. **Save As:** saves to `Documents\MyPatEd\Patterns`, and the pattern takes the file's name. Load the saved file in **RealGuitar's own Pattern Manager** (or onto a MIDI track): it plays the same.
12. **While playing:** edit while the host plays: the playback follows the edits, no hanging notes.
13. **Saved with the project:** save and reopen the project: the edited pattern comes back.

**Result 2026-11-28:** all checks passed in Cubase and Unify 2 with Steel String. All keys work.

| Check | Cubase | Unify 2 |
|---|---|---|
| 1 Window size | OK | OK |
| 2 Draw | OK | OK |
| 3 Select and move (incl. Alt / Shift drag, box) | OK | OK |
| 4 Resize | OK | OK |
| 5 Erase | OK | OK |
| 6 Properties bar | OK | OK |
| 7 Undo / redo | OK | OK |
| 8 Keys (note any that don't work) | OK | OK |
| 9 Zoom and scroll | OK | OK |
| 10 Bars, time signature, New | OK | OK |
| 11 Save As, plays in RealGuitar | OK | OK |
| 12 Editing while playing | OK | OK |
| 13 Saved with the project | OK | OK |

## Phase 3b: the rest of the editor

Steel String is enough. The window is now 1180 × 720 at first (minimum 1000 × 580).

1. **Strum (2):** click and drag up: a full down strum; drag down: a full up strum. With Shift: muted, Alt: slow, Ctrl: top strum. You hear it while dragging.
2. **Split (3):** click a long stroke: it's cut in two at the grid line. With Select, Ctrl+Alt-click does the same.
3. **Glue (4):** click a stroke: it joins the next stroke on its row.
4. **Mute (7):** click a stroke: it turns hollow with a slash and doesn't play; click again to unmute. Select several and click one of them: all toggle. Save As: the muted ones aren't in the file (the message says how many).
5. **Velocity lane:** drag a bar up/down; select several and drag one: all move together. With Draw (6), drag across the lane: velocities follow the mouse. Shift: steps of 10. Wheel over the lane: selected ±1.
6. **Overview:** drag the frame to scroll, drag its edges to zoom, click to jump, double-click to see everything.
7. **Loop area:** drag in the ruler, or select strokes and press P. Press **Play** (host stopped): only the loop area plays, repeating. Double-click the ruler: cleared. With the host playing (Sync on), the whole pattern plays.
8. **Follow (F):** zoom in, play: the view follows the playhead.
9. **Feedback:** off: clicking and drawing are silent; on: they play.
10. **History ▾:** shows the steps; pick an older one: the pattern goes back to it; pick a "↻" one: forward again.
11. **Right-click menu:** try Deoverlap, Fix velocity, Round velocity to 10, Quantize, Mute/Unmute selected, Loop area from selection.
12. **Keys 2, 3, 4, 7, P, F** work (note any the host takes).
13. **Saved with the project:** muted strokes and the loop area come back.

**Result 2026-11-28:** all checks passed in Cubase and Unify 2 with Steel String.

| Check | Cubase | Unify 2 |
|---|---|---|
| 1 Strum | OK | OK |
| 2 Split | OK | OK |
| 3 Glue | OK | OK |
| 4 Mute (incl. Save As) | OK | OK |
| 5 Velocity lane | OK | OK |
| 6 Overview | OK | OK |
| 7 Loop area | OK | OK |
| 8 Follow | OK | OK |
| 9 Feedback on/off | OK | OK |
| 10 History | OK | OK |
| 11 Right-click menu | OK | OK |
| 12 Keys 2, 3, 4, 7, P, F | OK | OK |
| 13 Saved with the project | OK | OK |

## Phase 4: library

Steel String is enough. Saved patterns from earlier tests show under User patterns.

1. **Tree:** Factory library opens with its 19 categories; open a category and a style; the counts match. User patterns shows your saved files.
2. **Load:** click a pattern: it loads, its name is in the header, and the info box shows its style and the category notes. Up/Down in the tree load the next ones. Ctrl+Z brings back the pattern before.
3. **Audition:** with the host stopped and a chord held (or latched), double-click a pattern: it loads and plays (Play lights up).
4. **< and >** in the header step through the list (also across styles and categories) and wrap around.
5. **Search:** type e.g. `funk` or `waltz`: only matching patterns stay, with everything opened.
6. **Filters:** meter 3/4, technique Pick, feel 16th, a tempo; combinations; back to Any. Set **Host tempo** and change the song tempo: the list follows.
7. **Favorites:** right-click a pattern → Add to favorites (★). Turn on ★ Favorites: only favorites show. Close and reopen the plugin (or another project): they're still there.
8. **Save As** a new pattern: it appears under User patterns, selected.
9. **Rescan:** copy a .mid into `Documents\MyPatEd\Patterns` in Explorer (Folder opens it), press Rescan: it appears.
10. **Reopen the project:** the loaded pattern is selected in the tree, and < > continue from it.

**Result 2026-11-28:** all checks passed in Cubase and Unify 2 with Steel String.

| Check | Cubase | Unify 2 |
|---|---|---|
| 1 Tree and counts | OK | OK |
| 2 Load (click, Up/Down, undo) | OK | OK |
| 3 Audition (double-click) | OK | OK |
| 4 < and > | OK | OK |
| 5 Search | OK | OK |
| 6 Filters, Host tempo | OK | OK |
| 7 Favorites (kept) | OK | OK |
| 8 Save As shows in User patterns | OK | OK |
| 9 Folder and Rescan | OK | OK |
| 10 Reopen the project | OK | OK |

## Phase 5: chords and note names

1. **Demo:** Load `docs/test-patterns/Chord names demo.mid`. The chord lane shows C | Am and the strokes show C2 G2 C3 E3 G1 E2 C3 E3 | A1 A2 C3 E3 E1 E2 C3 E3.
2. **Chord lane plays:** without playing a chord yourself, start the host (or Play): RealGuitar plays the pattern with C, then Am. The status line shows the chord.
3. **Takes over:** while it plays, hold a chord on the track (e.g. G): RealGuitar plays G; release it: back to the lane's chord. With Latch on, the played chord stays until the next one.
4. **Add and edit:** New, double-click the chord lane: a chord appears and the picker opens. Type `Am7/G` and Enter; pick root, type, bass; Play; Delete. Drag a chord, drag its right edge, Delete key, right-click: Copy to the next bar, Transpose.
5. **Key and transpose:** set the Key to G: chords move with it. - / + transpose all chords. Ctrl+Z undoes each step.
6. **Previews with the chord:** transport stopped, no chord held: click strokes and row labels: RealGuitar sounds them with the lane's chord.
7. **Note names:** right-click the grid → Note names: Pitch, Fret, Pitch and fret, Velocity, Off; Middle C = C4 and back. Select a String or Bass stroke: the properties bar says what it plays.
8. **Save As and reload:** the chord lane comes back from the file. Load the saved file in RealGuitar's own Pattern Manager: it still plays (the chords are text events it ignores).
9. **No hanging chord notes:** stop, jump, bypass, change the output channel while a lane chord sounds.
10. **Check sheet:** fill in `docs/VoicingCheck.md` (Steel String and Classic). Tell me the differences, or send the file.

**Result 2026-11-29:** checks 1–10 OK.

**Found:** in Steel String **Multi mode, Bass'n'Pick**, clicking the String 4 row (with the lane chord C) played C (string 5, fret 3) *and* E (string 4, fret 2). The chord keys themselves sound: with Multi mode's Strum setup on **Bass**, RealGuitar plays the root (Bass I) whenever a chord is pressed; on **Chord** it strums it. Only **Silent** makes the chord keys "just define the chords" (manual p. 26). **Confirmed:** with Multi mode → Layout → Strum: **Silent**, clicking String 4 plays only E. Use Silent whenever the plugin plays into Steel String's Multi mode.

| Check | Cubase | Unify 2 |
|---|---|---|
| 1 Demo pattern and names | OK | OK |
| 2 Chord lane plays | OK | OK |
| 3 Played chord takes over (and Latch) | OK | OK |
| 4 Add and edit chords | OK | OK |
| 5 Key and transpose | OK | OK |
| 6 Previews with the chord | OK | OK |
| 7 Note name options | OK | OK |
| 8 Save As and reload, RealGuitar Pattern Manager | OK | OK |
| 9 No hanging chord notes | OK | OK |
| 10 Check sheet (Steel, Classic) | OK | OK |

## Phase 6: Riffer extras

Steel String is enough (Multi mode with Strum: Silent, or Solo).

1. **Dice:** New pattern, add a chord (e.g. Am). Tools ▾ → Dice: Strum, Density 8 → **Dice bar 1**: new strokes in bar 1. Press again: another idea. Try Pick, Bass & chord, Funk and other densities. Click in bar 2 and Dice: only bar 2 changes. Ctrl+Z steps back.
2. **Dice while playing:** with Play on, Dice writes the bar under the playhead.
3. **Humanize:** select some strokes → Humanize: they move a little and change velocity (velocity lane). With nothing selected: all strokes.
4. **Swing:** a straight 8th strum → Swing 100, 1/8 → Quantize swing: the off-beats move to a triplet feel; Swing 0 → straight again.
5. **Time stretch:** ×2: twice as long (2 bars become 4); ×½: back. Chords and the loop area follow.
6. **Export MIDI…:** saves a .mid where you choose. Without chords: it loads in RealGuitar's Pattern Manager. With chords: on a MIDI track to RealGuitar (no chord held), it plays with the chords on its own.
7. **Drag MIDI:** drag the handle onto an empty MIDI track in Cubase (and Unify, if it takes MIDI drops): a clip with the pattern appears. With chords included, the clip plays RealGuitar on its own.
8. **Undo:** each tool action is one step in History.

**Result 2026-11-29:** all checks passed in Cubase and Unify 2.

| Check | Cubase | Unify 2 |
|---|---|---|
| 1 Dice (styles, density, bar) | OK | OK |
| 2 Dice while playing | OK | OK |
| 3 Humanize | OK | OK |
| 4 Swing | OK | OK |
| 5 Time stretch | OK | OK |
| 6 Export MIDI (with and without chords) | OK | OK |
| 7 Drag MIDI to a track | OK | OK |
| 8 Undo | OK | OK |

## Phase 7: Tab view

Back to the normal setup: one My RG Pattern Editor, one RealGuitar (no second RealGuitar, no channel filters).

1. **Picking:** Load `docs/test-patterns/Chord names demo.mid` and choose **Tab** in the box below Key. Bar 1 (C): 3 on string 5, 0 G, 1 B, 0 e, 3 on string 6, 2 D, 1 B, 0 e. Bar 2 (Am): 0 A, 2 G, 1 B, 0 e, 0 low E, 2 D, 1 B, 0 e.
2. **Strums:** Load `docs/test-patterns/Strum demo.mid`, Tab view. G: full strums 3-0-0-0-2-3 with down/up signs, the muted strum as x, top strums on strings 1–4 only. D: 2-3-2-0, the slow strum (blue, ~), the slide strum 2 frets lower.
3. **Same pattern:** switch between Strokes and Tab while it plays: the same strokes, the playhead in both. Change a chord in the chord lane: the frets in the Tab view follow.
4. **In the Tab view:** click a stroke (it plays and shows in the properties bar), Ctrl-click, drag a box, drag to move in time, Erase, Delete, Ctrl+Z, the right-click menu, zoom and scroll.
5. **Without chords:** a factory pattern without chords shows the strokes on their strings with dots, and the hint.
6. **Played chords:** hold a chord on the plugin's track while it plays: RealGuitar plays it (on the strokes' channel, also with Ch other than 1).
7. Compare a few frets with RealGuitar's fretboard while it plays.

**Result 2026-11-29:** all checks passed.

| Check | Cubase | Unify 2 |
|---|---|---|
| 1 Picking in the Tab view | OK | OK |
| 2 Strums in the Tab view | OK | OK |
| 3 Same pattern, chords followed | OK | OK |
| 4 Editing in the Tab view | OK | OK |
| 5 Without chords | OK | OK |
| 6 Played chords on another Ch | OK | OK |
| 7 Frets match RealGuitar | OK | OK |

## Phase 7c: chord position

Normal setup (one My RG Pattern Editor, one RealGuitar). First, in RealGuitar's **Setup** panel, switch **MIDI CC Automation** on.

1. **Pattern position:** New, add a C chord in the chord lane, a few strokes. Set **Pos** (second row, right) to III and play: RealGuitar's Chord position display shows III and the chord sounds higher. Back to I: it follows.
2. **Preview:** transport stopped, change Pos to II and click a row label (e.g. Full ↓): RealGuitar switches to II before the stroke plays.
3. **Per chord:** two chords (C | G). Click the G chord, set its position box to IV. The lane shows `G  (IV)`. Play: RealGuitar switches between the pattern's position and IV at each chord. Its **Play** button plays G in IV.
4. **Names and Tab view:** with Pos III, click a String 1 stroke on C: the properties bar names the note of position III (C4, string 1 fret 8). The Tab view shows the higher frets.
5. **Save and load:** Save As, then load it again: Pos and the chord's own position come back. Also after reopening the Cubase project.
6. **Undo:** a Pos change is one step in History.
7. **Check sheet:** fill in a few chords in `docs/VoicingCheck.md`, section Chord positions II–IV (Steel String).

**Result 2026-11-29:** all checks passed. Kbd was then taken out (not needed).

| Check | Cubase | Unify 2 |
|---|---|---|
| 1 Pattern position | OK | OK |
| 2 Preview sets the position | OK | OK |
| 3 Per chord | OK | OK |
| 4 Names and Tab view | OK | OK |
| 5 Save and load | OK | OK |
| 6 Undo | OK | OK |
| 7 Check sheet | OK | OK |

## Phase 7d: scale awareness

Normal setup. Transport stopped unless a step says otherwise.

1. **Degrees:** load `docs/test-patterns/Key demo.mid`. The Key box shows C. The chord lane reads `C I`, `Am vi`, `F IV`, `G7 V7`, `Bb bVII`. Bb has an amber frame (outside C major), the others don't.
2. **Key chords in the picker:** double-click the Am chord. A row above the symbol field: C Dm Em F G Am Bm7b5 G7, with Am lit. Hover a button: its degree (e.g. "ii in C"). Click Dm: the chord becomes Dm (`Dm ii` in the lane) and Play plays it.
3. **Minor key:** set Key to Am. The chords are transposed from C to A (as before: A, F#m, D, E7, G), the degrees follow the new key: A, F#m and D are amber, because they don't fit A minor (keeping the degrees when the key changes is a possible later step). Open the picker: Am Bm7b5 C Dm Em E F G. Pick E: no amber frame (harmonic minor).
4. **No key:** New pattern (Key shows "Key"): no degrees, no amber, and the picker has no key row.
5. **Flat keys:** Key Eb: the picker row shows Eb Fm Gm Ab Bb Cm Dm7b5 Bb7.
6. **Undo:** a chord set with a key button is one step in History.
7. **Playback:** play the Key demo in Cubase/Unify: RealGuitar plays the chords as before (nothing changed in what's sent).

**Result 2026-11-30:** all checks passed. Then changed at the user's request: a scale is picked with the key (phase 7e below).

## Phase 7e: scales

The Key box (top left of the chord lane) now has a submenu per tonic with 9 scales. The − / + buttons next to it moved to the chord lane's right-click menu.

1. **Pick a scale:** load `docs/test-patterns/Key demo.mid`. Key box → **A** → **A natural minor**. The box shows `Am`, the status row (next to Bar) **Key: A natural minor**. Open the Key box again: A and A natural minor are ticked. The chords move from C to A (A, F#m, D, E7, G): A, F#m, D and E7 are amber, G reads `bVII`.
2. **Picker in natural minor:** double-click a chord: the row reads Am Bm7b5 C Dm Em F G (no E, no E7).
3. **Harmonic minor:** Key box → A → **A harmonic minor**: the box shows `Am harm`, the status row **Key: A harmonic minor**, no chord moves. E7 is no longer amber. The picker row: Am Bdim7 Caug Dm E F G#dim7 E7.
4. **A mode:** Key box → D → **D Dorian**: the chords move up a fourth (A → D): `D I`, `Bm vi`, `G IV`, `A7 V7`, `C bVII`. D, Bm and A7 are amber (F# and C# aren't in D Dorian), G and C aren't. The status row shows **Key: D Dorian**. The picker row: Dm Em F G Am Bm7b5 C. Hover one of those chord buttons in the picker (e.g. **G**): its tooltip reads "IV in D Dorian".
5. **Save and load:** Save As, load it again: the Key box shows `D dor`. Also after reopening the Cubase project. A factory pattern with a key signature still shows its key as before.
6. **Transpose menu:** right-click the chord lane: "Transpose all chords up a semitone" moves every chord (and the key) up; "down" moves it back. Greyed out without chords.
7. **Undo:** a key or scale change is one step in History.

**Result 2026-11-30 (first try):** the status row kept showing one key, and the menu ticked only the tonic, not the scale. Fixed: the Key box has its own menu (ticks tonic and scale) and the status row repaints on every key change. Checks 1–7 to be run again.

**Result 2026-11-30 (second try):** all checks passed. Check 4's tooltip step was unclear (which button to hover); the step now names the picker's chord buttons.

| Check | Result |
|---|---|
| 1 Pick a scale | OK |
| 2 Picker in natural minor | OK |
| 3 Harmonic minor | OK |
| 4 A mode (D Dorian) | OK |
| 5 Save and load | OK |
| 6 Transpose menu | OK |
| 7 Undo | OK |

## Phase 7g: RealGuitar user chord banks

Normal setup, RealGuitar Classic. In RealGuitar's User Chords (Chord Editor) select the bank **Close 7** (E7, Em7, F7, Fm7, F#7, F#m7, G7, Gm7, all in position I).

1. **Choose the bank:** chord lane right-click → **RealGuitar user chord bank**: the RealGuitar Classic banks are listed with their number of chords (5th chords, Amaj std - I vi IV V, Amaj std p2, Close 7, My Bank, My Bank 1); Steel String says it has none. Pick **Close 7**: it is ticked when you open the menu again.
2. **Marked chords:** load `docs/test-patterns/Key demo.mid`: G7 shows as `G7*`, the other chords without `*`.
3. **Tab view and names:** switch to Tab: the G7 strums show 3-5-5-4-6-3 from string 6 up (the bank's barre), not the plugin's own 3-2-0-0-0-1. In the Strokes view the Bass II stroke under G7 is named D2 (string 5 fret 5). Play: compare with RealGuitar's fretboard, especially Bass II (the plugin guesses the next string up from Bass I).
4. **Picker:** double-click a chord: a box "Chords in bank "Close 7"" lists E7, Em7 … with position and shape. Pick F#m7: the chord becomes `F#m7*` (Pattern pos.).
5. **Positions:** pick the bank **Amaj std - I vi IV V** (select it in RealGuitar too) and add a D chord. Pos I: `D*`, Tab 5-5-7-7-7-5 from string 6 up. Pos II: `D*`, strings 4–1 only, 7-7-7-10. Pos III: plain `D` (the bank has no D in position III), the plugin's own fingering.
6. **Read again:** change a fingering in RealGuitar's Chord Editor and save; in the plugin choose **Read the banks again**: the Tab view follows.
7. **Saved:** save and reopen the Cubase project: the bank is still chosen. **None** goes back to the plugin's own fingerings.
8. **Check sheet:** make the `Types` bank as described in `docs/UserChordTypes.md` and tell me when it is saved.

**Result 2026-12-01:** checks 1–7 passed. Check 8: the `Types` and `Types2` banks gave all 30 RealGuitar type numbers (docs/UserChordTypes.md).

| Check | Result |
|---|---|
| 1 Choose the bank | OK |
| 2 Marked chords | OK |
| 3 Tab view and names | OK |
| 4 Picker | OK |
| 5 Positions | OK |
| 6 Read again | OK |
| 7 Saved | OK |
| 8 Check sheet (Types bank) | done (Types + Types2, all 30 type numbers known) |

## Phase 7h: chords stay, simpler bank choice

Normal setup, RealGuitar Classic.

1. **Chord change while playing:** one chord (C) in the lane, play. Double-click it and pick Am (or another root): RealGuitar switches at once, without stopping. Change its position in the picker (e.g. Pos III): RealGuitar plays it in the new position at once.
2. **User chord while playing:** the same with a chord from the bank list (e.g. "Close 7" → G7): RealGuitar plays your fingering at once.
3. **Loading keeps the chords:** make a 4-bar chord progression (C | Am | F | G7), set Key C and Pos II. Load a 1-bar factory pattern from the library: the chords, Key and Pos are still there, the pattern plays 4 times (the message says "Repeated 4 times to cover the chords"). Load a 2-bar one: 2 passes. Prev/next in the library: the chords stay.
4. **Own patterns:** with an empty chord lane and no key (New), load a pattern you saved with chords: its chords come with it. With chords in the lane, its chords are not used (the lane's stay).
5. **Bank in the picker:** double-click a chord: the row under the key chords has the bank box (No user chord bank / your banks). Pick **Close 7**: the box next to it lists its 8 chords; pick one: the chord changes (with `*`). Pick **No user chord bank**: the list is greyed out and the `*` marks go away. The right-click menu shows the same bank ticked.
6. **Edits in RealGuitar:** change a fingering in RealGuitar's Chord Editor and save; double-click a chord in the plugin: the picker lists the new fingering (no "Read the banks again" needed).
7. **Undo:** a load and a chord change are one step each in History.

**Result 2026-12-01:** all checks passed.

| Check | Result |
|---|---|
| 1 Chord change while playing | OK |
| 2 User chord while playing | OK |
| 3 Loading keeps the chords | OK |
| 4 Own patterns | OK |
| 5 Bank in the picker | OK |
| 6 Edits in RealGuitar | OK |
| 7 Undo | OK |

## Phase 8: release checklist

Run once on the release build before calling a version done. Steps 1–2 are Claude's, the rest in Cubase and Unify 2.

1. `cmake --build --preset release`, `ctest --preset release`: unit tests, pluginval and the pluginval stress run pass.
2. The manual's screenshots are up to date (snapshot tool) and `docs/MyPatEd-Manual.html` describes what's built.
3. Install `build\MyPatEd_artefacts\Release\VST3\My RG Pattern Editor.vst3` in `C:\Program Files\Common Files\VST3\` (replace the old one). The DAW lists the plugin as an instrument.
4. **Setup:** routing to RealGuitar as in the manual's section 3, Steel String (Multi mode, Strum Silent) and Classic (Track).
5. **Library:** load a factory pattern, step with < >, double-click to play; a favorite; a filter.
6. **Chords:** a chord progression with Key and Pos, a chord with its own position, a user chord from a bank; load another library pattern: the chords stay.
7. **Editing:** draw, strum, move, resize, velocity, undo / redo, History; Tab view.
8. **Tools:** Dice, Humanize, Swing, Time stretch; Drag MIDI onto a track.
9. **Save:** Save As into the user library, load it again; save the DAW project, reopen it: pattern, chords, bank, window size come back.
10. **Playback:** host play / stop / loop / jump, own Play: no hanging notes.
11. **Manual:** open `docs/MyPatEd-Manual.html`; the steps in sections 3 and 17 match what you see.

**Steps 1–2, 2026-12-01 (Claude):** release build, unit tests, pluginval and the stress run pass; the screenshots in `docs/manual/` were made from this build. Steps 3–11 passed in Cubase and Unify 2 (user, 2026-12-01): the release checklist passes.

## Phase 9: chord bank editor

RealGuitar Classic. The editor writes RealGuitar's `UserChords.kgl`; every save makes a backup in `Documents\MyPatEd\UserChord backups` first.

1. **Open:** double-click a chord, **Edit...** in the bank row: the "RealGuitar chord bank editor" window opens (on top), with your Classic banks and the plugin's bank selected. Also: chord lane right-click → RealGuitar user chord bank → Edit the banks...
2. **Look:** select "Amaj std - I vi IV V": 13 chords, all ✓. Click "D pos I": the fretboard shows 5 5 7 7 7 5 with note names, the checks say it's valid (an inversion, A in the bass).
3. **Checks:** select "Amaj std p2" → its D pos II (fingered as C) is marked ⚠ and says "C isn't in D … The notes form: C/G".
4. **Edit:** on a chord, click frets on the fretboard (again = mute, nut column = open/muted), or type a shape and press Enter. The checks follow. **Put in bank**: the list updates, the status says "Not saved yet", an amber dot by Save.
5. **Import:** select "Amaj std - I vi IV V", **Import from text...**, paste the three chart chords missing from it:
   ```
   A pos1 5 7 7 6 5 5
   F#m pos3 9 9 11 11 10 9
   D pos3 x 12 12 11 10 10
   ```
   Import: "Imported 3 new, replaced 0", the bank has 16 chords.
6. **Banks:** New (name it), Rename, Default, Delete (asks first). Nothing is written until Save.
7. **Save:** **Save to RealGuitar**: the status says saved; a backup file appears in `Documents\MyPatEd\UserChord backups`. In the plugin the chord lane's `*` marks and the Tab view follow at once.
8. **RealGuitar:** does it see the new chords? Try: choose the bank again in RealGuitar's Chord Editor; if not, restart RealGuitar (or reload its plugin). Play A in position I with the plugin: RealGuitar plays 5 7 7 6 5 5. Tell me which step was needed.
9. **RealGuitar saving:** after that, change something in RealGuitar's own Chord Editor and save there; reopen the plugin's editor: your imported chords are still there (RealGuitar didn't overwrite them with an old copy).
10. **Unsaved changes:** edit something and close the window: it asks before forgetting. Reload asks too.
11. **Restore (if ever needed):** close RealGuitar, copy a backup from `Documents\MyPatEd\UserChord backups` over `%APPDATA%\MusicLab\RealGuitar\6\UserChords.kgl` (rename it to `UserChords.kgl`).

**Result 2026-12-01:** all 11 checks passed (RealGuitar Classic). RealGuitar used the saved chords at once (no restart or reload). But with RealGuitar's Chord Editor open on the edited bank, switching banks or closing it asks whether to save: No keeps the new chords, Yes writes RealGuitar's old copy back. The plugin's status line, Save tooltip and manual now say so.

## Phase 9b: fretboard marks

In the chord bank editor:

1. **Valid chord:** "Amaj std - I vi IV V", D pos I: the dots say 5, R, 5, R, 3, 5 (from string 6 up), teal, each with its note name under the degree; the lowest string (A) has a white ring.
2. **Wrong notes:** "Amaj std p2", its D pos II: the notes not in D are red with their note name (C, E, G …); amber dots marked R show where a D could go (the root is missing).
3. **Hints:** amber dots (still needed), green rings (may be left out, e.g. "5 / A2"), faint dots (already played elsewhere). Click an amber R: it becomes a teal finger; the other R dots turn faint (the root is played now). Set Cm and leave out the Eb: amber "b3" dots show where it can go. In "5th chords", C: green "3 / E" rings for the 3rd it leaves out.
4. **Slash chord:** D/F# with x x 0 2 3 2: amber dots for F# (the bass is missing); add 2 on string 6: the ring moves there, the amber dots go away.

**Result 2026-12-01:** checks 1, 2 and 4 passed. Check 3: the other amber dots disappeared after clicking one, as designed (the root was then played), but the user wanted to see the optional notes too: green rings with degree and note name were added for notes that may be left out (e.g. the 5th). Check 3 to be run again.

**Result 2026-12-01 (second try):** check 3 passed. Then, at the user's request, the faint dots became grey rings with degree and note name, and the editor got undo / redo.

5. **Grey rings:** "Amaj std - I vi IV V", D pos I: grey rings "R / D…", "3 / F#…", "5 / A…" wherever the chord's notes are on other strings.
6. **Undo:** click a few frets, change the type, Put in bank, Import a line, delete a chord. Ctrl+Z steps back one edit at a time (the status says what was undone); Ctrl+Shift+Z or Ctrl+Y goes forward again; the Undo / Redo buttons do the same. After undoing everything back to what was read, the amber "unsaved" dot by Save is gone.

**Result 2026-12-02:** checks 5 (grey rings) and 6 (undo / redo) passed; phase 9b done.

## Phase 10: chord shape over the pattern

1. **On / off:** load `docs/test-patterns/Chord names demo.mid`, press **Shape** (tool row): a small fretboard appears over the String / Bass rows at the left. Right-click → Show the chord shape switches it too (ticked when on).
2. **Rows = strings:** C: String 1 row 3/E3 (open, ring at the nut), String 2 R/C3 at fret 1, String 3 5/G2 open, String 4 3/E2 at fret 2, Bass II 5/G1 at fret 3, Bass I R/C2 at fret 3 (ringed). The note names on the strokes match the dots on their rows.
3. **Which chord:** move the mouse over bar 2: it shows Am; back over bar 1: C. Select a stroke in bar 2: Am stays while the mouse moves elsewhere. Play: it follows the chord lane.
4. **Drag:** drag the fretboard sideways: it moves and stays there; the strokes under its old place are reachable.
5. **User chords:** choose the bank "Close 7" and load `Key demo.mid`: over G7 the name shows `G7*` and your barre (3 5 5 4 6 3).
6. **Positions:** Pos III: the fretboard shows the higher shape with fret numbers from its lowest fret.
7. **Small window (1040 × 600):** the tool row fits (Shape, Follow, Feedback), the dots get smaller but stay readable.

**Result 2026-12-02:** checks 2, 3, 5, 6, 7 passed. Check 1: the overlay covered the strokes too much and showed things that aren't needed (chord name, fret grid). Check 4: it should move with the chord. Changed: more transparent, no chord name, no fret grid, a fret number beside each dot; drawn at the start of the chord it shows, dragging shifts it relative to that.

8. **New look:** the strokes under the overlay stay readable; each dot has its fret number beside it (C: 0, 1, 0, 2, 3, 3 from String 1 down); no chord name, no fret lines.
9. **Follows the chord:** move the mouse from bar 1 (C) to bar 2 (Am): the overlay jumps to the start of bar 2. Drag it a little to the right: in both bars it sits that much after the chord's start. Play: it moves along with the chord lane.

**Result 2026-12-02 (second try):** checks 1 and 8 passed. Check 4 / 9: the user wanted the chord lane's selection to follow the transport, and the shape to follow the selected chord, left-aligned with it. Changed accordingly (no mouse / stroke following, no dragging).

10. **Selected chord:** Shape on, transport stopped: nothing selected in the chord lane, no shape. Click Am in the lane: it is highlighted, the shape sits at the start of bar 2 showing Am. Click C: it moves to bar 1.
11. **Follows the transport:** play: the lane's highlight moves from chord to chord with the playhead, the shape jumps with it, always at the start of the highlighted chord. Stop: the last chord stays selected.
12. **Clicks through:** click a stroke under the shape: it is selected and plays (the shape doesn't catch the click).

**Result 2026-12-02 (third try):** checks 10, 11 and 12 passed; phase 10 done.

## Phase 10b: RealStrat user chords

RealStrat instead of RealGuitar (routing as for RealGuitar; MIDI CC Automation on in RealStrat's Setup for the chord position).

1. **Playback:** a factory pattern with a chord lane plays RealStrat as it plays RealGuitar; Pos II–IV change RealStrat's chord position.
2. **Banks listed:** double-click a chord: the bank box lists a "RealStrat" heading with 5th chords, Close 7, Test. The chord lane's right-click → RealGuitar user chord bank shows them too.
3. **Using one:** pick RealStrat → Close 7, load `docs/test-patterns/Key demo.mid`: G7 shows `G7*` with the barre 3 5 5 4 6 3; the Shape overlay and the Tab view use it.
4. **Bank editor:** Edit... → the instrument box has RealGuitar Classic, RealGuitar Steel String and RealStrat. RealStrat: its 3 banks; the button says "Save to RealStrat". Your "Test" C6 (x 3 2 2 3 0) is marked ⚠: it has a D, so its notes form C6/9.
5. **Save:** change a chord in a RealStrat bank and save: a backup appears in `Documents\MyPatEd\UserChord backups`, and RealStrat plays the new fingering (keep RealStrat's own Chord Editor closed, or answer No).

**Result 2026-12-04:** all 5 checks passed with RealStrat.

## Phase 10c: copy a bank to another instrument

Keep RealGuitar's and RealStrat's own Chord Editors closed (or answer No when they ask to save).

1. **Copy:** chord bank editor, RealGuitar Classic, select "Amaj std - I vi IV V", **Copy bank to...** → RealStrat. The status says "Copied … to RealStrat (new bank, 16 chords), saved"; a backup of RealStrat's file appears in `Documents\MyPatEd\UserChord backups`.
2. **Check it:** switch the instrument box to RealStrat: the bank is there with the same 16 chords. In RealStrat itself the bank is listed and plays the fingerings.
3. **Merge:** in RealStrat, change one chord of that bank (e.g. A pos I) and add one of its own, Save. Switch back to Classic, change another chord in the same bank (don't save), Copy bank to... → RealStrat: "x added, y replaced"; in RealStrat the chord only RealStrat had is still there, and the copied ones match Classic's (including the unsaved change).
4. **All:** Copy bank to... → All other instruments: Steel String and RealStrat both get it (Steel String's file is created if it didn't exist).
5. **The plugin's bank:** with the plugin using a RealStrat bank, copy into that bank from Classic: the chord lane's `*` marks and the shape overlay follow at once.

**Result 2026-12-04:** all 5 checks passed.
