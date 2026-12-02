#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include "ui/EditContext.h"
#include "ui/StrokeGrid.h"

// Riffer's chord track, above the stroke grid and lined up with it. The chords are sent to
// RealGuitar while the pattern plays (a chord played into the track takes over while it's held).
//  - Double-click an empty place: add a chord (until the next chord or the end of the bar)
//  - Click a chord to select it, drag it to move, drag its right edge to resize
//  - Double-click a chord, or right-click: the chord picker (type a symbol like Am7/G, or pick
//    root, type and bass), delete, copy to the next bar, transpose
//  - Delete / Backspace deletes the selected chord
//  - Right-click anywhere: transpose all chords up / down a semitone
// On the left: the key and scale of the pattern (a new tonic transposes the chords).
// With a key, each chord shows its degree (I, vi, V7 ...); chords outside the key are amber,
// and the chord picker offers the key's own chords.
// A combo box look with its own menu: ComboBox ticks only its selected item, and this box shows
// a short name ("Am harm") that is not an item, while the menu ticks the tonic and the scale.
class MenuBox final : public juce::ComboBox
{
public:
    std::function<juce::PopupMenu()> getMenu;
    std::function<void (int result)> onResult;

    void showPopup() override
    {
        auto menu = getMenu ? getMenu() : juce::PopupMenu();
        menu.setLookAndFeel (&getLookAndFeel());
        menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMinimumWidth (getWidth()),
                            [safe = juce::Component::SafePointer<MenuBox> (this)] (int result)
                            {
                                if (safe == nullptr)
                                    return;
                                safe->hidePopup();
                                if (result != 0 && safe->onResult)
                                    safe->onResult (result);
                            });
    }
};

class ChordLane final : public juce::Component,
                        public juce::SettableTooltipClient
{
public:
    ChordLane (rgpe::EditContext&, StrokeGrid&);

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    bool keyPressed (const juce::KeyPress&) override;

    void update();   // after the riff changed

    bool flats() const;   // name chords with flats (the key has flats)

    std::function<void()> onEditBanks;   // opens the chord bank editor (the picker's Edit button, the menu)

    // The chord picker for chord `index` (nullptr if there's none); openPicker shows it in a call-out
    std::unique_ptr<juce::Component> makePicker (int index);
    int keyIndex() const; // 0..23 (see Chords.h), -1 = no key

private:
    juce::Rectangle<float> laneArea() const;
    float xFor (double tick) const;
    double tickFor (float x) const;
    juce::Rectangle<float> chordRect (const rgpe::ChordEvent&) const;
    int chordAt (juce::Point<float>) const;
    void addChordAt (float x);
    void openPicker (int index);
    void showMenu (int index, float x);
    juce::PopupMenu keyMenu() const;   // a submenu per tonic, the current tonic and scale ticked

    rgpe::EditContext& ctx;
    StrokeGrid& grid;

    MenuBox keyBox;
    bool updating = false;

    int& selected;   // ctx.selectedChord: shared with the stroke grid's chord shape
    enum class Drag { none, move, resize } drag = Drag::none;
    rgpe::EditableRiff dragStart;
    float downX = 0.0f;
    bool moved = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ChordLane)
};
