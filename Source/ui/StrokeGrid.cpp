#include "ui/StrokeGrid.h"

#include <cmath>
#include <numeric>

#include "model/ChordRules.h"
#include "model/StrokeMap.h"
#include "ui/StrokeColours.h"

using namespace rgpe;

namespace
{
    // Strum tool: note for a family (0 full, 1 muted, 2 slow, 3 top) and direction
    int strumNote (int family, bool up)
    {
        static const int down[] = { 17, 19, 21, 4 };
        static const int upNotes[] = { 18, 20, 22, 5 };
        return up ? upNotes[juce::jlimit (0, 3, family)] : down[juce::jlimit (0, 3, family)];
    }

    const StrokeInfo* strokeForRow (int row, bool showRare)
    {
        const int note = edit::noteForRow (row, showRare);
        return note < 0 ? nullptr : findStroke (note);
    }
}

StrokeGrid::StrokeGrid (EditContext& c) : ctx (c)
{
    setWantsKeyboardFocus (true);
    setMouseClickGrabsKeyboardFocus (true);
}

//==============================================================================
juce::Rectangle<float> StrokeGrid::gridBounds() const
{
    return getLocalBounds().toFloat().withTrimmedLeft ((float) labelWidth).withTrimmedTop ((float) rulerHeight);
}

float StrokeGrid::rowHeight() const
{
    return gridBounds().getHeight() / (float) numRows (ctx.settings.showRareRows);
}

double StrokeGrid::getViewLength() const noexcept
{
    return (double) juce::jmax (1, ctx.working.riff.lengthTicks) / zoom;
}

float StrokeGrid::xForTick (double tick) const
{
    const auto gb = gridBounds();
    return gb.getX() + (float) ((tick - viewStart) / getViewLength()) * gb.getWidth();
}

double StrokeGrid::tickForX (float x) const
{
    const auto gb = gridBounds();
    return viewStart + (double) ((x - gb.getX()) / juce::jmax (1.0f, gb.getWidth())) * getViewLength();
}

int StrokeGrid::rowForY (float y) const
{
    const auto gb = gridBounds();
    const int rows = numRows (ctx.settings.showRareRows);
    return juce::jlimit (0, rows - 1, (int) std::floor ((y - gb.getY()) / rowHeight()));
}

juce::Rectangle<float> StrokeGrid::strokeRect (const Stroke& s) const
{
    const int row = rowForNote (s.note, ctx.settings.showRareRows);
    if (row < 0)
        return {};

    const auto gb = gridBounds();
    const float x0 = xForTick (s.tick);
    const float x1 = xForTick (s.end());
    const float rh = rowHeight();
    return { x0 + 1.0f, gb.getY() + rh * (float) row + 2.0f, juce::jmax (4.0f, x1 - x0 - 2.0f), rh - 4.0f };
}

int StrokeGrid::strokeAt (juce::Point<float> p) const
{
    const auto& strokes = ctx.working.riff.strokes;

    for (int i = (int) strokes.size(); --i >= 0;)   // the last drawn is on top
        if (strokeRect (strokes[(size_t) i]).expanded (0.0f, 1.5f).contains (p))
            return i;

    return -1;
}

bool StrokeGrid::onRightEdge (int index, juce::Point<float> p) const
{
    if (index < 0)
        return false;

    const auto r = strokeRect (ctx.working.riff.strokes[(size_t) index]);
    return r.getWidth() >= 10.0f && p.x >= r.getRight() - 6.0f;
}

//==============================================================================
void StrokeGrid::clampView()
{
    const double L = juce::jmax (1, ctx.working.riff.lengthTicks);
    const double maxZoom = juce::jmax (1.0, L / (ticksPerQuarter / 2.0));   // at most half a quarter across
    zoom = juce::jlimit (1.0, maxZoom, zoom);
    viewStart = juce::jlimit (0.0, juce::jmax (0.0, L - getViewLength()), viewStart);

    if (onViewChanged)
        onViewChanged();
}

void StrokeGrid::setViewStart (double tick)
{
    viewStart = tick;
    clampView();
    repaint();
}

void StrokeGrid::setView (double startTick, double lengthTicks)
{
    zoom = (double) juce::jmax (1, ctx.working.riff.lengthTicks) / juce::jmax (1.0, lengthTicks);
    clampView();
    viewStart = startTick;
    clampView();
    repaint();
}

void StrokeGrid::zoomBy (double factor, double aroundTick)
{
    const double oldLength = getViewLength();
    const double frac = (aroundTick - viewStart) / oldLength;
    zoom *= factor;
    clampView();
    viewStart = aroundTick - frac * getViewLength();
    clampView();
    repaint();
}

void StrokeGrid::zoomToFit()
{
    zoom = 1.0;
    viewStart = 0.0;
    clampView();
    repaint();
}

void StrokeGrid::riffChanged()
{
    clampView();
    repaint();
}

void StrokeGrid::resized()
{
    clampView();
}

//==============================================================================
void StrokeGrid::preview (int note)
{
    ctx.preview (note, previewTick);
}

const GuitarVoicing& StrokeGrid::voicingFor (const ChordEvent& e)
{
    const auto& c = e.chord;
    const int position = namingPosition (ctx.working.riff.positionOf (e));
    const int key = position * 1000000 + c.root * 10000 + c.type * 100 + (c.bass + 1);
    if (cacheBankVersion != ctx.processor.getChordBankVersion())
    {
        voicingCache.clear();
        cacheBankVersion = ctx.processor.getChordBankVersion();
    }
    auto it = voicingCache.find (key);
    if (it == voicingCache.end())
        it = voicingCache.emplace (key, ctx.voicingFor (e)).first;
    return it->second;
}

juce::String StrokeGrid::strokeText (const Stroke& st)
{
    const auto mode = ctx.settings.noteDisplay;

    if (mode == NoteDisplay::off)
        return {};

    if (mode == NoteDisplay::velocity)
        return juce::String (st.velocity);

    if (st.note < 8 || st.note > 13)
        return {};

    const auto* chord = ctx.working.riff.chordAt (st.tick);
    if (chord == nullptr)
        return {};

    const auto p = strokePitch (st.note, voicingFor (*chord));
    if (! p)
        return {};

    const auto pitch = juce::String (noteName (p->pitch, ctx.settings.middleCOctave));
    // Fret: the fret number; for the basses also the string ("5:3" = string 5, fret 3)
    const auto fret = (st.note <= 9 ? juce::String (p->string) + ":" : juce::String()) + juce::String (p->fret);

    switch (mode)
    {
        case NoteDisplay::pitch:        return pitch;
        case NoteDisplay::fret:         return fret;
        case NoteDisplay::pitchAndFret: return pitch + " (" + fret + ")";
        default:                        return {};
    }
}

void StrokeGrid::startDrawing (const juce::MouseEvent& e)
{
    const auto& s = ctx.settings;
    const int note = edit::noteForRow (rowForY (e.position.y), s.showRareRows);
    if (note < 0)
        return;

    const int L = ctx.working.riff.lengthTicks;
    const int grid = s.grid();
    const auto t = tickForX (e.position.x);
    int start = grid > 1 ? (int) std::floor (t / grid) * grid : (int) t;   // the cell under the mouse
    start = juce::jlimit (0, juce::jmax (0, L - 1), start);

    before = ctx.working.riff;
    anchor = edit::addStroke (ctx.working, { start, juce::jmax (s.minLength(), s.lastLength), note, s.defaultVelocity, 1 });
    ctx.live();
    preview (note);

    dragStart = ctx.working;
    drag = Drag::draw;
    actionName = "Draw";
    moved = true;
}

void StrokeGrid::eraseAt (juce::Point<float> p)
{
    const int i = strokeAt (p);
    if (i < 0)
        return;

    edit::deleteStroke (ctx.working, i);
    ctx.live();
}

bool StrokeGrid::clickTool (const juce::MouseEvent& e, int hit)
{
    auto& w = ctx.working;
    const auto tool = ctx.settings.tool;
    const bool splitClick = tool == Tool::split || (tool == Tool::select && e.mods.isCtrlDown() && e.mods.isAltDown());

    if (! splitClick && tool != Tool::glue && tool != Tool::mute)
        return false;

    if (hit < 0)
        return true;   // these tools only act on strokes

    const auto riffBefore = w.riff;

    if (splitClick)
    {
        const int at = edit::snapTick ((int) std::llround (tickForX (e.position.x)), ctx.settings.grid());
        if (edit::split (w, hit, at))
            ctx.commit ("Split", riffBefore);
    }
    else if (tool == Tool::glue)
    {
        if (edit::glueWithNext (w, hit))
            ctx.commit ("Glue", riffBefore);
    }
    else
    {
        // Mute toggles the clicked stroke, or all selected strokes when it is one of them
        const bool mute = ! w.riff.strokes[(size_t) hit].muted;
        const auto targets = w.selected[(size_t) hit] ? w.selectedIndices() : std::vector<int> { hit };
        edit::setMuted (w, targets, mute);
        ctx.commit (mute ? "Mute" : "Unmute", riffBefore);
    }

    return true;
}

void StrokeGrid::mouseDown (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu())
    {
        if (onContextMenu)
            onContextMenu();
        return;
    }

    const auto pos = e.position;
    const auto gb = gridBounds();
    const auto& s = ctx.settings;
    auto& w = ctx.working;

    drag = Drag::none;
    moved = false;
    pendingToggle = false;
    downPos = pos;

    if (pos.x < gb.getX())   // row label: play that stroke (with the chord at the paste position)
    {
        previewTick = ctx.insertTick;
        if (const auto* info = strokeForRow (rowForY (pos.y), s.showRareRows))
            preview (info->note);
        return;
    }

    previewTick = juce::jlimit (0, juce::jmax (0, w.riff.lengthTicks - 1), (int) tickForX (pos.x));

    ctx.insertTick = juce::jlimit (0, juce::jmax (0, w.riff.lengthTicks - 1), edit::snapTick ((int) tickForX (pos.x), s.grid()));

    if (pos.y < gb.getY())   // ruler: click sets where Paste goes, drag sets the loop area, double-click clears it
    {
        before = w.riff;

        if (e.getNumberOfClicks() >= 2)
        {
            edit::setLoopArea (w, 0, 0);
            if (! (w.riff == before))
                ctx.commit ("Clear loop area", before);
            return;
        }

        loopDownTick = ctx.insertTick;
        drag = Drag::loopArea;
        actionName = "Loop area";
        repaint();
        return;
    }

    downRow = rowForY (pos.y);
    before = w.riff;
    const int hit = strokeAt (pos);

    if (s.tool == Tool::erase)
    {
        drag = Drag::erase;
        actionName = "Erase";
        eraseAt (pos);
        return;
    }

    if (clickTool (e, hit))
        return;

    if (s.tool == Tool::strum)
    {
        // A full down strum at the cell under the mouse; the drag direction and keys pick the kind
        strumFamily = e.mods.isShiftDown() ? 1 : (e.mods.isAltDown() ? 2 : (e.mods.isCtrlDown() ? 3 : 0));
        const int L = w.riff.lengthTicks;
        const int grid = s.grid();
        const auto t = tickForX (pos.x);
        const int start = juce::jlimit (0, juce::jmax (0, L - 1), grid > 1 ? (int) std::floor (t / grid) * grid : (int) t);
        const int note = strumNote (strumFamily, false);

        anchor = edit::addStroke (w, { start, juce::jmax (s.minLength(), s.lastLength), note, s.defaultVelocity, 1 });
        ctx.live();
        preview (note);
        lastPreviewNote = note;
        drag = Drag::strum;
        actionName = "Strum";
        moved = true;
        return;
    }

    if (hit < 0)
    {
        if (s.tool == Tool::draw || e.getNumberOfClicks() >= 2)
        {
            startDrawing (e);
            return;
        }

        // Rubber band. Ctrl/Shift keep the current selection.
        if (! (e.mods.isCtrlDown() || e.mods.isShiftDown()))
            w.selectAll (false);

        lassoBase = w.selected;
        lasso = { pos, pos };
        drag = Drag::lasso;
        ctx.selectionChanged();
        return;
    }

    // On a stroke
    if (e.mods.isCtrlDown())
    {
        w.selected[(size_t) hit] = w.selected[(size_t) hit] ? 0 : 1;
        ctx.selectionChanged();

        if (! w.selected[(size_t) hit])
            return;
    }
    else if (e.mods.isShiftDown())
    {
        if (w.selected[(size_t) hit])
        {
            pendingToggle = true;   // Shift-click on a selected stroke deselects it, unless it's a drag
            pendingToggleIndex = hit;
        }
        else
        {
            w.selected[(size_t) hit] = 1;
        }
    }
    else if (! w.selected[(size_t) hit])
    {
        w.selectOnly (hit);
    }

    ctx.selectionChanged();
    preview (w.riff.strokes[(size_t) hit].note);

    rowOnly = e.mods.isShiftDown();
    anchor = hit;
    lastPreviewNote = w.riff.strokes[(size_t) hit].note;

    if (e.mods.isAltDown())   // Alt-drag copies
    {
        const auto key = w.riff.strokes[(size_t) hit];
        dragStart = w;   // to put back if the mouse doesn't move
        edit::duplicateSelectionInPlace (w);

        for (auto i : w.selectedIndices())
            if (w.riff.strokes[(size_t) i] == key)
                anchor = i;

        lassoBase.clear();
        actionName = "Copy";
        drag = Drag::move;
        dragStart = w;
        return;
    }

    const bool edge = onRightEdge (hit, pos);
    drag = edge ? Drag::resize : Drag::move;
    actionName = edge ? "Resize" : "Move";
    dragStart = w;
}

void StrokeGrid::mouseDrag (const juce::MouseEvent& e)
{
    if (drag == Drag::none)
        return;

    const auto pos = e.position;

    if (! moved && drag != Drag::draw && pos.getDistanceFrom (downPos) < 3.0f)
        return;

    moved = true;
    pendingToggle = false;

    const auto& s = ctx.settings;
    auto& w = ctx.working;
    const int dt = (int) std::llround (tickForX (pos.x) - tickForX (downPos.x));

    switch (drag)
    {
        case Drag::loopArea:
        {
            const int t = juce::jlimit (0, w.riff.lengthTicks, edit::snapTick ((int) tickForX (pos.x), s.grid()));
            auto next = w;
            edit::setLoopArea (next, loopDownTick, t);

            if (! (next.riff == w.riff))
            {
                w = next;
                ctx.live();
            }
            break;
        }

        case Drag::strum:
        {
            // Dragging up (bottom to top) is a down strum, like Riffer
            const bool up = pos.y > downPos.y + 6.0f;
            const int note = strumNote (strumFamily, up);

            if (note != lastPreviewNote)
            {
                edit::setNote (w, note);
                ctx.live();
                preview (note);
                lastPreviewNote = note;
            }
            break;
        }

        case Drag::move:
        {
            const int dr = rowForY (pos.y) - downRow;
            auto next = edit::moved (dragStart, anchor, rowOnly ? 0 : dt, dr, s.grid(), s.showRareRows);

            if (! (next.riff == w.riff))
            {
                w = next;
                ctx.live();

                // Feedback: play the stroke when the dragged one changes row
                const int row = rowForNote (dragStart.riff.strokes[(size_t) anchor].note, s.showRareRows);
                if (row >= 0)
                {
                    const int note = edit::noteForRow (juce::jlimit (0, numRows (s.showRareRows) - 1, row + dr), s.showRareRows);
                    if (note != lastPreviewNote)
                    {
                        lastPreviewNote = note;
                        preview (note);
                    }
                }
            }
            break;
        }

        case Drag::resize:
        case Drag::draw:
        {
            auto next = edit::resized (dragStart, anchor, dt, s.grid(), s.minLength());

            if (! (next.riff == w.riff))
            {
                w = next;
                ctx.live();
            }
            break;
        }

        case Drag::lasso:
        {
            lasso = juce::Rectangle<float> (downPos, pos);
            w.selected = lassoBase;
            w.selected.resize (w.riff.strokes.size(), 0);

            for (size_t i = 0; i < w.riff.strokes.size(); ++i)
                if (strokeRect (w.riff.strokes[i]).intersects (lasso))
                    w.selected[i] = 1;

            ctx.selectionChanged();
            break;
        }

        case Drag::erase:
            eraseAt (pos);
            break;

        case Drag::none:
            break;
    }
}

void StrokeGrid::mouseUp (const juce::MouseEvent&)
{
    auto& w = ctx.working;

    if (drag == Drag::lasso)
    {
        lasso = {};
        drag = Drag::none;
        repaint();
        return;
    }

    if (drag == Drag::loopArea)
    {
        if (moved && ! (w.riff == before))
            ctx.commit (actionName, before);

        drag = Drag::none;
        repaint();
        return;
    }

    if (pendingToggle && ! moved && pendingToggleIndex < (int) w.selected.size())
    {
        w.selected[(size_t) pendingToggleIndex] = 0;
        ctx.selectionChanged();
    }

    if (drag == Drag::move && actionName == "Copy" && ! moved)
    {
        // Alt-click without a drag: no copy
        w.setRiffKeepSelectionIfSameSize (before);
        ctx.live();
    }
    else if (drag != Drag::none && ! (w.riff == before))
    {
        ctx.commit (actionName, before);
    }

    // New strokes get the length of the last one drawn or resized
    if ((drag == Drag::draw || drag == Drag::resize) && w.numSelected() == 1)
        ctx.settings.lastLength = w.riff.strokes[(size_t) w.selectedIndices().front()].length;

    drag = Drag::none;
}

void StrokeGrid::mouseMove (const juce::MouseEvent& e)
{
    const auto pos = e.position;

    if (! gridBounds().contains (pos))
    {
        setMouseCursor (pos.x < (float) labelWidth ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
        return;
    }

    switch (ctx.settings.tool)
    {
        case Tool::draw:
        case Tool::strum: setMouseCursor (juce::MouseCursor::CrosshairCursor); break;
        case Tool::erase:
        case Tool::glue:
        case Tool::mute:  setMouseCursor (juce::MouseCursor::PointingHandCursor); break;
        case Tool::split: setMouseCursor (juce::MouseCursor::IBeamCursor); break;
        case Tool::select:
        {
            const int hit = strokeAt (pos);
            setMouseCursor (onRightEdge (hit, pos) ? juce::MouseCursor::LeftRightResizeCursor
                                                   : (hit >= 0 ? juce::MouseCursor::DraggingHandCursor : juce::MouseCursor::NormalCursor));
            break;
        }
    }
}

void StrokeGrid::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel)
{
    if (e.mods.isCtrlDown() || e.mods.isCommandDown())
    {
        zoomBy (wheel.deltaY > 0.0f ? 1.25 : 0.8, tickForX (e.position.x));
        return;
    }

    const float delta = std::abs (wheel.deltaX) > std::abs (wheel.deltaY) ? wheel.deltaX : wheel.deltaY;
    setViewStart (viewStart - (double) delta * getViewLength() * 0.5);
}

//==============================================================================
void StrokeGrid::paint (juce::Graphics& g)
{
    const auto& riff = ctx.working.riff;
    const auto& s = ctx.settings;
    const auto gb = gridBounds();
    const int rows = numRows (s.showRareRows);
    const float rh = rowHeight();
    const double viewEnd = viewStart + getViewLength();

    // ---- Row labels
    for (int row = 0; row < rows; ++row)
    {
        const auto* info = strokeForRow (row, s.showRareRows);
        if (info == nullptr)
            continue;

        const auto area = juce::Rectangle<float> (0.0f, gb.getY() + rh * (float) row, (float) labelWidth - 6.0f, rh);
        g.setColour (colourForStroke (info->group));
        g.fillEllipse (juce::Rectangle<float> (7.0f, 7.0f).withCentre ({ 5.0f, area.getCentreY() }));
        g.setFont (juce::FontOptions (juce::jmin (13.0f, rh - 3.0f)));
        g.drawText (juce::String::fromUTF8 (info->rowLabel), area.withTrimmedLeft (14.0f), juce::Justification::centredLeft, false);
    }

    // ---- Ruler
    const auto ruler = juce::Rectangle<float> (gb.getX(), 0.0f, gb.getWidth(), (float) rulerHeight - 2.0f);
    g.setColour (palette::well.brighter (0.05f));
    g.fillRoundedRectangle (ruler, 3.0f);

    const int barTicks = riff.barLengthTicks();
    const int beatTicks = ticksPerQuarter * 4 / juce::jmax (1, riff.timeSigDenominator);
    const int grid = s.gridTicks > 1 ? s.gridTicks : ticksPerQuarter / 4;
    const auto pxPer = [&] (int ticks) { return gb.getWidth() * (float) (ticks / getViewLength()); };

    {
        juce::Graphics::ScopedSaveState save (g);
        g.reduceClipRegion (ruler.toNearestInt());
        g.setFont (juce::FontOptions (11.0f));

        for (int bar = (int) (viewStart / barTicks); bar * barTicks <= viewEnd && bar * barTicks < riff.lengthTicks; ++bar)
        {
            const float x = xForTick (bar * barTicks);
            g.setColour (palette::textDim);
            g.drawVerticalLine ((int) x, ruler.getY(), ruler.getBottom());
            g.setColour (palette::text);
            g.drawText (juce::String (bar + 1), juce::Rectangle<float> (x + 3.0f, ruler.getY(), 40.0f, ruler.getHeight()),
                        juce::Justification::centredLeft, false);

            if (pxPer (beatTicks) > 30.0f)
            {
                g.setColour (palette::textDim.withAlpha (0.7f));
                for (int b = 1; b * beatTicks < barTicks; ++b)
                {
                    const float bx = xForTick (bar * barTicks + b * beatTicks);
                    g.drawVerticalLine ((int) bx, ruler.getBottom() - 5.0f, ruler.getBottom());
                    g.drawText (juce::String (bar + 1) + "." + juce::String (b + 1),
                                juce::Rectangle<float> (bx + 3.0f, ruler.getY(), 40.0f, ruler.getHeight()), juce::Justification::centredLeft, false);
                }
            }
        }

        // Loop area (own Play)
        if (riff.hasLoopArea())
        {
            const auto band = juce::Rectangle<float>::leftTopRightBottom (xForTick (riff.loopStart), ruler.getY(),
                                                                         xForTick (riff.loopEnd), ruler.getBottom());
            g.setColour (palette::accent.withAlpha (0.28f));
            g.fillRect (band);
            g.setColour (palette::accent);
            g.drawVerticalLine ((int) band.getX(), ruler.getY(), ruler.getBottom());
            g.drawVerticalLine ((int) band.getRight() - 1, ruler.getY(), ruler.getBottom());
        }

        // Paste position
        const float ix = xForTick (ctx.insertTick);
        juce::Path tri;
        tri.addTriangle (ix - 5.0f, ruler.getY() + 1.0f, ix + 5.0f, ruler.getY() + 1.0f, ix, ruler.getY() + 8.0f);
        g.setColour (palette::accent.withAlpha (0.8f));
        g.fillPath (tri);
    }

    // ---- Grid
    juce::Graphics::ScopedSaveState save (g);
    g.reduceClipRegion (gb.toNearestInt());

    g.setColour (palette::well);
    g.fillRoundedRectangle (gb, 4.0f);

    for (int row = 1; row < rows; row += 2)
    {
        g.setColour (juce::Colours::white.withAlpha (0.025f));
        g.fillRect (gb.getX(), gb.getY() + rh * (float) row, gb.getWidth(), rh);
    }

    // Snap lines (when there's room), beats, bars
    const bool showGrid = pxPer (grid) > 5.0f;
    const int step = showGrid ? std::gcd (grid, beatTicks) : beatTicks;

    for (int t = (int) (viewStart / step) * step; t <= viewEnd && t < riff.lengthTicks; t += step)
    {
        if (t <= 0)
            continue;

        const bool isBar = t % barTicks == 0, isBeat = t % beatTicks == 0, isGrid = t % grid == 0;
        if (! isBar && ! isBeat && ! (showGrid && isGrid))
            continue;

        g.setColour (isBar ? palette::textDim.withAlpha (0.75f)
                           : (isBeat ? palette::outline.brighter (0.3f) : palette::outline.withAlpha (0.55f)));
        g.drawVerticalLine ((int) xForTick (t), gb.getY(), gb.getBottom());
    }

    // Outside the loop area: a little darker
    if (riff.hasLoopArea())
    {
        g.setColour (juce::Colours::black.withAlpha (0.25f));
        g.fillRect (juce::Rectangle<float>::leftTopRightBottom (gb.getX(), gb.getY(), xForTick (riff.loopStart), gb.getBottom()));
        g.fillRect (juce::Rectangle<float>::leftTopRightBottom (xForTick (riff.loopEnd), gb.getY(), gb.getRight(), gb.getBottom()));
    }

    // Line between the strum rows and the string/bass rows
    g.setColour (palette::textDim.withAlpha (0.5f));
    g.drawHorizontalLine ((int) (gb.getY() + rh * (float) rowForNote (13, s.showRareRows)), gb.getX(), gb.getRight());

    // Strokes: brightness follows velocity; selected ones get an accent outline
    for (size_t i = 0; i < riff.strokes.size(); ++i)
    {
        const auto& st = riff.strokes[i];
        if (st.end() < viewStart || st.tick > viewEnd)
            continue;

        const auto* info = findStroke (st.note);
        const auto r = strokeRect (st);
        if (info == nullptr || r.isEmpty())
            continue;

        const bool sel = i < ctx.working.selected.size() && ctx.working.selected[i];
        const auto c = colourForStroke (info->group);
        const float fill = st.muted ? 0.12f : 0.45f + 0.55f * (float) st.velocity / 127.0f;   // muted: hollow
        g.setColour ((sel ? c.brighter (0.25f) : c).withAlpha (fill));
        g.fillRoundedRectangle (r, 2.5f);
        g.setColour (sel ? palette::accent : (st.muted ? c.withAlpha (0.6f) : c.brighter (0.3f)));
        g.drawRoundedRectangle (r, 2.5f, sel ? 2.0f : (st.muted ? 1.0f : 0.8f));

        // The note name (or fret, or velocity), when it fits
        if (r.getHeight() >= 11.0f)
        {
            if (const auto text = strokeText (st); text.isNotEmpty())
            {
                const juce::Font font (juce::FontOptions (juce::jmin (12.0f, r.getHeight() - 1.0f), juce::Font::bold));
                if (juce::GlyphArrangement::getStringWidth (font, text) + 6.0f <= r.getWidth())
                {
                    g.setFont (font);
                    g.setColour (st.muted ? c : juce::Colour (0xff1a1206));
                    g.drawText (text, r.reduced (3.0f, 0.0f), juce::Justification::centredLeft, false);
                }
            }
        }

        if (st.muted && r.getWidth() > 14.0f)   // a slash marks a muted stroke
        {
            g.setColour (c.withAlpha (0.7f));
            g.drawLine (r.getX() + 3.0f, r.getBottom() - 3.0f,
                        r.getX() + juce::jmin (r.getWidth() - 3.0f, r.getHeight() + 3.0f), r.getY() + 3.0f, 1.0f);
        }
    }

    if (! lasso.isEmpty())
    {
        g.setColour (palette::accent.withAlpha (0.12f));
        g.fillRect (lasso);
        g.setColour (palette::accent.withAlpha (0.7f));
        g.drawRect (lasso, 1.0f);
    }

    if (riff.strokes.empty())
    {
        g.setColour (palette::textDim);
        g.setFont (juce::FontOptions (13.0f));
        g.drawFittedText (juce::String::fromUTF8 ("Draw strokes with the Draw tool (6), or double-click a cell.\n"
                                                  "Load\xe2\x80\xa6 opens a pattern."),
                          gb.toNearestInt(), juce::Justification::centred, 2);
    }

    if (ctx.settings.showShape)
        paintShape (g);

    // Playhead
    const auto& player = ctx.processor.getPlayer();
    if (player.isRunning())
    {
        const float x = xForTick (player.getPatternTick());
        g.setColour (palette::accent);
        g.fillRect (x - 0.75f, gb.getY(), 1.5f, gb.getHeight());
    }
}

//==============================================================================
const ChordEvent* StrokeGrid::shapeChord() const
{
    // The chord lane's selected chord (the editor selects the one at the playhead while playing)
    const auto& chords = ctx.working.riff.chords;
    const int i = ctx.selectedChord;
    return i >= 0 && i < (int) chords.size() ? &chords[(size_t) i] : nullptr;
}

void StrokeGrid::paintShape (juce::Graphics& g)
{
    const auto* chord = shapeChord();
    if (chord == nullptr)
        return;

    const auto& voicing = voicingFor (*chord);
    const bool rare = ctx.settings.showRareRows;
    const auto gb = gridBounds();
    const float rowH = rowHeight();

    // Each row and the string / fret it plays: String 1-4, and the strings of Bass II and Bass I
    struct RowString { int note, string, fret; };
    const RowString rows[] = { { 13, 1, voicing.fret[0] }, { 12, 2, voicing.fret[1] }, { 11, 3, voicing.fret[2] },
                               { 10, 4, voicing.fret[3] }, { 8, voicing.bass2String, voicing.bass2Fret },
                               { 9, voicing.bass1String, voicing.bass1Fret } };

    float top = 1.0e9f, bottom = -1.0e9f;
    int lowFret = 99, highFret = 0;
    for (const auto& r : rows)
    {
        const int row = rowForNote (r.note, rare);
        if (row < 0)
            continue;
        top = juce::jmin (top, gb.getY() + (float) row * rowH);
        bottom = juce::jmax (bottom, gb.getY() + (float) (row + 1) * rowH);
        if (r.fret > 0)
        {
            lowFret = juce::jmin (lowFret, r.fret);
            highFret = juce::jmax (highFret, r.fret);
        }
    }
    if (bottom < top)
        return;

    // The dots keep their places along the neck (no fret lines): from the nut for low shapes,
    // else from the shape's lowest fret; each dot has its fret number beside it
    const int first = highFret <= 5 ? 1 : lowFret;
    const int count = juce::jmax (4, highFret - first + 1);
    const float d = juce::jlimit (12.0f, 26.0f, rowH - 3.0f);   // dot size
    const float colW = d + 12.0f;                               // dot and its fret number
    const float nutW = d + 12.0f;                               // open / muted strings
    const float width = nutW + (float) count * colW + 4.0f;

    // Left-aligned with the chord it shows (kept inside the grid)
    const float wanted = xForTick (chord->tick) + 2.0f;
    const float x = width >= gb.getWidth() - 4.0f ? gb.getX() + 2.0f
                                                   : juce::jlimit (gb.getX() + 2.0f, gb.getRight() - width - 2.0f, wanted);
    const juce::Rectangle<float> shapeArea { x, top, width, bottom - top };

    g.setColour (palette::well.withAlpha (0.42f));
    g.fillRoundedRectangle (shapeArea, 6.0f);
    g.setColour (palette::accent.withAlpha (0.22f));
    g.drawRoundedRectangle (shapeArea.reduced (0.5f), 6.0f, 1.0f);

    for (const auto& r : rows)
    {
        const int row = rowForNote (r.note, rare);
        if (row < 0)
            continue;
        const float y = gb.getY() + ((float) row + 0.5f) * rowH;

        // The string, faint
        g.setColour (palette::strokeString.withAlpha (0.3f));
        g.fillRect (x + nutW * 0.5f, y - 0.5f, width - nutW * 0.5f - 4.0f, 1.0f);

        if (r.fret < 0)
        {
            g.setColour (palette::strokeMuted.withAlpha (0.9f));
            g.setFont (juce::FontOptions (13.0f, juce::Font::bold));
            g.drawText ("x", juce::Rectangle<float> (x, y - rowH / 2.0f, nutW - 10.0f, rowH), juce::Justification::centred, false);
            continue;
        }

        const int pitch = GuitarVoicing::openStringPitch (r.string) + r.fret;
        const auto degree = degreeLabel (chord->chord, pitch % 12);
        const auto name = juce::String (noteName (pitch, ctx.settings.middleCOctave));
        const float cx = r.fret == 0 ? x + 2.0f + d / 2.0f
                                     : x + nutW + (float) (r.fret - first) * colW + 2.0f + d / 2.0f;
        const auto dot = juce::Rectangle<float> (d, d).withCentre ({ cx, y });

        if (r.fret == 0)
        {
            g.setColour (palette::well.withAlpha (0.6f));
            g.fillEllipse (dot);
            g.setColour (palette::accent.withAlpha (0.9f));
            g.drawEllipse (dot.reduced (1.0f), 1.5f);
        }
        else
        {
            g.setColour (palette::accent.withAlpha (0.82f));
            g.fillEllipse (dot);
        }
        if (r.note == 9)   // Bass I: ringed, as in the chord bank editor
        {
            g.setColour (palette::text.withAlpha (0.85f));
            g.drawEllipse (dot.expanded (2.0f), 1.5f);
        }

        g.setColour (r.fret == 0 ? palette::accent : palette::well);
        if (degree.isNotEmpty() && d >= 18.0f)
        {
            g.setFont (juce::FontOptions (juce::jmin (11.0f, d * 0.45f), juce::Font::bold));
            g.drawText (degree, dot.withTrimmedBottom (d * 0.42f).expanded (6.0f, 0.0f).translated (0.0f, 1.5f), juce::Justification::centred, false);
            g.setFont (juce::FontOptions (juce::jmin (9.0f, d * 0.36f), juce::Font::bold));
            g.drawText (name, dot.withTrimmedTop (d * 0.55f).expanded (6.0f, 0.0f).translated (0.0f, -1.5f), juce::Justification::centred, false);
        }
        else
        {
            g.setFont (juce::FontOptions (juce::jmin (10.0f, d * 0.5f), juce::Font::bold));
            g.drawText (degree.isNotEmpty() ? degree : name, dot.expanded (6.0f, 0.0f), juce::Justification::centred, false);
        }

        // The fret number, beside the dot
        g.setColour (palette::text.withAlpha (0.9f));
        g.setFont (juce::FontOptions (10.0f, juce::Font::bold));
        g.drawText (juce::String (r.fret), juce::Rectangle<float> (dot.getRight() + (r.note == 9 ? 3.0f : 1.0f), y - d / 2.0f - 1.0f, 12.0f, 11.0f),
                    juce::Justification::centredLeft, false);
    }
}
