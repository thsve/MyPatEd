# My RG Pattern Editor

A VST3 plugin (Windows, 64-bit) for writing guitar rhythm patterns for MusicLab RealGuitar 6 (Steel String and Classic), with a workflow modelled on the Riffer in Ample Sound's guitars. It loads as an instrument with a silent output and plays its pattern as MIDI into RealGuitar.

- **Project plan and design notes:** [PLAN.md](PLAN.md)
- **Host test checklist:** [TESTING.md](TESTING.md)

**Status:** phase 2 (playback). Load a pattern (**Load…**) and it plays into RealGuitar in sync with the host, or with its own Play button. Editing comes in phase 3, the library browser in phase 4.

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
