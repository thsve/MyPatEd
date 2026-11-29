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

## Chord positions II–IV

RealGuitar's **Chord position** (I–IV) moves the chord up the neck. The plugin sends it as **CC 111** (Pos box in the second row, or per chord in the chord picker), and names the notes from the voicings below. Positions II–IV are the plugin's best guess, so they need checking like position I did.

Set-up: in RealGuitar's **Setup** panel, switch **MIDI CC Automation** on. Then check one chord the same way as above, with the plugin's **Pos** box set to II, III or IV: RealGuitar's Chord position display should follow it. Steel String is enough; Classic only if Steel String differs from this table.

`MyPatEdTests --print-voicings 2` (3, 4) prints these tables.

### Position II: what the plugin says

| Chord | Shape (6..1) | Bass I | Bass II | String 4 | String 3 | String 2 | String 1 |
|---|---|---|---|---|---|---|---|
| C | x32013 | C2 (5:3) | G1 (6:3) | E2 (4:2) | G2 (3:0) | C3 (2:1) | G3 (1:3) |
| G | 320003 | G1 (6:3) | D2 (5:5) | D2 (4:0) | G2 (3:0) | B2 (2:0) | G3 (1:3) |
| D | x54235 | D2 (5:5) | A1 (6:5) | F#2 (4:4) | A2 (3:2) | D3 (2:3) | A3 (1:5) |
| A | 502225 | A1 (6:5) | E2 (4:2) | E2 (4:2) | A2 (3:2) | C#3 (2:2) | A3 (1:5) |
| E | 022104 | E1 (6:0) | B1 (5:2) | E2 (4:2) | G#2 (3:1) | B2 (2:0) | G#3 (1:4) |
| Am | 532255 | A1 (6:5) | E2 (4:2) | E2 (4:2) | A2 (3:2) | E3 (2:5) | A3 (1:5) |
| Em | 022003 | E1 (6:0) | B1 (5:2) | E2 (4:2) | G2 (3:0) | B2 (2:0) | G3 (1:3) |
| Dm | x53235 | D2 (5:5) | A1 (6:5) | F2 (4:3) | A2 (3:2) | D3 (2:3) | A3 (1:5) |
| F | x87565 | F2 (5:8) | C2 (6:8) | A2 (4:7) | C3 (3:5) | F3 (2:6) | A3 (1:5) |
| Bm | 754477 | B1 (6:7) | F#2 (4:4) | F#2 (4:4) | B2 (3:4) | F#3 (2:7) | B3 (1:7) |
| Cm | x31013 | C2 (5:3) | G1 (6:3) | D#2 (4:1) | G2 (3:0) | C3 (2:1) | G3 (1:3) |
| G7 | 323003 | G1 (6:3) | D2 (5:5) | F2 (4:3) | G2 (3:0) | B2 (2:0) | G3 (1:3) |
| C7 | x32313 | C2 (5:3) | G1 (6:3) | E2 (4:2) | A#2 (3:3) | C3 (2:1) | G3 (1:3) |
| D/F# | 200235 | F#1 (6:2) | D2 (5:5) | D2 (4:0) | A2 (3:2) | D3 (2:3) | A3 (1:5) |
| Bb | 653336 | A#1 (6:6) | F2 (4:3) | F2 (4:3) | A#2 (3:3) | D3 (2:3) | A#3 (1:6) |
| F#m | 204225 | F#1 (6:2) | C#2 (5:4) | F#2 (4:4) | A2 (3:2) | C#3 (2:2) | A3 (1:5) |

### Position II: what RealGuitar plays

Fill in ✓, or the shape (6..1) RealGuitar shows.

| Chord | Shape | Bass I | Bass II | String 4 | String 3 | String 2 | String 1 |
|---|---|---|---|---|---|---|---|
| C | | | | | | | |
| G | | | | | | | |
| D | | | | | | | |
| A | | | | | | | |
| E | | | | | | | |
| Am | | | | | | | |
| Em | | | | | | | |
| Dm | | | | | | | |
| F | | | | | | | |
| Bm | | | | | | | |
| Cm | | | | | | | |
| G7 | | | | | | | |
| C7 | | | | | | | |
| D/F# | | | | | | | |
| Bb | | | | | | | |
| F#m | | | | | | | |

### Position III: what the plugin says

| Chord | Shape (6..1) | Bass I | Bass II | String 4 | String 3 | String 2 | String 1 |
|---|---|---|---|---|---|---|---|
| C | 875558 | C2 (6:8) | G2 (4:5) | G2 (4:5) | C3 (3:5) | E3 (2:5) | C4 (1:8) |
| G | x(10)9787 | G2 (5:10) | D2 (6:10) | B2 (4:9) | D3 (3:7) | G3 (2:8) | B3 (1:7) |
| D | (10)9777(10) | D2 (6:10) | A2 (4:7) | A2 (4:7) | D3 (3:7) | F#3 (2:7) | D4 (1:10) |
| A | x(12)(11)9(10)9 | A2 (5:12) | E2 (6:12) | C#3 (4:11) | E3 (3:9) | A3 (2:10) | C#4 (1:9) |
| E | x76457 | E2 (5:7) | B1 (6:7) | G#2 (4:6) | B2 (3:4) | E3 (2:5) | B3 (1:7) |
| Am | 577558 | A1 (6:5) | E2 (5:7) | A2 (4:7) | C3 (3:5) | E3 (2:5) | C4 (1:8) |
| Em | x75457 | E2 (5:7) | B1 (6:7) | G2 (4:5) | B2 (3:4) | E3 (2:5) | B3 (1:7) |
| Dm | (10)877(10)(10) | D2 (6:10) | A2 (4:7) | A2 (4:7) | D3 (3:7) | A3 (2:10) | D4 (1:10) |
| F | x87568 | F2 (5:8) | C2 (6:8) | A2 (4:7) | C3 (3:5) | F3 (2:6) | C4 (1:8) |
| Bm | 754477 | B1 (6:7) | F#2 (4:4) | F#2 (4:4) | B2 (3:4) | F#3 (2:7) | B3 (1:7) |
| Cm | 865588 | C2 (6:8) | G2 (4:5) | G2 (4:5) | C3 (3:5) | G3 (2:8) | C4 (1:8) |
| G7 | x(10)9(10)87 | G2 (5:10) | D2 (6:10) | B2 (4:9) | F3 (3:10) | G3 (2:8) | B3 (1:7) |
| C7 | x35356 | C2 (5:3) | G1 (6:3) | G2 (4:5) | A#2 (3:3) | E3 (2:5) | A#3 (1:6) |
| D/F# | x9777(10) | F#2 (5:9) | D2 (6:10) | A2 (4:7) | D3 (3:7) | F#3 (2:7) | D4 (1:10) |
| Bb | 653336 | A#1 (6:6) | F2 (4:3) | F2 (4:3) | A#2 (3:3) | D3 (2:3) | A#3 (1:6) |
| F#m | x97679 | F#2 (5:9) | C#2 (6:9) | A2 (4:7) | C#3 (3:6) | F#3 (2:7) | C#4 (1:9) |

### Position III: what RealGuitar plays

Fill in ✓, or the shape (6..1) RealGuitar shows.

| Chord | Shape | Bass I | Bass II | String 4 | String 3 | String 2 | String 1 |
|---|---|---|---|---|---|---|---|
| C | | | | | | | |
| G | | | | | | | |
| D | | | | | | | |
| A | | | | | | | |
| E | | | | | | | |
| Am | | | | | | | |
| Em | | | | | | | |
| Dm | | | | | | | |
| F | | | | | | | |
| Bm | | | | | | | |
| Cm | | | | | | | |
| G7 | | | | | | | |
| C7 | | | | | | | |
| D/F# | | | | | | | |
| Bb | | | | | | | |
| F#m | | | | | | | |

### Position IV: what the plugin says

| Chord | Shape (6..1) | Bass I | Bass II | String 4 | String 3 | String 2 | String 1 |
|---|---|---|---|---|---|---|---|
| C | xx(10)(12)(13)(12) | C3 (4:10) | G2 (5:10) | C3 (4:10) | G3 (3:12) | C4 (2:13) | E4 (1:12) |
| G | x(10)978(10) | G2 (5:10) | D2 (6:10) | B2 (4:9) | D3 (3:7) | G3 (2:8) | D4 (1:10) |
| D | (10)9777(10) | D2 (6:10) | A2 (4:7) | A2 (4:7) | D3 (3:7) | F#3 (2:7) | D4 (1:10) |
| A | x(12)(11)9(10)9 | A2 (5:12) | E2 (6:12) | C#3 (4:11) | E3 (3:9) | A3 (2:10) | C#4 (1:9) |
| E | (12)(11)999(12) | E2 (6:12) | B2 (4:9) | B2 (4:9) | E3 (3:9) | G#3 (2:9) | E4 (1:12) |
| Am | x(12)(10)9(10)(12) | A2 (5:12) | E2 (6:12) | C3 (4:10) | E3 (3:9) | A3 (2:10) | E4 (1:12) |
| Em | (12)(10)99(12)(12) | E2 (6:12) | B2 (4:9) | B2 (4:9) | E3 (3:9) | B3 (2:12) | E4 (1:12) |
| Dm | (10)877(10)(10) | D2 (6:10) | A2 (4:7) | A2 (4:7) | D3 (3:7) | A3 (2:10) | D4 (1:10) |
| F | (13)(12)(10)(10)(10)(13) | F2 (6:13) | C3 (4:10) | C3 (4:10) | F3 (3:10) | A3 (2:10) | F4 (1:13) |
| Bm | 79977(10) | B1 (6:7) | F#2 (5:9) | B2 (4:9) | D3 (3:7) | F#3 (2:7) | D4 (1:10) |
| Cm | 8(10)(10)88(11) | C2 (6:8) | G2 (5:10) | C3 (4:10) | D#3 (3:8) | G3 (2:8) | D#4 (1:11) |
| G7 | x(10)9(10)8(10) | G2 (5:10) | D2 (6:10) | B2 (4:9) | F3 (3:10) | G3 (2:8) | D4 (1:10) |
| C7 | xx(10)9(11)(12) | C3 (4:10) | G2 (5:10) | C3 (4:10) | E3 (3:9) | A#3 (2:11) | E4 (1:12) |
| D/F# | x9777(10) | F#2 (5:9) | D2 (6:10) | A2 (4:7) | D3 (3:7) | F#3 (2:7) | D4 (1:10) |
| Bb | x(13)(12)(10)(11)(10) | A#2 (5:13) | F2 (6:13) | D3 (4:12) | F3 (3:10) | A#3 (2:11) | D4 (1:10) |
| F#m | x97679 | F#2 (5:9) | C#2 (6:9) | A2 (4:7) | C#3 (3:6) | F#3 (2:7) | C#4 (1:9) |

### Position IV: what RealGuitar plays

Fill in ✓, or the shape (6..1) RealGuitar shows.

| Chord | Shape | Bass I | Bass II | String 4 | String 3 | String 2 | String 1 |
|---|---|---|---|---|---|---|---|
| C | | | | | | | |
| G | | | | | | | |
| D | | | | | | | |
| A | | | | | | | |
| E | | | | | | | |
| Am | | | | | | | |
| Em | | | | | | | |
| Dm | | | | | | | |
| F | | | | | | | |
| Bm | | | | | | | |
| Cm | | | | | | | |
| G7 | | | | | | | |
| C7 | | | | | | | |
| D/F# | | | | | | | |
| Bb | | | | | | | |
| F#m | | | | | | | |
