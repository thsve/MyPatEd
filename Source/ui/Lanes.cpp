#include "ui/Lanes.h"

#include <cmath>

#include "model/StrokeMap.h"
#include "ui/StrokeColours.h"

using namespace rgpe;

//==============================================================================
VelocityLane::VelocityLane (EditContext& c, StrokeGrid& g) : ctx (c), grid (g) {}

juce::Rectangle<float> VelocityLane::laneArea() const
{
    return getLocalBounds().toFloat().withTrimmedLeft ((float) StrokeGrid::labelWidth).reduced (0.0f, 2.0f);
}

float VelocityLane::xFor (double tick) const
{
    return grid.xForTick (tick) + (float) (grid.getX() - getX());
}

juce::Rectangle<float> VelocityLane::barRect (const Stroke& s) const
{
    const auto a = laneArea();
    const float x = xFor (s.tick);
    const float w = juce::jlimit (4.0f, 8.0f, xFor (s.end()) - x - 2.0f);
    const float h = a.getHeight() * (float) s.velocity / 127.0f;
    return { x + 1.0f, a.getBottom() - h, w, h };
}

int VelocityLane::velocityAt (float y, bool coarse) const
{
    const auto a = laneArea();
    int v = (int) std::llround ((1.0f - (y - a.getY()) / juce::jmax (1.0f, a.getHeight())) * 127.0f);
    if (coarse)
        v = (int) std::llround (v / 10.0) * 10;
    return juce::jlimit (1, 127, v);
}

int VelocityLane::barAt (float x) const
{
    const auto& w = ctx.working;
    int best = -1;

    for (size_t i = 0; i < w.riff.strokes.size(); ++i)
    {
        const auto r = barRect (w.riff.strokes[i]);
        if (x < r.getX() - 3.0f || x > r.getRight() + 3.0f)
            continue;

        // Several strokes at the same time: prefer a selected one, then the loudest
        const bool sel = w.selected[i] != 0;
        if (best < 0 || (sel && ! w.selected[(size_t) best])
            || (sel == (w.selected[(size_t) best] != 0) && w.riff.strokes[i].velocity > w.riff.strokes[(size_t) best].velocity))
            best = (int) i;
    }

    return best;
}

void VelocityLane::paint (juce::Graphics& g)
{
    const auto a = laneArea();

    g.setColour (palette::textDim);
    g.setFont (juce::FontOptions (12.0f));
    g.drawText ("Velocity", juce::Rectangle<float> (0.0f, a.getY(), (float) StrokeGrid::labelWidth - 6.0f, a.getHeight()),
                juce::Justification::centredLeft, false);

    g.setColour (palette::well);
    g.fillRoundedRectangle (a, 4.0f);

    for (int v : { 32, 64, 96 })
    {
        g.setColour (palette::outline.withAlpha (v == 64 ? 0.8f : 0.45f));
        g.drawHorizontalLine ((int) (a.getBottom() - a.getHeight() * (float) v / 127.0f), a.getX(), a.getRight());
    }

    juce::Graphics::ScopedSaveState save (g);
    g.reduceClipRegion (a.toNearestInt());

    const auto& w = ctx.working;
    for (int pass = 0; pass < 2; ++pass)   // selected bars on top
    {
        for (size_t i = 0; i < w.riff.strokes.size(); ++i)
        {
            const bool sel = w.selected[i] != 0;
            if (sel != (pass == 1))
                continue;

            const auto& s = w.riff.strokes[i];
            const auto* info = findStroke (s.note);
            if (info == nullptr)
                continue;

            const auto r = barRect (s);
            const auto c = sel ? palette::accent : colourForStroke (info->group);
            g.setColour (c.withAlpha (s.muted ? 0.25f : 0.85f));
            g.fillRect (r);
            g.setColour (c.brighter (0.4f));
            g.fillRect (r.withHeight (2.0f));
        }
    }
}

void VelocityLane::mouseDown (const juce::MouseEvent& e)
{
    auto& w = ctx.working;
    dragStart = w;
    dragging = true;
    drawing = ctx.settings.tool == Tool::draw;
    anchor = -1;

    if (! drawing)
    {
        anchor = barAt (e.position.x);
        if (anchor < 0)
        {
            dragging = false;
            return;
        }

        if (! w.selected[(size_t) anchor])
        {
            w.selectOnly ((int) anchor);
            dragStart = w;
            ctx.selectionChanged();
        }
    }

    mouseDrag (e);
}

void VelocityLane::mouseDrag (const juce::MouseEvent& e)
{
    if (! dragging)
        return;

    auto& w = ctx.working;
    const int v = velocityAt (e.position.y, e.mods.isShiftDown());
    auto next = w;

    if (drawing)
    {
        // Draw: every bar under the mouse gets the velocity
        for (size_t i = 0; i < next.riff.strokes.size(); ++i)
        {
            const auto r = barRect (dragStart.riff.strokes[i]);
            if (e.position.x >= r.getX() - 2.0f && e.position.x <= r.getRight() + 2.0f)
                next.riff.strokes[i].velocity = v;
        }
    }
    else
    {
        // The dragged bar gets the velocity; the other selected ones move by the same amount
        const int delta = v - dragStart.riff.strokes[(size_t) anchor].velocity;
        for (auto i : dragStart.selectedIndices())
            next.riff.strokes[(size_t) i].velocity = juce::jlimit (1, 127, dragStart.riff.strokes[(size_t) i].velocity + delta);
    }

    if (! (next.riff == w.riff))
    {
        w = next;
        ctx.live();
    }
}

void VelocityLane::mouseUp (const juce::MouseEvent&)
{
    if (dragging && ! (ctx.working.riff == dragStart.riff))
        ctx.commit ("Velocity", dragStart.riff);

    dragging = false;
}

void VelocityLane::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel)
{
    if (! ctx.working.anySelected() || wheel.deltaY == 0.0f)
        return;

    const int d = (wheel.deltaY > 0.0f ? 1 : -1) * (e.mods.isShiftDown() ? 10 : 1);
    ctx.apply ("Velocity", [d] (EditableRiff& r) { edit::changeVelocity (r, d); });
}

//==============================================================================
Overview::Overview (EditContext& c, StrokeGrid& g) : ctx (c), grid (g) {}

juce::Rectangle<float> Overview::area() const
{
    return getLocalBounds().toFloat().withTrimmedLeft ((float) StrokeGrid::labelWidth);
}

float Overview::xFor (double tick) const
{
    const auto a = area();
    return a.getX() + (float) (tick / juce::jmax (1, ctx.working.riff.lengthTicks)) * a.getWidth();
}

double Overview::tickFor (float x) const
{
    const auto a = area();
    return (double) ((x - a.getX()) / juce::jmax (1.0f, a.getWidth())) * juce::jmax (1, ctx.working.riff.lengthTicks);
}

juce::Rectangle<float> Overview::frame() const
{
    const auto a = area();
    return juce::Rectangle<float>::leftTopRightBottom (xFor (grid.getViewStart()), a.getY(),
                                                      xFor (grid.getViewStart() + grid.getViewLength()), a.getBottom());
}

void Overview::paint (juce::Graphics& g)
{
    const auto a = area();
    const auto& riff = ctx.working.riff;
    const bool rare = ctx.settings.showRareRows;
    const int rows = numRows (rare);

    g.setColour (palette::well);
    g.fillRoundedRectangle (a, 3.0f);

    if (riff.hasLoopArea())
    {
        g.setColour (palette::accent.withAlpha (0.18f));
        g.fillRect (juce::Rectangle<float>::leftTopRightBottom (xFor (riff.loopStart), a.getY(), xFor (riff.loopEnd), a.getBottom()));
    }

    const float rh = (a.getHeight() - 2.0f) / (float) rows;
    for (const auto& s : riff.strokes)
    {
        const int row = rowForNote (s.note, rare);
        const auto* info = findStroke (s.note);
        if (row < 0 || info == nullptr)
            continue;

        g.setColour (colourForStroke (info->group).withAlpha (s.muted ? 0.3f : 0.9f));
        g.fillRect (xFor (s.tick), a.getY() + 1.0f + rh * (float) row, juce::jmax (1.5f, xFor (s.end()) - xFor (s.tick) - 0.5f),
                    juce::jmax (1.0f, rh - 0.5f));
    }

    const auto f = frame();
    g.setColour (palette::accent.withAlpha (0.12f));
    g.fillRect (f);
    g.setColour (palette::accent.withAlpha (0.85f));
    g.drawRect (f, 1.2f);

    const auto& player = ctx.processor.getPlayer();
    if (player.isRunning())
    {
        g.setColour (palette::text);
        g.fillRect (xFor (player.getPatternTick()) - 0.5f, a.getY(), 1.0f, a.getHeight());
    }
}

void Overview::mouseMove (const juce::MouseEvent& e)
{
    const auto f = frame();
    const bool edge = std::abs (e.position.x - f.getX()) < 5.0f || std::abs (e.position.x - f.getRight()) < 5.0f;
    setMouseCursor (edge ? juce::MouseCursor::LeftRightResizeCursor : juce::MouseCursor::DraggingHandCursor);
}

void Overview::mouseDown (const juce::MouseEvent& e)
{
    const auto f = frame();
    downStart = grid.getViewStart();
    downLength = grid.getViewLength();
    downTick = tickFor (e.position.x);

    if (std::abs (e.position.x - f.getX()) < 5.0f)
        mode = Mode::left;
    else if (std::abs (e.position.x - f.getRight()) < 5.0f)
        mode = Mode::right;
    else
    {
        mode = Mode::move;

        if (! f.contains (e.position))   // jump: centre the view on the click
        {
            grid.setViewStart (downTick - downLength * 0.5);
            downStart = grid.getViewStart();
        }
    }
}

void Overview::mouseDrag (const juce::MouseEvent& e)
{
    const double t = tickFor (e.position.x);
    const double minLength = ticksPerQuarter / 2.0;

    switch (mode)
    {
        case Mode::move:  grid.setViewStart (downStart + (t - downTick)); break;
        case Mode::left:
        {
            const double end = downStart + downLength;
            const double start = juce::jmin (t, end - minLength);
            grid.setView (start, end - start);
            break;
        }
        case Mode::right:
            grid.setView (downStart, juce::jmax (minLength, t - downStart));
            break;
        case Mode::none:
            break;
    }

    repaint();
}

void Overview::mouseDoubleClick (const juce::MouseEvent&)
{
    grid.zoomToFit();
    repaint();
}
