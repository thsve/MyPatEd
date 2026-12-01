#include "ui/TabView.h"

#include <cmath>
#include <numeric>

#include "ui/StrokeColours.h"

using namespace rgpe;

TabView::TabView (EditContext& c, StrokeGrid& v) : ctx (c), view (v)
{
    setWantsKeyboardFocus (true);
    setMouseClickGrabsKeyboardFocus (true);
}

//==============================================================================
juce::Rectangle<float> TabView::area() const
{
    return getLocalBounds().toFloat().withTrimmedLeft ((float) labelWidth).withTrimmedTop ((float) rulerHeight);
}

float TabView::rowHeight() const      { return area().getHeight() / 6.0f; }
float TabView::stringY (int string) const { return area().getY() + rowHeight() * ((float) string - 0.5f); }

float TabView::xFor (double tick) const
{
    return view.xForTick (tick) + (float) (view.getX() - getX());
}

double TabView::tickFor (float x) const
{
    return view.tickForX (x - (float) (view.getX() - getX()));
}

StrokeTab TabView::layoutOf (const Stroke& s)
{
    const auto* chord = ctx.working.riff.chordAt (s.tick);
    if (chord == nullptr)
        return tabFor (s, nullptr);

    const auto& c = chord->chord;
    const int position = namingPosition (ctx.working.riff.positionOf (*chord));
    const int key = position * 1000000 + c.root * 10000 + c.type * 100 + (c.bass + 1);
    if (cacheBankVersion != ctx.processor.getChordBankVersion())
    {
        voicingCache.clear();
        cacheBankVersion = ctx.processor.getChordBankVersion();
    }
    auto it = voicingCache.find (key);
    if (it == voicingCache.end())
        it = voicingCache.emplace (key, ctx.voicingFor (*chord)).first;
    return tabFor (s, &it->second);
}

juce::Rectangle<float> TabView::markRect (const Stroke& s, int string) const
{
    const float h = juce::jlimit (12.0f, 20.0f, rowHeight() - 4.0f);
    const float x0 = xFor (s.tick);
    const float w = juce::jlimit (18.0f, 40.0f, xFor (s.end()) - x0 - 2.0f);
    return { x0 + 1.0f, stringY (string) - h * 0.5f, w, h };
}

juce::Rectangle<float> TabView::strokeBounds (const Stroke& s)
{
    juce::Rectangle<float> r;
    for (const auto& m : layoutOf (s).marks)
        r = r.isEmpty() ? markRect (s, m.string) : r.getUnion (markRect (s, m.string));
    return r;
}

int TabView::strokeAt (juce::Point<float> p)
{
    const auto& strokes = ctx.working.riff.strokes;
    for (int i = (int) strokes.size(); --i >= 0;)
        if (strokeBounds (strokes[(size_t) i]).expanded (1.0f, 2.0f).contains (p))
            return i;
    return -1;
}

//==============================================================================
void TabView::paint (juce::Graphics& g)
{
    const auto& riff = ctx.working.riff;
    const auto a = area();
    const float rh = rowHeight();
    const double viewStart = view.getViewStart(), viewEnd = viewStart + view.getViewLength();

    // String labels
    static const char* const names[] = { "e", "B", "G", "D", "A", "E" };
    for (int s = 1; s <= 6; ++s)
    {
        const auto r = juce::Rectangle<float> (0.0f, a.getY() + rh * (float) (s - 1), (float) labelWidth - 6.0f, rh);
        g.setColour (palette::strokeString);
        g.setFont (juce::FontOptions (juce::jmin (14.0f, rh - 4.0f), juce::Font::bold));
        g.drawText (juce::String (s) + "   " + names[s - 1], r.withTrimmedLeft (8.0f), juce::Justification::centredLeft, false);
    }

    // Ruler: bar numbers, loop area, paste position
    const auto ruler = juce::Rectangle<float> (a.getX(), 0.0f, a.getWidth(), (float) rulerHeight - 2.0f);
    g.setColour (palette::well.brighter (0.05f));
    g.fillRoundedRectangle (ruler, 3.0f);
    const int barTicks = riff.barLengthTicks();
    const int beatTicks = ticksPerQuarter * 4 / juce::jmax (1, riff.timeSigDenominator);
    {
        juce::Graphics::ScopedSaveState save (g);
        g.reduceClipRegion (ruler.toNearestInt());
        g.setFont (juce::FontOptions (11.0f));
        for (int bar = (int) (viewStart / barTicks); bar * barTicks <= viewEnd && bar * barTicks < riff.lengthTicks; ++bar)
        {
            const float x = xFor (bar * barTicks);
            g.setColour (palette::textDim);
            g.drawVerticalLine ((int) x, ruler.getY(), ruler.getBottom());
            g.setColour (palette::text);
            g.drawText (juce::String (bar + 1), juce::Rectangle<float> (x + 3.0f, ruler.getY(), 40.0f, ruler.getHeight()),
                        juce::Justification::centredLeft, false);
        }

        if (riff.hasLoopArea())
        {
            g.setColour (palette::accent.withAlpha (0.28f));
            g.fillRect (juce::Rectangle<float>::leftTopRightBottom (xFor (riff.loopStart), ruler.getY(), xFor (riff.loopEnd), ruler.getBottom()));
        }

        const float ix = xFor (ctx.insertTick);
        juce::Path tri;
        tri.addTriangle (ix - 5.0f, ruler.getY() + 1.0f, ix + 5.0f, ruler.getY() + 1.0f, ix, ruler.getY() + 8.0f);
        g.setColour (palette::accent.withAlpha (0.8f));
        g.fillPath (tri);
    }

    juce::Graphics::ScopedSaveState save (g);
    g.reduceClipRegion (a.toNearestInt());
    g.setColour (palette::well);
    g.fillRoundedRectangle (a, 4.0f);

    // Beat and bar lines
    for (int t = (int) (viewStart / beatTicks) * beatTicks; t <= viewEnd && t < riff.lengthTicks; t += beatTicks)
    {
        if (t <= 0)
            continue;
        g.setColour (t % barTicks == 0 ? palette::textDim.withAlpha (0.75f) : palette::outline.brighter (0.3f));
        g.drawVerticalLine ((int) xFor (t), a.getY(), a.getBottom());
    }

    // The six strings (thicker towards the bass)
    for (int s = 1; s <= 6; ++s)
    {
        g.setColour (palette::strokeString.withAlpha (0.20f + 0.05f * (float) s));
        g.fillRect (a.getX(), stringY (s) - 0.5f - 0.15f * (float) s, a.getWidth(), 1.0f + 0.3f * (float) s);
    }

    if (riff.hasLoopArea())
    {
        g.setColour (juce::Colours::black.withAlpha (0.25f));
        g.fillRect (juce::Rectangle<float>::leftTopRightBottom (a.getX(), a.getY(), xFor (riff.loopStart), a.getBottom()));
        g.fillRect (juce::Rectangle<float>::leftTopRightBottom (xFor (riff.loopEnd), a.getY(), a.getRight(), a.getBottom()));
    }

    // The strokes as tablature
    const auto& sel = ctx.working.selected;
    for (size_t i = 0; i < riff.strokes.size(); ++i)
    {
        const auto& st = riff.strokes[i];
        if (st.end() < viewStart || st.tick > viewEnd)
            continue;

        const auto* info = findStroke (st.note);
        if (info == nullptr)
            continue;

        const auto t = layoutOf (st);
        if (t.marks.empty())
            continue;

        const bool isSel = i < sel.size() && sel[i];
        const auto c = colourForStroke (info->group);
        const float alpha = st.muted ? 0.15f : 0.45f + 0.55f * (float) st.velocity / 127.0f;

        // A strum: a line through its strings and the pick sign (down = the square sign, up = V)
        if (t.strum)
        {
            const auto first = markRect (st, t.marks.front().string), last = markRect (st, t.marks.back().string);
            g.setColour (c.withAlpha (0.8f));
            g.fillRect (first.getX() - 1.0f, first.getCentreY(), 2.0f, last.getCentreY() - first.getCentreY());

            juce::String sign = t.direction == StrokeDirection::up ? "V" : juce::String::fromUTF8 ("\xe2\x8a\x93");   // V / ⊓
            if (t.slow)
                sign << " ~";
            g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
            g.drawText (sign, juce::Rectangle<float> (first.getX(), first.getY() - 13.0f, 40.0f, 12.0f), juce::Justification::centredLeft, false);
        }

        for (const auto& m : t.marks)
        {
            const auto r = markRect (st, m.string);
            g.setColour ((isSel ? c.brighter (0.25f) : c).withAlpha (alpha));
            g.fillRoundedRectangle (r, 3.0f);
            g.setColour (isSel ? palette::accent : c.brighter (0.3f));
            g.drawRoundedRectangle (r, 3.0f, isSel ? 2.0f : 0.8f);

            juce::String text = m.muted ? juce::String ("x") : (m.fret >= 0 ? juce::String (m.fret) : juce::String::fromUTF8 ("\xc2\xb7"));
            g.setColour (st.muted ? c : juce::Colour (0xff1a1206));
            g.setFont (juce::FontOptions (juce::jmin (13.0f, r.getHeight() - 1.0f), juce::Font::bold));
            g.drawText (text, r, juce::Justification::centred, false);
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
        g.drawFittedText ("The Tab view shows the pattern as tablature. Draw strokes in the Strokes view;\n"
                          "add chords in the chord lane to see the frets.", a.toNearestInt(), juce::Justification::centred, 2);
    }
    else if (riff.chords.empty())
    {
        g.setColour (palette::textDim);
        g.setFont (juce::FontOptions (12.0f));
        g.drawText ("No chords in the chord lane: the strings are shown without frets", a.reduced (8.0f, 4.0f).removeFromBottom (16.0f),
                    juce::Justification::centredRight, false);
    }

    const auto& player = ctx.processor.getPlayer();
    if (player.isRunning())
    {
        g.setColour (palette::accent);
        g.fillRect (xFor (player.getPatternTick()) - 0.75f, a.getY(), 1.5f, a.getHeight());
    }
}

//==============================================================================
void TabView::mouseDown (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu())
    {
        if (onContextMenu)
            onContextMenu();
        return;
    }

    auto& w = ctx.working;
    const auto pos = e.position;
    drag = Drag::none;
    moved = false;
    downPos = pos;

    if (pos.x < area().getX())
        return;

    ctx.insertTick = juce::jlimit (0, juce::jmax (0, w.riff.lengthTicks - 1), edit::snapTick ((int) tickFor (pos.x), ctx.settings.grid()));
    if (pos.y < area().getY())
    {
        repaint();
        return;
    }

    before = w.riff;
    const int hit = strokeAt (pos);

    if (ctx.settings.tool == Tool::erase)
    {
        drag = Drag::erase;
        if (hit >= 0)
        {
            edit::deleteStroke (w, hit);
            ctx.live();
        }
        return;
    }

    if (hit < 0)
    {
        if (! (e.mods.isCtrlDown() || e.mods.isShiftDown()))
            w.selectAll (false);
        lassoBase = w.selected;
        lasso = { pos, pos };
        drag = Drag::lasso;
        ctx.selectionChanged();
        return;
    }

    if (e.mods.isCtrlDown() || e.mods.isShiftDown())
        w.selected[(size_t) hit] = w.selected[(size_t) hit] ? 0 : 1;
    else if (! w.selected[(size_t) hit])
        w.selectOnly (hit);

    ctx.selectionChanged();
    ctx.preview (w.riff.strokes[(size_t) hit].note, w.riff.strokes[(size_t) hit].tick);

    if (w.selected[(size_t) hit])
    {
        anchor = hit;
        dragStart = w;
        drag = Drag::move;
    }
}

void TabView::mouseDrag (const juce::MouseEvent& e)
{
    if (drag == Drag::none)
        return;

    const auto pos = e.position;
    if (! moved && pos.getDistanceFrom (downPos) < 3.0f)
        return;

    moved = true;
    auto& w = ctx.working;

    switch (drag)
    {
        case Drag::move:   // in time only: the strings follow from the stroke type and the chord
        {
            const int dt = (int) std::llround (tickFor (pos.x) - tickFor (downPos.x));
            auto next = edit::moved (dragStart, anchor, dt, 0, ctx.settings.grid(), ctx.settings.showRareRows);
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
                if (strokeBounds (w.riff.strokes[i]).intersects (lasso))
                    w.selected[i] = 1;
            ctx.selectionChanged();
            break;
        }

        case Drag::erase:
            if (const int hit = strokeAt (pos); hit >= 0)
            {
                edit::deleteStroke (w, hit);
                ctx.live();
            }
            break;

        case Drag::none:
            break;
    }
}

void TabView::mouseUp (const juce::MouseEvent&)
{
    if (drag == Drag::lasso)
    {
        lasso = {};
        drag = Drag::none;
        repaint();
        return;
    }

    if (drag != Drag::none && ! (ctx.working.riff == before))
        ctx.commit (drag == Drag::erase ? "Erase" : "Move", before);

    drag = Drag::none;
}

void TabView::mouseMove (const juce::MouseEvent& e)
{
    const bool overStroke = area().contains (e.position) && strokeAt (e.position) >= 0;
    setMouseCursor (ctx.settings.tool == Tool::erase ? juce::MouseCursor::PointingHandCursor
                                                     : (overStroke ? juce::MouseCursor::DraggingHandCursor : juce::MouseCursor::NormalCursor));
}

void TabView::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel)
{
    // Zoom and scroll belong to the shared view
    if (e.mods.isCtrlDown() || e.mods.isCommandDown())
        view.zoomBy (wheel.deltaY > 0.0f ? 1.25 : 0.8, tickFor (e.position.x));
    else
    {
        const float delta = std::abs (wheel.deltaX) > std::abs (wheel.deltaY) ? wheel.deltaX : wheel.deltaY;
        view.setViewStart (view.getViewStart() - (double) delta * view.getViewLength() * 0.5);
    }
    repaint();
}
