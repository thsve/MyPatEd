#include "model/Library.h"

#include <algorithm>

#include "model/PatternFile.h"

namespace rgpe
{
    namespace
    {
        const juce::StringArray feels { "4th", "8th", "16th", "8T", "16T" };

        bool isMeterToken (const juce::String& t)
        {
            return t.containsChar ('\'')
                && t.upToFirstOccurrenceOf ("'", false, false).containsOnly ("0123456789")
                && t.fromFirstOccurrenceOf ("'", false, false).containsOnly ("0123456789")
                && t.length() >= 3;
        }

        bool isTempoToken (const juce::String& t)
        {
            const auto a = t.upToFirstOccurrenceOf ("-", false, false);
            const auto b = t.fromFirstOccurrenceOf ("-", false, false);
            return t.containsChar ('-') && a.isNotEmpty() && b.isNotEmpty() && a.containsOnly ("0123456789") && b.containsOnly ("0123456789");
        }

        bool isTechniqueToken (const juce::String& t)
        {
            return t.isNotEmpty() && t.length() <= 5 && t.containsOnly ("SPB,") && t.containsAnyOf ("SPB");
        }

        juce::Array<juce::File> sortedChildren (const juce::File& dir, int type, const juce::String& pattern, bool recursive = false)
        {
            auto files = dir.findChildFiles (type, recursive, pattern);
            std::sort (files.begin(), files.end(), [] (const juce::File& a, const juce::File& b)
            {
                return a.getFileName().compareNatural (b.getFileName()) < 0;
            });
            return files;
        }
    }

    //==========================================================================
    StyleInfo parseStyleName (const juce::String& folderName)
    {
        StyleInfo info;
        juce::StringArray tokens, nameParts;
        tokens.addTokens (folderName, "_", {});
        tokens.removeEmptyStrings();

        for (const auto& t : tokens)
        {
            if (info.meter.isEmpty() && isMeterToken (t))
                info.meter = t.replaceCharacter ('\'', '/');
            else if (info.tempoMin == 0 && isTempoToken (t))
            {
                info.tempoMin = t.upToFirstOccurrenceOf ("-", false, false).getIntValue();
                info.tempoMax = t.fromFirstOccurrenceOf ("-", false, false).getIntValue();
            }
            else if (info.feel.isEmpty() && feels.contains (t))
                info.feel = t;
            else if (info.techniques.isEmpty() && isTechniqueToken (t))
                info.techniques = t.removeCharacters (",");
            else
                nameParts.add (t);
        }

        info.name = nameParts.joinIntoString (" ");
        return info;
    }

    juce::String techniqueName (juce::juce_wchar letter)
    {
        switch (letter)
        {
            case 'S': return "Strum";
            case 'P': return "Pick";
            case 'B': return "Bass & chord";
            default:  return {};
        }
    }

    juce::String describe (const StyleInfo& info)
    {
        juce::StringArray parts;
        if (info.meter.isNotEmpty())
            parts.add (info.meter);

        juce::StringArray tech;
        for (auto c : info.techniques)
            tech.add (techniqueName (c));
        if (! tech.isEmpty())
            parts.add (tech.joinIntoString (" + "));

        if (info.feel.isNotEmpty())
            parts.add (info.feel);
        if (info.tempoMin > 0)
            parts.add (juce::String (info.tempoMin) + "-" + juce::String (info.tempoMax) + " BPM");

        return parts.joinIntoString (juce::String::fromUTF8 ("  \xc2\xb7  "));
    }

    bool LibraryFilter::isActive() const noexcept
    {
        return text.isNotEmpty() || meter.isNotEmpty() || technique != 0 || feel.isNotEmpty() || tempo > 0 || favouritesOnly;
    }

    //==========================================================================
    void PatternLibrary::scan (const juce::File& factoryRoot, const juce::File& userRoot)
    {
        categories.clear();
        styles.clear();
        patterns.clear();

        if (factoryRoot.isDirectory())
            scanRoot (factoryRoot, false);

        if (userRoot.isDirectory())
            scanRoot (userRoot, true);
    }

    void PatternLibrary::scanRoot (const juce::File& root, bool isUser)
    {
        auto addStyle = [this] (int category, const juce::File& folder, const juce::String& folderName,
                                const juce::Array<juce::File>& files)
        {
            if (files.isEmpty())
                return;

            LibraryStyle st;
            st.folderName = folderName;
            st.folder = folder;
            st.info = parseStyleName (folderName);
            st.category = category;

            for (const auto& f : files)
            {
                st.patterns.push_back ((int) patterns.size());
                patterns.push_back ({ f, f.getFileNameWithoutExtension(), (int) styles.size() });
            }

            // No meter in the name: take the first pattern's time signature
            if (st.info.meter.isEmpty())
            {
                const auto r = readPattern (files.getFirst());
                if (r.ok)
                    st.info.meter = juce::String (r.riff.timeSigNumerator) + "/" + juce::String (r.riff.timeSigDenominator);
            }

            categories[(size_t) category].styles.push_back ((int) styles.size());
            styles.push_back (st);
        };

        auto addCategory = [this, isUser] (const juce::String& name, const juce::File& folder)
        {
            LibraryCategory c;
            c.name = name;
            c.folder = folder;
            c.isUser = isUser;
            const auto readmes = folder.findChildFiles (juce::File::findFiles, false, "*ReadMe*.txt");
            if (! readmes.isEmpty())
                c.readme = readmes.getFirst();
            categories.push_back (c);
            return (int) categories.size() - 1;
        };

        // User files directly in the root
        if (isUser)
        {
            const auto loose = sortedChildren (root, juce::File::findFiles, "*.mid");
            if (! loose.isEmpty())
                addStyle (addCategory ("My patterns", root), root, {}, loose);
        }

        for (const auto& catDir : sortedChildren (root, juce::File::findDirectories, "*"))
        {
            const int cat = addCategory (catDir.getFileName(), catDir);

            // Patterns directly in the category folder (user folders) form a style of their own
            addStyle (cat, catDir, {}, sortedChildren (catDir, juce::File::findFiles, "*.mid"));

            for (const auto& styleDir : sortedChildren (catDir, juce::File::findDirectories, "*"))
                addStyle (cat, styleDir, styleDir.getFileName(), sortedChildren (styleDir, juce::File::findFiles, "*.mid", true));

            if (categories.back().styles.empty())
                categories.pop_back();
        }
    }

    bool PatternLibrary::matches (int patternIndex, const LibraryFilter& f) const
    {
        if (patternIndex < 0 || patternIndex >= (int) patterns.size())
            return false;

        const auto& p = patterns[(size_t) patternIndex];
        const auto& st = styles[(size_t) p.style];
        const auto& info = st.info;

        if (f.favouritesOnly && ! isFavourite (patternIndex))
            return false;

        if (f.meter.isNotEmpty() && info.meter != f.meter)
            return false;

        if (f.technique != 0)
        {
            // Style letters, else the pattern's own prefix (S01, P07, B12)
            const auto letters = info.techniques.isNotEmpty() ? info.techniques : p.name.substring (0, 1).toUpperCase();
            if (! letters.containsChar (f.technique))
                return false;
        }

        if (f.feel.isNotEmpty() && ! info.feel.equalsIgnoreCase (f.feel))
            return false;

        if (f.tempo > 0 && info.tempoMin > 0 && (f.tempo < info.tempoMin || f.tempo > info.tempoMax))
            return false;

        if (f.text.isNotEmpty())
        {
            const auto& cat = categories[(size_t) st.category];
            if (! p.name.containsIgnoreCase (f.text) && ! st.folderName.containsIgnoreCase (f.text)
                && ! info.name.containsIgnoreCase (f.text) && ! cat.name.containsIgnoreCase (f.text))
                return false;
        }

        return true;
    }

    int PatternLibrary::indexOf (const juce::File& file) const
    {
        for (size_t i = 0; i < patterns.size(); ++i)
            if (patterns[i].file == file)
                return (int) i;

        return -1;
    }

    juce::String PatternLibrary::readmeText (int category) const
    {
        if (category < 0 || category >= (int) categories.size() || ! categories[(size_t) category].readme.existsAsFile())
            return {};

        return categories[(size_t) category].readme.loadFileAsString().replace ("\r\n", "\n").replace ("\t", "  ").trim();
    }

    std::vector<int> PatternLibrary::visiblePatterns (const LibraryFilter& f) const
    {
        std::vector<int> v;
        for (const auto& c : categories)
            for (auto s : c.styles)
                for (auto p : styles[(size_t) s].patterns)
                    if (matches (p, f))
                        v.push_back (p);
        return v;
    }

    bool PatternLibrary::isFavourite (int patternIndex) const
    {
        return patternIndex >= 0 && patternIndex < (int) patterns.size()
            && favourites.count (patterns[(size_t) patternIndex].file.getFullPathName()) > 0;
    }

    void PatternLibrary::setFavourite (int patternIndex, bool favourite)
    {
        if (patternIndex < 0 || patternIndex >= (int) patterns.size())
            return;

        const auto path = patterns[(size_t) patternIndex].file.getFullPathName();
        if (favourite)
            favourites.insert (path);
        else
            favourites.erase (path);
    }

    void PatternLibrary::loadFavourites (const juce::File& file)
    {
        favourites.clear();
        juce::StringArray lines;
        file.readLines (lines);
        for (const auto& l : lines)
            if (l.trim().isNotEmpty())
                favourites.insert (l.trim());
    }

    bool PatternLibrary::saveFavourites (const juce::File& file) const
    {
        juce::StringArray lines;
        for (const auto& f : favourites)
            lines.add (f);

        file.getParentDirectory().createDirectory();
        return file.replaceWithText (lines.joinIntoString ("\r\n") + "\r\n");
    }

    juce::StringArray PatternLibrary::allMeters() const
    {
        juce::StringArray m;
        for (const auto& s : styles)
            if (s.info.meter.isNotEmpty())
                m.addIfNotAlreadyThere (s.info.meter);

        std::sort (m.begin(), m.end(), [] (const juce::String& a, const juce::String& b)
        {
            const int da = a.fromFirstOccurrenceOf ("/", false, false).getIntValue(), db = b.fromFirstOccurrenceOf ("/", false, false).getIntValue();
            return da != db ? da < db : a.getIntValue() < b.getIntValue();
        });
        return m;
    }

    juce::StringArray PatternLibrary::allFeels() const
    {
        juce::StringArray result;
        for (const auto& f : feels)
            for (const auto& s : styles)
                if (s.info.feel == f)
                {
                    result.add (f);
                    break;
                }
        return result;
    }
}
