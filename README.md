# My RG Pattern Editor

A VST3 plugin (Windows, 64-bit) for writing guitar rhythm patterns for MusicLab RealGuitar 6 (Steel String and Classic), with a workflow modelled on the Riffer in Ample Sound's guitars. It loads as an instrument with a silent output and plays its pattern as MIDI into RealGuitar.

- **Project plan and design notes:** [PLAN.md](PLAN.md)
- **Host test checklist:** [TESTING.md](TESTING.md)

**Status:** phase 3 (editing). Load, draw and edit patterns (Riffer's seven tools and keys, velocity lane, loop area, undo history), save them as RealGuitar pattern files, and play them into RealGuitar in sync with the host or with the plugin's own Play button. Browse RealGuitar's factory library and your own patterns, with filters and favorites. A chord lane sends chords to RealGuitar and names the notes of string and bass strokes; the Tab view shows the pattern as tablature.

`MyPatEdSnapshot <out.png> [pattern.mid] [width height]` (built with the project) renders the plugin window to a PNG without a host.

## Build

Needs Visual Studio 2026 (MSVC) and its bundled CMake. JUCE is a git submodule:

```
git clone --recurse-submodules <repo-url> MyPatEd
cmake --preset vs2026
cmake --build --preset release
ctest --preset release
```

The plugin ends up in `build/MyPatEd_artefacts/Release/VST3/My RG Pattern Editor.vst3`. Copy that folder to `C:\Program Files\Common Files\VST3\`.

`ctest` builds and runs the unit tests. If `tools/pluginval/pluginval.exe` is present, it also runs [pluginval](https://github.com/Tracktion/pluginval).
