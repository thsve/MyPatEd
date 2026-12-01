#pragma once

#include <map>

#include <juce_gui_basics/juce_gui_basics.h>

#include "model/TabLayout.h"
#include "ui/EditContext.h"
#include "ui/StrokeGrid.h"

// The Tab view (Riffer's tablature mode): the same strokes as the Strokes view, shown on six
// strings with the frets RealGuitar plays for the chord lane's chord (the voicing of phase 5).
// String and bass strokes are one fret; strums are the chord's frets in a column, with the usual
// pick signs (down / up), muted strums as x. Without a chord the strings are shown without frets.
// It shares zoom, scroll and selection with the Strokes view. Click selects and plays, Ctrl/Shift
// add, drag a box to select, drag to move in time, Erase deletes, right-click opens the menu.
class TabView final : public juce::Component
{
public:
    TabView (rgpe::EditContext&, StrokeGrid& view);

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

    std::function<void()> onContextMenu;

    static constexpr int labelWidth = StrokeGrid::labelWidth, rulerHeight = StrokeGrid::rulerHeight;

private:
    juce::Rectangle<float> area() const;
    float rowHeight() const;
    float stringY (int string) const;
    float xFor (double tick) const;
    double tickFor (float x) const;
    rgpe::StrokeTab layoutOf (const rgpe::Stroke&);
    juce::Rectangle<float> markRect (const rgpe::Stroke&, int string) const;
    juce::Rectangle<float> strokeBounds (const rgpe::Stroke&);
    int strokeAt (juce::Point<float>);

    rgpe::EditContext& ctx;
    StrokeGrid& view;
    std::map<int, rgpe::GuitarVoicing> voicingCache;
    int cacheBankVersion = -1;

    enum class Drag { none, move, lasso, erase } drag = Drag::none;
    rgpe::EditableRiff dragStart;
    rgpe::Riff before;
    int anchor = -1;
    juce::Point<float> downPos;
    bool moved = false;
    juce::Rectangle<float> lasso;
    std::vector<char> lassoBase;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TabView)
};
