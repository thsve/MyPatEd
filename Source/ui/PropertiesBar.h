#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include "ui/EditContext.h"

// Properties of the selected strokes (Riffer's note properties): stroke type, start, length,
// velocity. Type a value, or drag up/down, or use the wheel. With several strokes selected,
// the values of the first are shown; changes apply to all (Start moves them together).
// Without a selection it shows a hint, or the last message (e.g. what was loaded).
class PropertiesBar final : public juce::Component
{
public:
    explicit PropertiesBar (rgpe::EditContext&);

    void update();   // after the riff or the selection changed
    void setMessage (const juce::String& text, bool isError);

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void setupNumberBox (juce::Slider&, const juce::String& tooltip);
    void valueChanged (juce::Slider&);
    void dragStarted();
    void dragEnded (const juce::String& actionName);

    rgpe::EditContext& ctx;

    juce::ComboBox strokeBox;
    juce::Slider startBox, lengthBox, velocityBox;

    bool dragging = false;
    rgpe::EditableRiff dragStartRiff;
    juce::String message;
    bool messageIsError = false;
    bool updating = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PropertiesBar)
};
