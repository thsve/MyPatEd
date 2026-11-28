#pragma once

#include <set>
#include <vector>

#include <juce_core/juce_core.h>

// The pattern library: RealGuitar's factory library (read-only) and the user folder
// (Documents\MyPatEd\Patterns), as categories -> styles -> patterns, with filters and favorites.
// No GUI; unit-tested against the real factory library.
//
// Factory style folders carry their musical information in the name (RealGuitar manual, p. 94):
//   meter_style_technique_feel_tempo range, e.g. 4'4_Basic_S_8th_90-250
// Some leave out the meter (BluesShuffle_S_8T_130-160); then it comes from the first pattern file.
namespace rgpe
{
    struct StyleInfo
    {
        juce::String name;          // "Basic", "BluesRock1", "Cha-Cha"
        juce::String meter;         // "4/4", "3/4", "6/8", ... or empty if unknown
        juce::String techniques;    // letters: S strum, P pick, B bass and chord ("SP" for S,P)
        juce::String feel;          // "4th", "8th", "16th", "8T", "16T" or empty
        int tempoMin = 0, tempoMax = 0;   // 0 = unknown

        bool operator== (const StyleInfo&) const = default;
    };

    StyleInfo parseStyleName (const juce::String& folderName);
    juce::String techniqueName (juce::juce_wchar letter);   // 'S' -> "Strum"
    juce::String describe (const StyleInfo&);                // "4/4 · Strum · 8th · 90-250 BPM"

    struct LibraryCategory
    {
        juce::String name;
        juce::File folder;
        juce::File readme;          // *_ReadMe.txt, if any
        bool isUser = false;
        std::vector<int> styles;    // indexes into PatternLibrary::styles
    };

    struct LibraryStyle
    {
        juce::String folderName;
        juce::File folder;
        StyleInfo info;
        int category = -1;
        std::vector<int> patterns;
    };

    struct LibraryPattern
    {
        juce::File file;
        juce::String name;          // file name without .mid
        int style = -1;
    };

    struct LibraryFilter
    {
        juce::String text;              // in pattern, style or category name (any case)
        juce::String meter;             // empty = any
        juce::juce_wchar technique = 0; // 0 = any
        juce::String feel;              // empty = any
        int tempo = 0;                  // BPM the style must suit; 0 = any
        bool favouritesOnly = false;

        bool isActive() const noexcept;
    };

    class PatternLibrary
    {
    public:
        // Scans both folders (either may be missing). Reads the first file of styles without a meter.
        void scan (const juce::File& factoryRoot, const juce::File& userRoot);

        std::vector<LibraryCategory> categories;   // factory first, then user; each sorted by name
        std::vector<LibraryStyle> styles;
        std::vector<LibraryPattern> patterns;

        bool matches (int patternIndex, const LibraryFilter&) const;
        int indexOf (const juce::File&) const;      // -1 if not in the library
        juce::String readmeText (int category) const;

        // Patterns in tree order that pass the filter (for previous/next)
        std::vector<int> visiblePatterns (const LibraryFilter&) const;

        // Favorites: full paths, one per line in a text file
        bool isFavourite (int patternIndex) const;
        void setFavourite (int patternIndex, bool favourite);
        void loadFavourites (const juce::File&);
        bool saveFavourites (const juce::File&) const;

        // All meters / feels found, for the filter menus
        juce::StringArray allMeters() const;
        juce::StringArray allFeels() const;

    private:
        void scanRoot (const juce::File& root, bool isUser);
        std::set<juce::String> favourites;
    };
}
