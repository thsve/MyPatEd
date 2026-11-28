#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

// Copy of MyLFO's LfoLookAndFeel (itself based on VST3Mixer's MixerLookAndFeel): same palette,
// panels, knobs, buttons, combo boxes, popup menus and number boxes. Stroke colours added below.
namespace palette
{
    // Stroke groups in the grid, close to RealGuitar's own pattern view
    inline const juce::Colour strokeFull     { 0xff4ade80 };
    inline const juce::Colour strokeMuted    { 0xfff87171 };
    inline const juce::Colour strokeSlow     { 0xff60a5fa };
    inline const juce::Colour strokeTop      { 0xffbef264 };
    inline const juce::Colour strokeString   { 0xffd19a66 };
    inline const juce::Colour strokeBass     { 0xffe8b86d };

    inline const juce::Colour background     { 0xff14171c };
    inline const juce::Colour panel          { 0xff1c2027 };
    inline const juce::Colour panelLight     { 0xff2a303a };
    inline const juce::Colour outline        { 0xff2e3540 };
    inline const juce::Colour well           { 0xff0e1014 };   // "meterBackground" in VST3Mixer
    inline const juce::Colour text           { 0xffe6e9ee };
    inline const juce::Colour textDim        { 0xff8b94a3 };
    inline const juce::Colour accent         { 0xff2dd4bf };
}

// Rounded panel with a soft vertical gradient and a faint top highlight
inline void drawPanel (juce::Graphics& g, juce::Rectangle<float> r)
{
    g.setGradientFill (juce::ColourGradient (palette::panel.brighter (0.10f), 0.0f, r.getY(),
                                             palette::panel.darker (0.18f),   0.0f, r.getBottom(), false));
    g.fillRoundedRectangle (r, 10.0f);

    g.setColour (palette::outline);
    g.drawRoundedRectangle (r.reduced (0.5f), 10.0f, 1.0f);

    g.setColour (juce::Colours::white.withAlpha (0.06f));
    g.drawLine (r.getX() + 10.0f, r.getY() + 1.5f, r.getRight() - 10.0f, r.getY() + 1.5f, 1.0f);
}

// Panel title in small bold dim capitals, top-left of a panel
inline void drawPanelTitle (juce::Graphics& g, juce::Rectangle<float> panelBounds, const juce::String& title)
{
    g.setColour (palette::textDim);
    g.setFont (juce::FontOptions (11.0f, juce::Font::bold).withKerningFactor (0.15f));
    g.drawText (title, panelBounds.reduced (12.0f, 6.0f).removeFromTop (14.0f), juce::Justification::centredLeft, false);
}

class PatLookAndFeel : public juce::LookAndFeel_V4
{
public:
    PatLookAndFeel()
    {
        using namespace juce;

        setDefaultSansSerifTypefaceName ("Segoe UI");

        setColour (ResizableWindow::backgroundColourId, palette::background);

        setColour (Label::textColourId,       palette::text);
        setColour (Label::backgroundColourId, Colours::transparentBlack);

        setColour (Slider::textBoxTextColourId,       palette::text);
        setColour (Slider::textBoxBackgroundColourId, Colours::transparentBlack);
        setColour (Slider::textBoxOutlineColourId,    Colours::transparentBlack);
        setColour (Slider::textBoxHighlightColourId,  palette::accent.withAlpha (0.35f));

        setColour (TextEditor::backgroundColourId,      palette::well);
        setColour (TextEditor::textColourId,            palette::text);
        setColour (TextEditor::highlightColourId,       palette::accent.withAlpha (0.35f));
        setColour (TextEditor::highlightedTextColourId, palette::text);
        setColour (TextEditor::outlineColourId,         palette::outline);
        setColour (TextEditor::focusedOutlineColourId,  palette::accent);
        setColour (CaretComponent::caretColourId,       palette::accent);

        setColour (TextButton::buttonColourId,   palette::panelLight);
        setColour (TextButton::buttonOnColourId, palette::accent.darker (0.35f));
        setColour (TextButton::textColourOffId,  palette::text);
        setColour (TextButton::textColourOnId,   Colours::white);

        setColour (ComboBox::backgroundColourId, palette::well);
        setColour (ComboBox::textColourId,       palette::text);
        setColour (ComboBox::outlineColourId,    palette::outline);
        setColour (ComboBox::arrowColourId,      palette::accent);
        setColour (ComboBox::focusedOutlineColourId, palette::accent);

        setColour (PopupMenu::backgroundColourId,            palette::panel);
        setColour (PopupMenu::textColourId,                  palette::text);
        setColour (PopupMenu::headerTextColourId,            palette::textDim);
        setColour (PopupMenu::highlightedBackgroundColourId, palette::accent.withAlpha (0.25f));
        setColour (PopupMenu::highlightedTextColourId,       Colours::white);

        setColour (ScrollBar::thumbColourId, palette::panelLight.brighter (0.35f));
        setColour (ScrollBar::trackColourId, palette::well);

        setColour (TooltipWindow::backgroundColourId, palette::panelLight);
        setColour (TooltipWindow::textColourId,       palette::text);
        setColour (TooltipWindow::outlineColourId,    palette::outline);
    }

    //==========================================================================
    // Rotary knob: accent value arc from the start of the range, shaded body, pointer
    void drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height,
                           float sliderPos, float startAngle, float endAngle,
                           juce::Slider& slider) override
    {
        using namespace juce;

        auto bounds = Rectangle<float> ((float) x, (float) y, (float) width, (float) height).reduced (4.0f);
        const float radius    = jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
        const auto  centre    = bounds.getCentre();
        const float arcWidth  = 4.0f;
        const float arcRadius = radius - arcWidth * 0.5f;
        const float angle     = startAngle + sliderPos * (endAngle - startAngle);

        Path backgroundArc;
        backgroundArc.addCentredArc (centre.x, centre.y, arcRadius, arcRadius, 0.0f, startAngle, endAngle, true);
        g.setColour (palette::well);
        g.strokePath (backgroundArc, PathStrokeType (arcWidth, PathStrokeType::curved, PathStrokeType::rounded));

        if (angle - startAngle > 0.01f)
        {
            Path valueArc;
            valueArc.addCentredArc (centre.x, centre.y, arcRadius, arcRadius, 0.0f, startAngle, angle, true);
            g.setColour (palette::accent.withAlpha (0.20f));
            g.strokePath (valueArc, PathStrokeType (arcWidth + 6.0f, PathStrokeType::curved, PathStrokeType::rounded));
            g.setColour (slider.isMouseOverOrDragging() ? palette::accent.brighter (0.2f) : palette::accent);
            g.strokePath (valueArc, PathStrokeType (arcWidth, PathStrokeType::curved, PathStrokeType::rounded));
        }

        const float bodyRadius = jmax (4.0f, arcRadius - 7.0f);
        const auto bodyRect = Rectangle<float> (bodyRadius * 2.0f, bodyRadius * 2.0f).withCentre (centre);

        g.setColour (Colours::black.withAlpha (0.3f));
        g.fillEllipse (bodyRect.translated (0.0f, 1.5f));
        g.setGradientFill (ColourGradient (palette::panelLight.brighter (0.30f), bodyRect.getX(), bodyRect.getY(),
                                           palette::panelLight.darker (0.40f),   bodyRect.getRight(), bodyRect.getBottom(), false));
        g.fillEllipse (bodyRect);
        g.setColour (palette::outline.brighter (0.3f));
        g.drawEllipse (bodyRect.reduced (0.5f), 1.0f);

        Path pointer;
        pointer.addRoundedRectangle (-1.5f, -bodyRadius + 3.0f, 3.0f, bodyRadius * 0.45f, 1.5f);
        pointer.applyTransform (AffineTransform::rotation (angle).translated (centre));
        g.setColour (palette::text);
        g.fillPath (pointer);
    }

    //==========================================================================
    // Number box (Slider::LinearBarVertical): drag up/down, or click to type
    void drawLinearSlider (juce::Graphics& g, int x, int y, int width, int height,
                           float sliderPos, float minSliderPos, float maxSliderPos,
                           juce::Slider::SliderStyle style, juce::Slider& slider) override
    {
        if (style == juce::Slider::TwoValueVertical)
        {
            drawRangeSlider (g, x, y, width, height, minSliderPos, maxSliderPos, slider);
            return;
        }

        if (style != juce::Slider::LinearBarVertical)
        {
            LookAndFeel_V4::drawLinearSlider (g, x, y, width, height, sliderPos, minSliderPos, maxSliderPos, style, slider);
            return;
        }

        auto r = juce::Rectangle<float> ((float) x, (float) y, (float) width, (float) height).reduced (0.5f);
        g.setColour (palette::well);
        g.fillRoundedRectangle (r, 5.0f);

        // Thin accent bar at the bottom showing the position in the range
        const auto proportion = (float) slider.valueToProportionOfLength (slider.getValue());
        g.setColour (palette::accent.withAlpha (slider.isEnabled() ? 0.85f : 0.3f));
        g.fillRoundedRectangle (r.getX() + 3.0f, r.getBottom() - 4.0f, (r.getWidth() - 6.0f) * proportion, 2.0f, 1.0f);

        const bool active = slider.isMouseButtonDown();
        g.setColour (active ? palette::accent : (slider.isMouseOver() ? palette::outline.brighter (0.5f) : palette::outline));
        g.drawRoundedRectangle (r, 5.0f, 1.0f);
    }

    // Thumbs sit this far inside the slider's ends; the editor uses it to line the range slider up
    // with the OUT graph's 0..127 scale
    static constexpr int rangeThumbRadius = 6;

    int getSliderThumbRadius (juce::Slider& slider) override
    {
        return slider.getSliderStyle() == juce::Slider::TwoValueVertical ? rangeThumbRadius
                                                                         : LookAndFeel_V4::getSliderThumbRadius (slider);
    }

    // Min/Max range slider (Slider::TwoValueVertical): thin track, accent between the two thumbs,
    // thumbs as small tabs pointing left at the graph
    void drawRangeSlider (juce::Graphics& g, int x, int y, int width, int height,
                          float minPos, float maxPos, juce::Slider& slider)
    {
        using namespace juce;

        const float cx = (float) x + (float) width * 0.5f;
        const auto track = Rectangle<float> (cx - 2.5f, (float) y, 5.0f, (float) height);
        g.setColour (palette::well);
        g.fillRoundedRectangle (track, 2.5f);

        // Selected range (maxPos is the upper one on screen)
        const auto range = Rectangle<float>::leftTopRightBottom (track.getX(), jmin (minPos, maxPos),
                                                                 track.getRight(), jmax (minPos, maxPos));
        g.setColour (palette::accent.withAlpha (slider.isEnabled() ? 0.85f : 0.3f));
        g.fillRoundedRectangle (range, 2.5f);

        auto drawThumb = [&] (float pos, bool active)
        {
            const auto body = Rectangle<float> ((float) width - 4.0f, 10.0f).withCentre ({ cx + 1.0f, pos });
            Path tab;
            tab.startNewSubPath (body.getX() - 4.0f, pos);                 // point towards the graph
            tab.lineTo (body.getX(), body.getY());
            tab.lineTo (body.getRight(), body.getY());
            tab.lineTo (body.getRight(), body.getBottom());
            tab.lineTo (body.getX(), body.getBottom());
            tab.closeSubPath();

            g.setColour (Colours::black.withAlpha (0.4f));
            g.fillPath (tab, AffineTransform::translation (0.0f, 1.5f));
            g.setGradientFill (ColourGradient (Colour (0xffe6eaf0), 0.0f, body.getY(), Colour (0xffb2bbc9), 0.0f, body.getBottom(), false));
            g.fillPath (tab);
            g.setColour (active ? palette::accent : palette::outline.brighter (0.4f));
            g.strokePath (tab, PathStrokeType (active ? 1.5f : 1.0f));
        };

        const bool dragging = slider.isMouseButtonDown();
        drawThumb (minPos, dragging);
        drawThumb (maxPos, dragging);
    }

    //==========================================================================
    void drawButtonBackground (juce::Graphics& g, juce::Button& button,
                               const juce::Colour& backgroundColour,
                               bool shouldDrawButtonAsHighlighted,
                               bool shouldDrawButtonAsDown) override
    {
        auto bounds = button.getLocalBounds().toFloat().reduced (3.0f);
        const bool on = button.getToggleState();
        const auto onColour = button.findColour (juce::TextButton::buttonOnColourId);

        auto base = on ? onColour : backgroundColour;
        if (shouldDrawButtonAsDown)             base = base.darker (0.2f);
        else if (shouldDrawButtonAsHighlighted) base = base.brighter (0.12f);

        if (on)
        {
            g.setColour (onColour.withAlpha (0.25f));
            g.fillRoundedRectangle (bounds.expanded (2.0f), 9.0f);
        }

        g.setGradientFill (juce::ColourGradient (base.brighter (0.14f), 0.0f, bounds.getY(),
                                                 base.darker (0.14f),   0.0f, bounds.getBottom(), false));
        g.fillRoundedRectangle (bounds, 7.0f);

        g.setColour (on ? onColour.brighter (0.3f) : palette::outline.brighter (0.2f));
        g.drawRoundedRectangle (bounds.reduced (0.5f), 7.0f, 1.0f);

        // Status LED on the left for toggle buttons
        if (button.getClickingTogglesState())
        {
            const auto led = juce::Rectangle<float> (6.0f, 6.0f).withCentre ({ bounds.getX() + 11.0f, bounds.getCentreY() });
            if (on)
            {
                g.setColour (palette::accent.withAlpha (0.35f));
                g.fillEllipse (led.expanded (3.0f));
                g.setColour (palette::accent.brighter (0.4f));
            }
            else
            {
                g.setColour (palette::outline.brighter (0.4f));
            }
            g.fillEllipse (led);
        }
    }

    juce::Font getTextButtonFont (juce::TextButton&, int) override
    {
        return juce::Font (juce::FontOptions (13.0f, juce::Font::bold));
    }

    // Toggle buttons: keep the text clear of the status light on the left
    void drawButtonText (juce::Graphics& g, juce::TextButton& button, bool, bool) override
    {
        auto area = button.getLocalBounds().reduced (6, 3);
        if (button.getClickingTogglesState())
            area.removeFromLeft (14);

        g.setFont (getTextButtonFont (button, button.getHeight()));
        g.setColour (button.findColour (button.getToggleState() ? juce::TextButton::textColourOnId
                                                                : juce::TextButton::textColourOffId)
                         .withMultipliedAlpha (button.isEnabled() ? 1.0f : 0.5f));
        g.drawFittedText (button.getButtonText(), area, juce::Justification::centred, 1);
    }

    //==========================================================================
    void drawComboBox (juce::Graphics& g, int width, int height, bool isButtonDown,
                       int, int, int, int, juce::ComboBox& box) override
    {
        auto r = juce::Rectangle<float> (0.0f, 0.0f, (float) width, (float) height).reduced (0.5f);

        g.setColour (palette::well);
        g.fillRoundedRectangle (r, 5.0f);

        const bool hot = box.isMouseOver (true) || isButtonDown || box.hasKeyboardFocus (true);
        g.setColour (hot ? palette::accent.withAlpha (0.8f) : palette::outline);
        g.drawRoundedRectangle (r, 5.0f, 1.0f);

        // Chevron on the right
        const auto arrowZone = r.removeFromRight (20.0f).reduced (6.0f, 0.0f);
        juce::Path chevron;
        const auto cy = arrowZone.getCentreY();
        chevron.startNewSubPath (arrowZone.getX(), cy - 2.5f);
        chevron.lineTo (arrowZone.getCentreX(), cy + 2.5f);
        chevron.lineTo (arrowZone.getRight(), cy - 2.5f);
        g.setColour (box.isEnabled() ? palette::accent : palette::textDim);
        g.strokePath (chevron, juce::PathStrokeType (1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    juce::Font getComboBoxFont (juce::ComboBox&) override
    {
        return juce::Font (juce::FontOptions (13.0f));
    }

    void positionComboBoxText (juce::ComboBox& box, juce::Label& label) override
    {
        label.setBounds (8, 1, box.getWidth() - 28, box.getHeight() - 2);
        label.setFont (getComboBoxFont (box));
    }

    void drawPopupMenuBackground (juce::Graphics& g, int width, int height) override
    {
        auto r = juce::Rectangle<float> (0.0f, 0.0f, (float) width, (float) height);
        g.fillAll (palette::panel);
        g.setColour (palette::outline.brighter (0.2f));
        g.drawRect (r, 1.0f);
    }

    juce::Font getPopupMenuFont() override
    {
        return juce::Font (juce::FontOptions (14.0f));
    }

    //==========================================================================
    // Labels with the property "pill" set to true get a rounded background.
    void drawLabel (juce::Graphics& g, juce::Label& label) override
    {
        if (! (bool) label.getProperties().getWithDefault ("pill", false))
        {
            LookAndFeel_V4::drawLabel (g, label);
            return;
        }

        auto bounds = label.getLocalBounds().toFloat();
        g.setColour (label.findColour (juce::Label::backgroundColourId));
        g.fillRoundedRectangle (bounds, 5.0f);
        g.setColour (palette::outline);
        g.drawRoundedRectangle (bounds.reduced (0.5f), 5.0f, 1.0f);

        g.setColour (label.findColour (juce::Label::textColourId));
        g.setFont (getLabelFont (label));
        g.drawText (label.getText(), label.getLocalBounds().reduced (4, 0), label.getJustificationType(), false);
    }
};
