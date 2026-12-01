# RealGuitar user chord types: check sheet

RealGuitar stores each user chord with its own number for the chord type (it doesn't show it). The plugin needs to know which number is which of the 30 types, to know which chord a user chord replaces. Numbers not known are guessed from the fingering's notes when they fit exactly one type; otherwise the chord is listed as "not known yet" and not used.

## Step 1: the `Types` bank (done 2026-12-01)

C in each of the 30 types. RealGuitar saves the chords sorted by number, and each fingering had one fret changed (Add needs a change), so 18 types could be told apart for sure; 29 chords were saved, so one is missing. The rest are told apart in step 2.

## Step 2: the `Types2` bank (done 2026-12-01)

The 12 types still open, **each on its own root**, so the root says which type it is (the fingering doesn't matter, change any fret as before so Add works):

1. RealGuitar **Classic**, **User Chords**, type `Types2` in the bank name box and press Enter.
2. Add these 12 chords: set Root, Type, no bass, position I, click any fret, **Add**.
3. **Save**, and tell Claude "Types2 is saved".

| # | Root | Type | Chord |
|---|---|---|---|
| 1 | C | 6 | C6 |
| 2 | C# | add9 | C#add9 |
| 3 | D | 6/9 | D6/9 |
| 4 | D# | maj9 | D#maj9 |
| 5 | E | 7(b5) | E7(b5) |
| 6 | F | 7(#5) | F7(#5) |
| 7 | F# | 9 | F#9 |
| 8 | G | 7(add13) | G7(add13) |
| 9 | G# | m9 | G#m9 |
| 10 | A | m7(11) | Am7(11) |
| 11 | A# | sus4 | A#sus4 |
| 12 | B | 7sus4 | B7sus4 |

## Result (complete, 2026-12-01)

All 30 known; in the plugin's table (`chordTypeFromRealGuitar` in `Source/model/UserChords.cpp`). Step 2 also corrected step 1: 22 is maj9 (its D had been clicked away), maj7 is 7, and the chord missing from `Types` was 9 (13).

| Type | RealGuitar number |
|---|---|
| ma | 0 |
| 6 | 1 |
| add9 | 11 |
| sus4 | 58 |
| sus2 | 69 |
| 6/9 | 12 |
| maj7 | 7 |
| maj9 | 22 |
| maj7(b5) | 8 |
| maj7(#5) | 9 |
| m | 36 |
| m6 | 37 |
| m(add9) | 44 |
| m7 | 39 |
| m(maj7) | 42 |
| m7(b5) | 41 |
| m9 | 46 |
| m7(11) | 53 |
| 7 | 2 |
| 7sus4 | 59 |
| 7(b5) | 3 |
| 7(#5) | 4 |
| 9 | 13 |
| 9sus4 | 60 |
| 7(b9) | 14 |
| 7(#9) | 15 |
| 9(b5) | 16 |
| 7(add13) | 6 |
| dim7 | 65 |
| aug | 66 |
