#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include "ui/EditContext.h"
#include "ui/StrokeGrid.h"

// Riffer's velocity lane, under the stroke grid and lined up with it.
// Drag a bar to set its velocity (the other selected strokes follow by the same amount); with the
// Draw tool, drag across to draw velocities. Shift: steps of 10. Wheel: selected strokes +-1 (+-10).
class VelocityLane final : public juce::Component
{
public:
    VelocityLane (rgpe::EditContext&, StrokeGrid&);

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

private:
    float xFor (double tick) const;                 // in this component
    juce::Rectangle<float> barRect (const rgpe::Stroke&) const;
    juce::Rectangle<float> laneArea() const;
    int velocityAt (float y, bool coarse) const;
    int barAt (float x) const;                      // stroke index, or -1

    rgpe::EditContext& ctx;
    StrokeGrid& grid;

    bool dragging = false, drawing = false;
    int anchor = -1;
    rgpe::EditableRiff dragStart;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VelocityLane)
};

// Riffer's thumbnail: the whole pattern in small, with the visible part as a frame.
// Drag the frame to scroll, drag its edges to zoom, click elsewhere to jump there, double-click to
// see the whole pattern.
class Overview final : public juce::Component
{
public:
    Overview (rgpe::EditContext&, StrokeGrid&);

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;

private:
    juce::Rectangle<float> area() const;
    float xFor (double tick) const;
    double tickFor (float x) const;
    juce::Rectangle<float> frame() const;

    rgpe::EditContext& ctx;
    StrokeGrid& grid;

    enum class Mode { none, move, left, right } mode = Mode::none;
    double downStart = 0.0, downLength = 0.0, downTick = 0.0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Overview)
};
