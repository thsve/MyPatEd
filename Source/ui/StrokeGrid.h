#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <map>

#include "ui/EditContext.h"

// The stroke grid: row labels on the left, a bar ruler on top, one row per stroke type.
// Tools: Select (click, Ctrl-click, rubber band, move, Alt-drag copies, Shift-drag changes the row
// only, drag the right edge to resize, double-click an empty cell to draw, Ctrl+Alt-click splits),
// Strum (drag up = down strum, down = up strum; Shift muted, Alt slow, Ctrl top), Split, Glue,
// Erase, Draw (click or drag), Mute. Drag in the ruler sets the loop area (double-click clears it).
// Ctrl+wheel zooms, the wheel scrolls. Right-click opens the editor's menu (onContextMenu).
class StrokeGrid final : public juce::Component
{
public:
    explicit StrokeGrid (rgpe::EditContext&);

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

    // View: which part of the pattern is shown
    double getViewStart() const noexcept   { return viewStart; }
    double getViewLength() const noexcept;
    void setViewStart (double tick);
    void setView (double startTick, double lengthTicks);   // scroll and zoom at once (overview)
    void zoomBy (double factor, double aroundTick);
    void zoomToFit();
    double getViewCentre() const noexcept  { return viewStart + getViewLength() * 0.5; }
    std::function<void()> onViewChanged;
    std::function<void()> onContextMenu;

    // Mapping, for the velocity lane and the overview (they line up with the grid)
    float xForTick (double tick) const;
    double tickForX (float x) const;
    juce::Rectangle<float> gridBounds() const;

    void riffChanged();                    // after any change of the riff (length, rows)

    static constexpr int labelWidth = 100, rulerHeight = 18;

private:
    enum class Drag { none, move, resize, draw, lasso, erase, strum, loopArea };

    float rowHeight() const;
    int rowForY (float y) const;
    bool clickTool (const juce::MouseEvent&, int hit);   // Split, Glue, Mute: true if handled
    juce::Rectangle<float> strokeRect (const rgpe::Stroke&) const;
    int strokeAt (juce::Point<float>) const;
    bool onRightEdge (int index, juce::Point<float>) const;
    void clampView();
    void eraseAt (juce::Point<float>);
    void preview (int note);
    void startDrawing (const juce::MouseEvent&);

    rgpe::EditContext& ctx;

    double zoom = 1.0;          // 1 = the whole pattern fits
    double viewStart = 0.0;     // ticks

    // Current gesture
    Drag drag = Drag::none;
    rgpe::EditableRiff dragStart;   // snapshot at mouse-down
    rgpe::Riff before;              // for the undo step
    juce::String actionName;
    int anchor = -1;
    juce::Point<float> downPos;
    int downRow = 0;
    bool rowOnly = false;           // Shift-drag
    bool pendingToggle = false;     // Shift-click without drag toggles on mouse-up
    int pendingToggleIndex = -1;
    bool moved = false;
    int lastPreviewNote = -1;
    juce::Rectangle<float> lasso;
    std::vector<char> lassoBase;
    int strumFamily = 0;            // Strum tool: 0 full, 1 muted, 2 slow, 3 top
    int previewTick = 0;            // where the clicked stroke is (its chord is held with the preview)
    std::map<int, rgpe::GuitarVoicing> voicingCache;   // by position/root/type/bass
    int cacheBankVersion = -1;                          // cleared when the user chord bank changes
    const rgpe::GuitarVoicing& voicingFor (const rgpe::ChordEvent&);   // in the chord's position
    juce::String strokeText (const rgpe::Stroke&);

    // The chord shape overlay: a small fretboard over the String 1-4 / Bass II / Bass I rows, each
    // string on the row of the stroke that plays it, fingers only (degree, note, fret). It shows the
    // chord lane's selected chord (which follows the playhead while playing), at that chord's start.
    const rgpe::ChordEvent* shapeChord() const;
    void paintShape (juce::Graphics&);
    int loopDownTick = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (StrokeGrid)
};
