# Voicing check sheet

The plugin names the notes of **String 1–4** and **Bass I / Bass II** strokes from the chord lane (see PLAN.md, section 5). RealGuitar builds its own voicings, so this sheet checks that the names match what RealGuitar really plays. Where they differ, the voicing table in `Source/model/Chords.cpp` gets fixed.

## How to check one chord

1. RealGuitar Steel String (then Classic), default settings: chord position I, no Drop Bass, no Wide Fingerings.
2. In the plugin: New, then double-click the chord lane and type the chord (e.g. `Bm`). Transport stopped.
3. Click the row labels **Bass I, Bass II, String 4, String 3, String 2, String 1**, one by one. Each click plays that stroke with the chord.
4. Read the note on RealGuitar's fretboard (it shows the string and fret being played) or on its keyboard.
5. Write a ✓ in the table, or the note RealGuitar plays (e.g. `D2 (4:0)`).

Notation: `C2 (5:3)` = the note C2 on string 5, fret 3. Middle C = C3, as in RealGuitar and Cubase.
`MyPatEdTests --print-voicings` prints the plugin's side of this table.

## What the plugin says

| Chord | Shape (6..1) | Bass I | Bass II | String 4 | String 3 | String 2 | String 1 |
|---|---|---|---|---|---|---|---|
| C | x32010 | C2 (5:3) | G1 (6:3) | E2 (4:2) | G2 (3:0) | C3 (2:1) | E3 (1:0) |
| G | 320003 | G1 (6:3) | D2 (4:0) | D2 (4:0) | G2 (3:0) | B2 (2:0) | G3 (1:3) |
| D | xx0232 | D2 (4:0) | A1 (5:0) | D2 (4:0) | A2 (3:2) | D3 (2:3) | F#3 (1:2) |
| A | x02220 | A1 (5:0) | E1 (6:0) | E2 (4:2) | A2 (3:2) | C#3 (2:2) | E3 (1:0) |
| E | 022100 | E1 (6:0) | B1 (5:2) | E2 (4:2) | G#2 (3:1) | B2 (2:0) | E3 (1:0) |
| Am | x02210 | A1 (5:0) | E1 (6:0) | E2 (4:2) | A2 (3:2) | C3 (2:1) | E3 (1:0) |
| Em | 022000 | E1 (6:0) | B1 (5:2) | E2 (4:2) | G2 (3:0) | B2 (2:0) | E3 (1:0) |
| Dm | xx0231 | D2 (4:0) | A1 (5:0) | D2 (4:0) | A2 (3:2) | D3 (2:3) | F3 (1:1) |
| F | 133211 | F1 (6:1) | C2 (5:3) | F2 (4:3) | A2 (3:2) | C3 (2:1) | F3 (1:1) |
| Bm | x24432 | B1 (5:2) | F#1 (6:2) | F#2 (4:4) | B2 (3:4) | D3 (2:3) | F#3 (1:2) |
| Cm | x35543 | C2 (5:3) | G1 (6:3) | G2 (4:5) | C3 (3:5) | D#3 (2:4) | G3 (1:3) |
| G7 | 320001 | G1 (6:3) | D2 (4:0) | D2 (4:0) | G2 (3:0) | B2 (2:0) | F3 (1:1) |
| C7 | x32310 | C2 (5:3) | G1 (6:3) | E2 (4:2) | A#2 (3:3) | C3 (2:1) | E3 (1:0) |
| D/F# | 254232 | F#1 (6:2) | D2 (5:5) | F#2 (4:4) | A2 (3:2) | D3 (2:3) | F#3 (1:2) |
| Bb | x13331 | A#1 (5:1) | F1 (6:1) | F2 (4:3) | A#2 (3:3) | D3 (2:3) | F3 (1:1) |
| F#m | 244222 | F#1 (6:2) | C#2 (5:4) | F#2 (4:4) | A2 (3:2) | C#3 (2:2) | F#3 (1:2) |

D/F# needs RealGuitar's **Chord/Bass** option on, otherwise RealGuitar plays plain D.

## What RealGuitar plays

Fill in ✓ or the note RealGuitar plays. One table per edition.

### Steel String

| Chord | Bass I | Bass II | String 4 | String 3 | String 2 | String 1 |
|---|---|---|---|---|---|---|
| C | | | | | | |
| G | | | | | | |
| D | | | | | | |
| A | | | | | | |
| E | | | | | | |
| Am | | | | | | |
| Em | | | | | | |
| Dm | | | | | | |
| F | | | | | | |
| Bm | | | | | | |
| Cm | | | | | | |
| G7 | | | | | | |
| C7 | | | | | | |
| D/F# | | | | | | |
| Bb | | | | | | |
| F#m | | | | | | |

### Classic

| Chord | Bass I | Bass II | String 4 | String 3 | String 2 | String 1 |
|---|---|---|---|---|---|---|
| C | | | | | | |
| G | | | | | | |
| D | | | | | | |
| A | | | | | | |
| E | | | | | | |
| Am | | | | | | |
| Em | | | | | | |
| Dm | | | | | | |
| F | | | | | | |
| Bm | | | | | | |
| Cm | | | | | | |
| G7 | | | | | | |
| C7 | | | | | | |
| D/F# | | | | | | |
| Bb | | | | | | |
| F#m | | | | | | |
