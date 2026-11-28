#include <juce_audio_basics/juce_audio_basics.h>

#include "model/Library.h"
#include "model/PatternFile.h"

using namespace rgpe;

namespace
{
    juce::File factoryRoot()
    {
        const auto env = juce::SystemStats::getEnvironmentVariable ("MYPATED_FACTORY_LIBRARY", {});
        return juce::File (env.isNotEmpty() ? env
                                            : "C:\\Program Files (x86)\\MusicLab\\RealGuitar 6\\Loops\\Pattern Library");
    }

    void writeSimplePattern (const juce::File& f, int num, int den)
    {
        Riff r;
        r.timeSigNumerator = num;
        r.timeSigDenominator = den;
        r.lengthTicks = r.barLengthTicks();
        r.strokes = { { 0, ticksPerQuarter / 2, 17, 100, 1 } };
        f.getParentDirectory().createDirectory();
        writePattern (r, f);
    }
}

class LibraryTests final : public juce::UnitTest
{
public:
    LibraryTests() : juce::UnitTest ("Pattern library", "MyPatEd") {}

    void runTest() override
    {
        beginTest ("Style folder names");
        {
            auto a = parseStyleName ("4'4_Basic_S_8th_90-250");
            expect (a == StyleInfo { "Basic", "4/4", "S", "8th", 90, 250 });

            auto b = parseStyleName ("6'4_Blues_S,P_8T_90-130");
            expectEquals (b.techniques, juce::String ("SP"));
            expectEquals (b.meter, juce::String ("6/4"));

            auto c = parseStyleName ("BluesShuffle_S_8T_130-160");
            expect (c.meter.isEmpty());
            expectEquals (c.name, juce::String ("BluesShuffle"));
            expectEquals (c.tempoMax, 160);

            expectEquals (parseStyleName ("Cha-Cha_S_16th_90-120").name, juce::String ("Cha-Cha"));
            expectEquals (parseStyleName ("R&B1_S_16th_120-160").name, juce::String ("R&B1"));

            auto e = parseStyleName ("Endings_16th");
            expect (e == StyleInfo { "Endings", "", "", "16th", 0, 0 });

            auto f = parseStyleName ("6'8_BritBlues_8th_80-150");
            expect (f.techniques.isEmpty() && f.meter == "6/8" && f.name == "BritBlues");

            expectEquals (describe (a), juce::String::fromUTF8 ("4/4  \xc2\xb7  Strum  \xc2\xb7  8th  \xc2\xb7  90-250 BPM"));
        }

        beginTest ("User folder: loose files, category files, nested styles");
        {
            juce::TemporaryFile tmpDir;
            const auto root = tmpDir.getFile();
            root.createDirectory();
            writeSimplePattern (root.getChildFile ("A.mid"), 4, 4);
            writeSimplePattern (root.getChildFile ("Mine").getChildFile ("B.mid"), 3, 4);
            writeSimplePattern (root.getChildFile ("Mine").getChildFile ("Waltz").getChildFile ("C.mid"), 3, 4);
            writeSimplePattern (root.getChildFile ("Mine").getChildFile ("Waltz").getChildFile ("Deep").getChildFile ("D.mid"), 3, 4);
            root.getChildFile ("Empty").createDirectory();

            PatternLibrary lib;
            lib.scan ({}, root);
            expectEquals ((int) lib.categories.size(), 2);   // "My patterns" and "Mine" ("Empty" is skipped)
            expectEquals (lib.categories[0].name, juce::String ("My patterns"));
            expect (lib.categories[0].isUser);
            expectEquals ((int) lib.patterns.size(), 4);
            expectEquals ((int) lib.categories[1].styles.size(), 2);
            expectEquals (lib.styles[(size_t) lib.categories[1].styles[1]].patterns.size(), (size_t) 2);   // C and D
            expectEquals (lib.styles[(size_t) lib.categories[1].styles[0]].info.meter, juce::String ("3/4"));   // from the file
            expectEquals (lib.indexOf (root.getChildFile ("A.mid")), 0);

            root.deleteRecursively();
        }

        beginTest ("Favourites: set, filter, save and load");
        {
            juce::TemporaryFile tmpDir;
            const auto root = tmpDir.getFile();
            writeSimplePattern (root.getChildFile ("A.mid"), 4, 4);
            writeSimplePattern (root.getChildFile ("B.mid"), 4, 4);

            PatternLibrary lib;
            lib.scan ({}, root);
            lib.setFavourite (1, true);
            LibraryFilter f;
            f.favouritesOnly = true;
            expect (lib.visiblePatterns (f) == std::vector<int> { 1 });

            const auto favFile = root.getChildFile ("Favorites.txt");
            expect (lib.saveFavourites (favFile));
            PatternLibrary again;
            again.scan ({}, root);
            again.loadFavourites (favFile);
            expect (again.isFavourite (1) && ! again.isFavourite (0));

            root.deleteRecursively();
        }

        factoryLibrary();
    }

    void factoryLibrary()
    {
        beginTest ("Factory library: scan, meters, readmes, filters");

        const auto root = factoryRoot();
        if (! root.isDirectory())
        {
            logMessage ("  (skipped: RealGuitar factory library not found)");
            return;
        }

        PatternLibrary lib;
        const auto start = juce::Time::getMillisecondCounterHiRes();
        lib.scan (root, {});
        const auto ms = juce::Time::getMillisecondCounterHiRes() - start;

        expectEquals ((int) lib.patterns.size(), 1253);
        expectEquals ((int) lib.categories.size(), root.findChildFiles (juce::File::findDirectories, false).size());

        int withReadme = 0, withMeter = 0, withTempo = 0;
        for (const auto& c : lib.categories)
            withReadme += lib.readmeText ((int) (&c - lib.categories.data())).isNotEmpty() ? 1 : 0;
        for (const auto& s : lib.styles)
        {
            withMeter += s.info.meter.isNotEmpty() ? 1 : 0;
            withTempo += s.info.tempoMin > 0 ? 1 : 0;
        }

        expectEquals (withReadme, (int) lib.categories.size());
        expectEquals (withMeter, (int) lib.styles.size());

        // JazzWaltz has no meter in its name: it comes from the file
        for (const auto& s : lib.styles)
            if (s.folderName.startsWith ("JazzWaltz"))
                expectEquals (s.info.meter, juce::String ("3/4"));

        // Filters: every visible pattern really matches, and the counts add up
        LibraryFilter all;
        expectEquals ((int) lib.visiblePatterns (all).size(), 1253);

        LibraryFilter waltzPick;
        waltzPick.meter = "3/4";
        waltzPick.technique = 'P';
        const auto wp = lib.visiblePatterns (waltzPick);
        expect (! wp.empty());
        for (auto i : wp)
        {
            const auto& st = lib.styles[(size_t) lib.patterns[(size_t) i].style];
            expect (st.info.meter == "3/4" && st.info.techniques.containsChar ('P'), lib.patterns[(size_t) i].name);
        }

        LibraryFilter fast;
        fast.tempo = 280;
        for (auto i : lib.visiblePatterns (fast))
        {
            const auto& st = lib.styles[(size_t) lib.patterns[(size_t) i].style];
            expect (st.info.tempoMin == 0 || (st.info.tempoMin <= 280 && st.info.tempoMax >= 280), st.folderName);
        }

        LibraryFilter text;
        text.text = "funk";
        expect (lib.visiblePatterns (text).size() >= 56);   // the Funk category (56) and FunkyFinger

        logMessage ("  " + juce::String ((int) lib.patterns.size()) + " patterns, " + juce::String ((int) lib.styles.size()) + " styles, "
                    + juce::String ((int) lib.categories.size()) + " categories, " + juce::String (withTempo) + " styles with a tempo range. Meters: "
                    + lib.allMeters().joinIntoString (" ") + ". Feels: " + lib.allFeels().joinIntoString (" ")
                    + ". Scan: " + juce::String (ms, 0) + " ms");
    }
};

static LibraryTests libraryTests;
