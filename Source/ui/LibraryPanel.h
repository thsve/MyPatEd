#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include "model/Library.h"

// The library, shared by all plugin windows in the host (scanned once, rescanned on request)
struct SharedLibrary
{
    SharedLibrary();

    static juce::File factoryFolder();
    static juce::File userFolder();        // Documents\MyPatEd\Patterns
    static juce::File favouritesFile();    // Documents\MyPatEd\Favorites.txt

    void rescan();
    void saveFavourites() const { library.saveFavourites (favouritesFile()); }

    rgpe::PatternLibrary library;
    int version = 0;                       // changes on every rescan
};

// The left panel: search and filters (meter, technique, feel, tempo, favourites), the tree of
// Factory and User patterns, and information about the selected pattern (its style and the
// category's ReadMe). Click (or Up/Down) loads a pattern, double-click loads and plays it.
// Right-click a pattern to add or remove it as a favourite.
class LibraryPanel final : public juce::Component
{
public:
    LibraryPanel();
    ~LibraryPanel() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    std::function<void (const juce::File&, bool play)> onLoad;   // the editor loads the file
    std::function<double()> getHostTempo;                         // for the "Host tempo" filter (0 = unknown)

    void setCurrentFile (const juce::File&);   // highlights it and shows its information
    juce::File adjacent (const juce::File& current, int direction) const;   // previous/next visible pattern
    void rescan();
    void hostTempoChanged();                   // re-filter when the filter follows the host tempo

    // Called by the tree items
    void patternClicked (int patternIndex, bool play);
    void patternRightClicked (int patternIndex);
    void showInfoFor (int category, int style, int pattern);
    bool isCurrent (int patternIndex) const;
    bool passes (int patternIndex) const;
    const rgpe::PatternLibrary& lib() const { return shared->library; }
    bool filterActive() const { return filter.isActive(); }
    bool suppressLoad = false;

private:
    void rebuildFilterMenus();
    void filterChanged();
    void rebuildTree();
    void selectCurrentInTree();

    juce::SharedResourcePointer<SharedLibrary> shared;
    rgpe::LibraryFilter filter;
    bool tempoFollowsHost = false;
    double lastHostTempo = 0.0;
    juce::File currentFile;

    juce::TextEditor searchBox;
    juce::ComboBox meterBox, techniqueBox, feelBox, tempoBox;
    juce::TextButton favouritesButton { juce::String::fromUTF8 ("\xe2\x98\x85 Favorites") };
    juce::TextButton rescanButton { "Rescan" }, folderButton { "Folder" };
    juce::TreeView tree;
    std::unique_ptr<juce::TreeViewItem> root;
    juce::TextEditor info;
    juce::Label countLabel;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LibraryPanel)
};
