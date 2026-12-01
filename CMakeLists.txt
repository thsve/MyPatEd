cmake_minimum_required(VERSION 3.22)

project(MyPatEd VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# JUCE is pinned as a git submodule (external/JUCE, tag 9.0.6)
add_subdirectory(external/JUCE)

juce_add_plugin(MyPatEd
    COMPANY_NAME "MyPatEd"
    PLUGIN_MANUFACTURER_CODE Mype      # 4 chars, at least one upper-case
    PLUGIN_CODE Mrgp                   # 4 chars, exactly one upper-case
    FORMATS VST3
    PRODUCT_NAME "My RG Pattern Editor"
    # Loaded as an instrument (silent stereo out) so Cubase and Bitwig both list it
    # and expose its MIDI output for routing to RealGuitar (same as MyLFO).
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT TRUE
    IS_MIDI_EFFECT FALSE
    VST3_CATEGORIES Instrument
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE   # the editor has shortcut keys (Riffer style)
    COPY_PLUGIN_AFTER_BUILD FALSE      # Common Files\VST3 needs admin
    NEEDS_WEB_BROWSER FALSE
    NEEDS_CURL FALSE)

# Plugin-independent code (no GUI): shared by the plugin and the unit tests
set(MYPATED_CORE_SOURCES
    Source/model/StrokeMap.cpp
    Source/model/Riff.cpp
    Source/model/PatternFile.cpp
    Source/model/RiffEdit.cpp
    Source/model/TimeFormat.cpp
    Source/model/Library.cpp
    Source/model/Chords.cpp
    Source/model/MidiTools.cpp
    Source/model/TabLayout.cpp
    Source/model/UserChords.cpp
    Source/model/ChordRules.cpp
    Source/engine/PatternPlayer.cpp)

target_sources(MyPatEd
    PRIVATE
        Source/PluginProcessor.cpp
        Source/PluginEditor.cpp
        Source/Parameters.cpp
        Source/ui/StrokeGrid.cpp
        Source/ui/PropertiesBar.cpp
        Source/ui/Lanes.cpp
        Source/ui/LibraryPanel.cpp
        Source/ui/ChordLane.cpp
        Source/ui/ChordBankEditor.cpp
        Source/ui/ToolsPanel.cpp
        Source/ui/TabView.cpp
        ${MYPATED_CORE_SOURCES})

target_include_directories(MyPatEd PRIVATE Source)

target_compile_definitions(MyPatEd
    PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0)

target_link_libraries(MyPatEd
    PRIVATE
        juce::juce_audio_utils
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# ---------------------------------------------------------------------------
# Unit tests (console app, juce::UnitTest). Run: ctest --preset debug  or  MyPatEdTests.exe
option(MYPATED_BUILD_TESTS "Build the unit tests" ON)

if(MYPATED_BUILD_TESTS)
    enable_testing()

    juce_add_console_app(MyPatEdTests PRODUCT_NAME "MyPatEdTests")

    target_sources(MyPatEdTests
        PRIVATE
            tests/TestMain.cpp
            tests/StrokeMapTests.cpp
            tests/PatternFileTests.cpp
            tests/PatternPlayerTests.cpp
            tests/RiffEditTests.cpp
            tests/LibraryTests.cpp
            tests/ChordTests.cpp
            tests/MidiToolsTests.cpp
            tests/TabLayoutTests.cpp
            tests/UserChordTests.cpp
            tests/ChordRulesTests.cpp
            ${MYPATED_CORE_SOURCES})

    target_include_directories(MyPatEdTests PRIVATE Source)

    target_compile_definitions(MyPatEdTests
        PRIVATE
            JUCE_WEB_BROWSER=0
            JUCE_USE_CURL=0)

    target_link_libraries(MyPatEdTests
        PRIVATE
            juce::juce_audio_basics
            juce::juce_data_structures
            juce::juce_recommended_config_flags
            juce::juce_recommended_warning_flags)

    add_test(NAME MyPatEdTests COMMAND MyPatEdTests)

    # ctest doesn't build anything by itself: build the test exe first
    add_test(NAME MyPatEdTests_build
             COMMAND "${CMAKE_COMMAND}" --build "${CMAKE_BINARY_DIR}" --config "$<CONFIG>" --target MyPatEdTests)
    set_tests_properties(MyPatEdTests_build PROPERTIES FIXTURES_SETUP MyPatEdTestsExe)
    set_tests_properties(MyPatEdTests PROPERTIES FIXTURES_REQUIRED MyPatEdTestsExe)

    # pluginval (Tracktion), if unpacked into tools/pluginval (git-ignored)
    find_program(MYPATED_PLUGINVAL pluginval PATHS "${CMAKE_SOURCE_DIR}/tools/pluginval" NO_DEFAULT_PATH)

    if(MYPATED_PLUGINVAL)
        set(MYPATED_VST3 "${CMAKE_BINARY_DIR}/MyPatEd_artefacts/$<CONFIG>/VST3/My RG Pattern Editor.vst3")

        add_test(NAME MyPatEd_VST3_build
                 COMMAND "${CMAKE_COMMAND}" --build "${CMAKE_BINARY_DIR}" --config "$<CONFIG>" --target MyPatEd_VST3)
        set_tests_properties(MyPatEd_VST3_build PROPERTIES FIXTURES_SETUP MyPatEdVst3)

        add_test(NAME pluginval
                 COMMAND "${MYPATED_PLUGINVAL}" --strictness-level 10 --validate-in-process
                         --validate "${MYPATED_VST3}")
        set_tests_properties(pluginval PROPERTIES
                             FIXTURES_REQUIRED MyPatEdVst3
                             PASS_REGULAR_EXPRESSION "SUCCESS"
                             FAIL_REGULAR_EXPRESSION "FAILED"
                             TIMEOUT 600)

        # Shuffled, repeated run with extreme sample rates / block sizes (state restore, timing)
        add_test(NAME pluginval_stress
                 COMMAND "${MYPATED_PLUGINVAL}" --strictness-level 10 --validate-in-process
                         --repeat 3 --randomise
                         --sample-rates 22050,44100,48000,88200,96000,192000
                         --block-sizes 1,16,64,128,256,480,512,1024,2048,4096
                         --validate "${MYPATED_VST3}")
        set_tests_properties(pluginval_stress PROPERTIES
                             FIXTURES_REQUIRED MyPatEdVst3
                             PASS_REGULAR_EXPRESSION "SUCCESS"
                             FAIL_REGULAR_EXPRESSION "FAILED"
                             TIMEOUT 900)
    else()
        message(STATUS "pluginval not found in tools/pluginval - skipping the pluginval test")
    endif()
endif()

# ---------------------------------------------------------------------------
# Window snapshot (renders the editor offscreen to a PNG, for layout checks without a host):
#   MyPatEdSnapshot <out.png> [pattern.mid] [width height]
juce_add_console_app(MyPatEdSnapshot PRODUCT_NAME "MyPatEdSnapshot")
target_sources(MyPatEdSnapshot PRIVATE tests/snapshot/SnapshotMain.cpp)
# Links the plugin's shared code (which already contains the JUCE modules), so it only borrows
# their include paths and settings instead of compiling JUCE a second time
target_include_directories(MyPatEdSnapshot PRIVATE Source $<TARGET_PROPERTY:MyPatEd,INCLUDE_DIRECTORIES>)
target_compile_definitions(MyPatEdSnapshot PRIVATE $<TARGET_PROPERTY:MyPatEd,COMPILE_DEFINITIONS>)
target_link_libraries(MyPatEdSnapshot PRIVATE MyPatEd juce::juce_recommended_config_flags)
