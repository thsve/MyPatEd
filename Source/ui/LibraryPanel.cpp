#include "ui/LibraryPanel.h"

#include "ui/PatLookAndFeel.h"

using namespace rgpe;

//==============================================================================
SharedLibrary::SharedLibrary()
{
    rescan();
}

juce::File SharedLibrary::factoryFolder()
{
    return juce::File ("C:\\Program Files (x86)\\MusicLab\\RealGuitar 6\\Loops\\Pattern Library");
}

juce::File SharedLibrary::userFolder()
{
    return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("MyPatEd").getChildFile ("Patterns");
}

juce::File SharedLibrary::favouritesFile()
{
    return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("MyPatEd").getChildFile ("Favorites.txt");
}

void SharedLibrary::rescan()
{
    library.scan (factoryFolder(), userFolder());
    library.loadFavourites (favouritesFile());
    ++version;
}

//==============================================================================
namespace
{
    class PatternItem final : public juce::TreeViewItem
    {
    public:
        PatternItem (LibraryPanel& p, int i) : panel (p), index (i) {}

        bool mightContainSubItems() override { return false; }
        int getItemHeight() const override { return 20; }
        juce::String getUniqueName() const override { return "p" + juce::String (index); }

        void paintItem (juce::Graphics& g, int width, int height) override
        {
            if (isSelected())
            {
                g.setColour (palette::accent.withAlpha (0.22f));
                g.fillRoundedRectangle (0.0f, 0.0f, (float) width, (float) height, 3.0f);
            }

            const auto& lib = panel.lib();
            const bool fav = lib.isFavourite (index);
            g.setFont (juce::FontOptions (13.0f));
            g.setColour (panel.isCurrent (index) ? palette::accent : palette::text);
            g.drawText ((fav ? juce::String::fromUTF8 ("\xe2\x98\x85 ") : juce::String()) + lib.patterns[(size_t) index].name,
                        4, 0, width - 6, height, juce::Justification::centredLeft, true);
        }

        void itemClicked (const juce::MouseEvent& e) override
        {
            if (e.mods.isPopupMenu())
                panel.patternRightClicked (index);
        }

        void itemDoubleClicked (const juce::MouseEvent&) override  { panel.patternClicked (index, true); }

        void itemSelectionChanged (bool isNowSelected) override
        {
            if (isNowSelected && ! panel.suppressLoad)
                panel.patternClicked (index, false);
        }

        const int index;

    private:
        LibraryPanel& panel;
    };

    // A section (Factory / User), a category or a style
    class GroupItem final : public juce::TreeViewItem
    {
    public:
        enum class Kind { section, category, style };

        GroupItem (LibraryPanel& p, Kind k, int idx, bool userSection = false)
            : panel (p), kind (k), index (idx), user (userSection) {}

        bool mightContainSubItems() override { return true; }
        int getItemHeight() const override { return kind == Kind::section ? 22 : 20; }
        juce::String getUniqueName() const override
        {
            return (kind == Kind::section ? "x" : (kind == Kind::category ? "c" : "s")) + juce::String (index) + (user ? "u" : "");
        }

        int count() const
        {
            const auto& lib = panel.lib();
            int n = 0;
            auto countStyle = [&] (int s) { for (auto p : lib.styles[(size_t) s].patterns) n += panel.passes (p) ? 1 : 0; };

            if (kind == Kind::style)
                countStyle (index);
            else if (kind == Kind::category)
                for (auto s : lib.categories[(size_t) index].styles) countStyle (s);
            else
                for (const auto& c : lib.categories)
                    if (c.isUser == user)
                        for (auto s : c.styles) countStyle (s);
            return n;
        }

        void paintItem (juce::Graphics& g, int width, int height) override
        {
            if (isSelected())
            {
                g.setColour (palette::accent.withAlpha (0.15f));
                g.fillRoundedRectangle (0.0f, 0.0f, (float) width, (float) height, 3.0f);
            }

            const auto& lib = panel.lib();
            juce::String name;
            if (kind == Kind::section)
                name = user ? "User patterns" : "Factory library";
            else if (kind == Kind::category)
                name = lib.categories[(size_t) index].name;
            else
                name = lib.styles[(size_t) index].folderName;

            g.setFont (juce::FontOptions (kind == Kind::style ? 12.5f : 13.0f, kind == Kind::style ? juce::Font::plain : juce::Font::bold));
            g.setColour (kind == Kind::section ? palette::textDim : palette::text);
            auto r = juce::Rectangle<int> (4, 0, width - 6, height);
            g.drawText (kind == Kind::section ? name.toUpperCase() : name, r.withTrimmedRight (34), juce::Justification::centredLeft, true);
            g.setColour (palette::textDim);
            g.setFont (juce::FontOptions (11.0f));
            g.drawText (juce::String (count()), r, juce::Justification::centredRight, false);
        }

        void itemOpennessChanged (bool isNowOpen) override
        {
            if (isNowOpen && getNumSubItems() == 0)
                build();
        }

        void itemSelectionChanged (bool isNowSelected) override
        {
            if (isNowSelected && kind != Kind::section)
                panel.showInfoFor (kind == Kind::category ? index : panel.lib().styles[(size_t) index].category,
                                   kind == Kind::style ? index : -1, -1);
        }

        void build()
        {
            const auto& lib = panel.lib();

            auto addPatterns = [&] (int s)
            {
                for (auto p : lib.styles[(size_t) s].patterns)
                    if (panel.passes (p))
                        addSubItem (new PatternItem (panel, p));
            };

            if (kind == Kind::style)
                addPatterns (index);
            else if (kind == Kind::category)
            {
                for (auto s : lib.categories[(size_t) index].styles)
                {
                    if (lib.styles[(size_t) s].folderName.isEmpty())   // files directly in the category folder
                        addPatterns (s);
                    else if (auto item = std::make_unique<GroupItem> (panel, Kind::style, s); item->count() > 0)
                        addSubItem (item.release());
                }
            }
            else
            {
                for (size_t c = 0; c < lib.categories.size(); ++c)
                    if (lib.categories[c].isUser == user)
                        if (auto item = std::make_unique<GroupItem> (panel, Kind::category, (int) c); item->count() > 0)
                            addSubItem (item.release());
            }

            if (panel.filterActive())   // filtered: show every match
                for (int i = 0; i < getNumSubItems(); ++i)
                    getSubItem (i)->setOpen (true);
        }

        const Kind kind;
        const int index;
        const bool user;

    private:
        LibraryPanel& panel;
    };

    class RootItem final : public juce::TreeViewItem
    {
    public:
        bool mightContainSubItems() override { return true; }
        void paintItem (juce::Graphics&, int, int) override {}
    };

    juce::TreeViewItem* findItem (juce::TreeViewItem* item, const juce::String& uniqueName)
    {
        if (item->getUniqueName() == uniqueName)
            return item;

        for (int i = 0; i < item->getNumSubItems(); ++i)
            if (auto* found = findItem (item->getSubItem (i), uniqueName))
                return found;

        return nullptr;
    }

    void setupCombo (juce::ComboBox& box, juce::Component& parent, const juce::String& tip)
    {
        box.setTooltip (tip);
        parent.addAndMakeVisible (box);
    }
}

//==============================================================================
LibraryPanel::LibraryPanel()
{
    searchBox.setTextToShowWhenEmpty ("Search", palette::textDim);
    searchBox.setTooltip ("Find patterns by name, style or category");
    searchBox.onTextChange = [this] { filter.text = searchBox.getText().trim(); filterChanged(); };
    addAndMakeVisible (searchBox);

    setupCombo (meterBox, *this, "Meter (time signature)");
    setupCombo (techniqueBox, *this, "Technique: strum, pick, or bass and chord");
    setupCombo (feelBox, *this, "Rhythm feel: 4th, 8th, 16th, 8th triplets (8T), 16th triplets (16T)");
    setupCombo (tempoBox, *this, "Only styles made for this tempo. Host tempo follows the song");

    meterBox.onChange = [this]
    {
        filter.meter = meterBox.getSelectedId() > 1 ? meterBox.getText() : juce::String();
        filterChanged();
    };
    techniqueBox.onChange = [this]
    {
        static const juce::juce_wchar letters[] = { 0, 0, 'S', 'P', 'B' };
        filter.technique = letters[juce::jlimit (0, 4, techniqueBox.getSelectedId())];
        filterChanged();
    };
    feelBox.onChange = [this]
    {
        filter.feel = feelBox.getSelectedId() > 1 ? feelBox.getText() : juce::String();
        filterChanged();
    };
    tempoBox.onChange = [this]
    {
        const int id = tempoBox.getSelectedId();
        tempoFollowsHost = id == 2;
        filter.tempo = id >= 3 ? 40 + 20 * (id - 2) : 0;   // id 3 = 60 BPM, 4 = 80, ...
        lastHostTempo = 0.0;
        if (tempoFollowsHost)
            hostTempoChanged();
        else
            filterChanged();
    };

    favouritesButton.setClickingTogglesState (true);
    favouritesButton.setTooltip ("Show only your favorites (right-click a pattern to add or remove it)");
    favouritesButton.onClick = [this] { filter.favouritesOnly = favouritesButton.getToggleState(); filterChanged(); };
    addAndMakeVisible (favouritesButton);

    rescanButton.setTooltip ("Read the folders again (after adding or removing pattern files)");
    rescanButton.onClick = [this] { rescan(); };
    addAndMakeVisible (rescanButton);

    folderButton.setTooltip ("Open your pattern folder (Documents\\MyPatEd\\Patterns) in Explorer");
    folderButton.onClick = []
    {
        auto f = SharedLibrary::userFolder();
        f.createDirectory();
        f.startAsProcess();
    };
    addAndMakeVisible (folderButton);

    tree.setRootItemVisible (false);
    tree.setDefaultOpenness (false);
    tree.setIndentSize (14);
    tree.setColour (juce::TreeView::backgroundColourId, palette::well);
    tree.setColour (juce::TreeView::linesColourId, palette::outline);
    tree.setColour (juce::TreeView::selectedItemBackgroundColourId, juce::Colours::transparentBlack);
    addAndMakeVisible (tree);

    info.setMultiLine (true, true);
    info.setReadOnly (true);
    info.setScrollbarsShown (true);
    info.setCaretVisible (false);
    info.setFont (juce::FontOptions (12.0f));
    info.setColour (juce::TextEditor::textColourId, palette::textDim);
    addAndMakeVisible (info);

    countLabel.setFont (juce::FontOptions (11.0f));
    countLabel.setColour (juce::Label::textColourId, palette::textDim);
    countLabel.setJustificationType (juce::Justification::centredRight);
    addAndMakeVisible (countLabel);

    rebuildFilterMenus();
    rebuildTree();
}

LibraryPanel::~LibraryPanel()
{
    tree.setRootItem (nullptr);
}

//==============================================================================
void LibraryPanel::rebuildFilterMenus()
{
    const auto& l = shared->library;

    meterBox.clear (juce::dontSendNotification);
    meterBox.addItem ("Any meter", 1);
    meterBox.addItemList (l.allMeters(), 2);
    meterBox.setSelectedId (1, juce::dontSendNotification);

    techniqueBox.clear (juce::dontSendNotification);
    techniqueBox.addItem ("Any technique", 1);
    techniqueBox.addItem ("Strum", 2);
    techniqueBox.addItem ("Pick", 3);
    techniqueBox.addItem ("Bass & chord", 4);
    techniqueBox.setSelectedId (1, juce::dontSendNotification);

    feelBox.clear (juce::dontSendNotification);
    feelBox.addItem ("Any feel", 1);
    feelBox.addItemList (l.allFeels(), 2);
    feelBox.setSelectedId (1, juce::dontSendNotification);

    tempoBox.clear (juce::dontSendNotification);
    tempoBox.addItem ("Any tempo", 1);
    tempoBox.addItem ("Host tempo", 2);
    for (int bpm = 60; bpm <= 240; bpm += 20)
        tempoBox.addItem (juce::String (bpm) + " BPM", 2 + (bpm - 40) / 20);
    tempoBox.setSelectedId (1, juce::dontSendNotification);

    filter = {};
    filter.text = searchBox.getText().trim();
    filter.favouritesOnly = favouritesButton.getToggleState();
    tempoFollowsHost = false;
}

bool LibraryPanel::passes (int patternIndex) const
{
    return shared->library.matches (patternIndex, filter);
}

bool LibraryPanel::isCurrent (int patternIndex) const
{
    return patternIndex >= 0 && patternIndex < (int) shared->library.patterns.size()
        && shared->library.patterns[(size_t) patternIndex].file == currentFile;
}

void LibraryPanel::filterChanged()
{
    rebuildTree();
}

void LibraryPanel::rebuildTree()
{
    tree.setRootItem (nullptr);
    root = std::make_unique<RootItem>();

    const auto& l = shared->library;
    bool hasFactory = false, hasUser = false;
    for (const auto& c : l.categories)
        (c.isUser ? hasUser : hasFactory) = true;

    if (hasFactory)
        root->addSubItem (new GroupItem (*this, GroupItem::Kind::section, 0, false));
    if (hasUser)
        root->addSubItem (new GroupItem (*this, GroupItem::Kind::section, 1, true));

    tree.setRootItem (root.get());

    for (int i = 0; i < root->getNumSubItems(); ++i)
        root->getSubItem (i)->setOpen (true);

    const auto visible = l.visiblePatterns (filter);
    countLabel.setText (juce::String ((int) visible.size()) + (visible.size() == 1 ? " pattern" : " patterns"), juce::dontSendNotification);

    if (l.patterns.empty())
        info.setText ("No patterns found. The factory library is expected in\n" + SharedLibrary::factoryFolder().getFullPathName()
                      + "\nand your own patterns in\n" + SharedLibrary::userFolder().getFullPathName(), false);

    selectCurrentInTree();
}

void LibraryPanel::selectCurrentInTree()
{
    const auto& l = shared->library;
    const int p = l.indexOf (currentFile);
    if (p < 0 || ! passes (p) || root == nullptr)
        return;

    // Open the path down to the pattern: section, category, style
    const auto& st = l.styles[(size_t) l.patterns[(size_t) p].style];
    const bool user = l.categories[(size_t) st.category].isUser;

    const juce::ScopedValueSetter<bool> guard (suppressLoad, true);

    if (auto* section = findItem (root.get(), "x" + juce::String (user ? 1 : 0) + (user ? "u" : "")))
    {
        section->setOpen (true);
        if (auto* cat = findItem (section, "c" + juce::String (st.category)))
        {
            cat->setOpen (true);
            if (auto* style = findItem (cat, "s" + juce::String (l.patterns[(size_t) p].style)))
                style->setOpen (true);
        }
    }

    if (auto* item = findItem (root.get(), "p" + juce::String (p)))
    {
        item->setSelected (true, true);
        tree.scrollToKeepItemVisible (item);
    }

    showInfoFor (st.category, l.patterns[(size_t) p].style, p);
}

void LibraryPanel::setCurrentFile (const juce::File& file)
{
    if (file == currentFile)
        return;

    currentFile = file;
    selectCurrentInTree();
    tree.repaint();
}

juce::File LibraryPanel::adjacent (const juce::File& current, int direction) const
{
    const auto& l = shared->library;
    const auto visible = l.visiblePatterns (filter);
    if (visible.empty())
        return {};

    const int p = l.indexOf (current);
    const auto it = std::find (visible.begin(), visible.end(), p);

    if (it == visible.end())
        return l.patterns[(size_t) (direction > 0 ? visible.front() : visible.back())].file;

    const auto pos = (int) (it - visible.begin());
    const auto n = (int) visible.size();
    return l.patterns[(size_t) (((pos + direction) % n + n) % n)].file;
}

void LibraryPanel::rescan()
{
    shared->rescan();
    rebuildTree();
}

void LibraryPanel::hostTempoChanged()
{
    if (! tempoFollowsHost || ! getHostTempo)
        return;

    const double bpm = getHostTempo();
    if (bpm <= 0.0 || std::abs (bpm - lastHostTempo) < 0.5)
        return;

    lastHostTempo = bpm;
    filter.tempo = juce::roundToInt (bpm);
    filterChanged();
}

//==============================================================================
void LibraryPanel::patternClicked (int patternIndex, bool play)
{
    if (onLoad && patternIndex >= 0 && patternIndex < (int) shared->library.patterns.size())
        onLoad (shared->library.patterns[(size_t) patternIndex].file, play);
}

void LibraryPanel::patternRightClicked (int patternIndex)
{
    const bool fav = shared->library.isFavourite (patternIndex);
    juce::PopupMenu m;
    m.addItem (1, fav ? "Remove from favorites" : "Add to favorites");
    m.addItem (2, "Show in Explorer");

    m.showMenuAsync (juce::PopupMenu::Options(), [this, patternIndex, fav, safe = juce::Component::SafePointer (this)] (int id)
    {
        if (safe == nullptr)
            return;

        if (id == 1)
        {
            shared->library.setFavourite (patternIndex, ! fav);
            shared->saveFavourites();
            if (filter.favouritesOnly)
                filterChanged();
            tree.repaint();
        }
        else if (id == 2)
        {
            shared->library.patterns[(size_t) patternIndex].file.revealToUser();
        }
    });
}

void LibraryPanel::showInfoFor (int category, int style, int pattern)
{
    const auto& l = shared->library;
    if (category < 0 || category >= (int) l.categories.size())
        return;

    juce::String text;

    if (pattern >= 0)
        text << l.patterns[(size_t) pattern].name << "\n";

    if (style >= 0)
    {
        const auto& st = l.styles[(size_t) style];
        if (st.folderName.isNotEmpty())
            text << st.folderName << "\n";
        if (const auto d = describe (st.info); d.isNotEmpty())
            text << d << "\n";
    }

    if (const auto readme = l.readmeText (category); readme.isNotEmpty())
        text << (text.isEmpty() ? "" : "\n") << readme;

    info.setText (text, false);
    info.moveCaretToTop (false);
}

//==============================================================================
void LibraryPanel::paint (juce::Graphics& g)
{
    drawPanel (g, getLocalBounds().toFloat());
    drawPanelTitle (g, getLocalBounds().toFloat(), "LIBRARY");
}

void LibraryPanel::resized()
{
    auto r = getLocalBounds().reduced (8).withTrimmedTop (18);

    searchBox.setBounds (r.removeFromTop (24));
    r.removeFromTop (4);

    auto row = r.removeFromTop (24);
    meterBox.setBounds (row.removeFromLeft (row.getWidth() / 2 - 2));
    techniqueBox.setBounds (row.withTrimmedLeft (4));
    r.removeFromTop (4);

    row = r.removeFromTop (24);
    feelBox.setBounds (row.removeFromLeft (row.getWidth() / 2 - 2));
    tempoBox.setBounds (row.withTrimmedLeft (4));
    r.removeFromTop (4);

    row = r.removeFromTop (26);
    const int w = row.getWidth();
    favouritesButton.setBounds (row.removeFromLeft (w * 45 / 100));
    folderButton.setBounds (row.removeFromRight (w * 27 / 100));
    rescanButton.setBounds (row);
    r.removeFromTop (4);

    info.setBounds (r.removeFromBottom (juce::jlimit (70, 140, r.getHeight() / 4)));
    r.removeFromBottom (2);
    countLabel.setBounds (r.removeFromBottom (16));
    tree.setBounds (r);
}
