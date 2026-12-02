// Renders the plugin window offscreen to a PNG, for checking the layout without a host.
// MyPatEdSnapshot <out.png> [pattern.mid] [width height] [key ...]
// Keys are pressed in the editor before the snapshot, e.g.  right  ctrl+a  shift+right  p  7
// (names: left right up down del esc, or a single character; modifiers ctrl+ shift+ alt+)
// banks renders the chord bank editor to <out>-banks.png (reads RealGuitar's file, never saves); picker renders the chord picker of the first chord to <out>-picker.png; bank=classic:<name> picks a RealGuitar user chord bank; key=N picks key N (scale * 12 + tonic) in the Key box menu, as a click would, and prints the ticks
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include <iostream>

#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "ui/PatLookAndFeel.h"
#include "ui/ToolsPanel.h"
#include "ui/ChordBankEditor.h"
#include "ui/ChordLane.h"

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter();

int main (int argc, char* argv[])
{
    juce::ScopedJuceInitialiser_GUI gui;

    if (argc < 2)
    {
        std::cout << "MyPatEdSnapshot <out.png> [pattern.mid] [width height]" << std::endl;
        return 1;
    }

    std::unique_ptr<juce::AudioProcessor> proc (createPluginFilter());
    auto* p = dynamic_cast<MyPatEdAudioProcessor*> (proc.get());
    p->prepareToPlay (48000.0, 512);

    if (argc >= 3)
    {
        const auto r = p->loadPatternFile (juce::File (juce::String::fromUTF8 (argv[2])));
        std::cout << (r.ok ? "loaded " : "load failed ") << r.error << std::endl;
    }

    std::unique_ptr<juce::AudioProcessorEditor> ed (p->createEditor());
    if (argc >= 5)
        ed->setSize (juce::String (argv[3]).getIntValue(), juce::String (argv[4]).getIntValue());

    for (int i = 5; i < argc; ++i)
    {
        auto spec = juce::String (argv[i]).toLowerCase();
        int mods = 0;
        for (auto [name, flag] : { std::pair<const char*, int> { "ctrl+", juce::ModifierKeys::ctrlModifier },
                                   { "shift+", juce::ModifierKeys::shiftModifier }, { "alt+", juce::ModifierKeys::altModifier } })
            if (spec.contains (name)) { mods |= flag; spec = spec.replace (name, ""); }

        if (spec.startsWith ("bank="))
        {
            p->setChordBankId (juce::String (argv[i]).fromFirstOccurrenceOf ("=", false, false));   // keeps the case
            if (auto* pe = dynamic_cast<MyPatEdAudioProcessorEditor*> (ed.get()))
                pe->repaint();
            continue;
        }

        if (spec == "shape")
        {
            if (auto* pe = dynamic_cast<MyPatEdAudioProcessorEditor*> (ed.get()))
                pe->perform (MyPatEdAudioProcessorEditor::Command::toggleShape);
            continue;
        }

        if (spec.startsWith ("key="))
        {
            std::function<MenuBox* (juce::Component&)> find = [&find] (juce::Component& c) -> MenuBox*
            {
                if (auto* m = dynamic_cast<MenuBox*> (&c)) return m;
                for (auto* child : c.getChildren())
                    if (auto* m = find (*child)) return m;
                return nullptr;
            };

            if (auto* box = find (*ed))
            {
                box->onResult (spec.fromFirstOccurrenceOf ("=", false, false).getIntValue() + 2);
                const auto menu = box->getMenu();
                for (juce::PopupMenu::MenuItemIterator it (menu, true); it.next();)
                    if (it.getItem().isTicked)
                        std::cout << "ticked: " << it.getItem().text << std::endl;
                std::cout << "box: " << box->getText() << std::endl;
            }
            continue;
        }

        int code = 0;
        if (spec == "left") code = juce::KeyPress::leftKey;
        else if (spec == "right") code = juce::KeyPress::rightKey;
        else if (spec == "up") code = juce::KeyPress::upKey;
        else if (spec == "down") code = juce::KeyPress::downKey;
        else if (spec == "del") code = juce::KeyPress::deleteKey;
        else if (spec == "esc") code = juce::KeyPress::escapeKey;
        else if (spec.length() == 1) code = (int) spec.toUpperCase()[0];

        if (code != 0)
            ed->keyPressed (juce::KeyPress (code, juce::ModifierKeys (mods), 0));
    }


    // Let pending async updates (tree layout, repaints) run before the snapshot
    juce::Timer::callAfterDelay (300, [] { juce::MessageManager::getInstance()->stopDispatchLoop(); });
    juce::MessageManager::getInstance()->runDispatchLoop();

    const auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
    juce::File out (juce::File::getCurrentWorkingDirectory().getChildFile (juce::String::fromUTF8 (argv[1])));
    out.deleteFile();
    juce::FileOutputStream os (out);
    juce::PNGImageFormat png;
    const bool ok = os.openedOk() && png.writeImageToStream (img, os);
    std::cout << (ok ? "wrote " : "failed ") << out.getFullPathName() << std::endl;

    // The chord picker of the first chord, when asked for: <out>-picker.png
    for (int i = 5; i < argc; ++i)
        if (juce::String (argv[i]) == "picker")
        {
            std::function<ChordLane* (juce::Component&)> find = [&find] (juce::Component& c) -> ChordLane*
            {
                if (auto* l = dynamic_cast<ChordLane*> (&c)) return l;
                for (auto* child : c.getChildren())
                    if (auto* l = find (*child)) return l;
                return nullptr;
            };
            if (auto* lane = find (*ed))
                if (auto picker = lane->makePicker (0))
                {
                    struct Backdrop : juce::Component { void paint (juce::Graphics& g) override { g.fillAll (palette::panel); } } back;
                    back.setSize (picker->getWidth(), picker->getHeight());
                    back.addAndMakeVisible (*picker);
                    const auto pickerImg = back.createComponentSnapshot (back.getLocalBounds(), true, 1.0f);
                    const auto pickerFile = out.getSiblingFile (out.getFileNameWithoutExtension() + "-picker.png");
                    pickerFile.deleteFile();
                    juce::FileOutputStream ps (pickerFile);
                    png.writeImageToStream (pickerImg, ps);
                    back.removeAllChildren();
                }
        }

    // The chord bank editor, when asked for: <out>-banks.png
    for (int i = 5; i < argc; ++i)
        if (juce::String (argv[i]) == "banks")
        {
            PatLookAndFeel laf;
            ChordBankEditor banks (*p, {});
            banks.setLookAndFeel (&laf);
            banks.setSize (ChordBankEditor::defaultWidth, ChordBankEditor::defaultHeight);
            const auto bankImg = banks.createComponentSnapshot (banks.getLocalBounds(), true, 1.0f);
            const auto file = out.getSiblingFile (out.getFileNameWithoutExtension() + "-banks.png");
            file.deleteFile();
            juce::FileOutputStream bs (file);
            png.writeImageToStream (bankImg, bs);
            banks.setLookAndFeel (nullptr);
        }

    // The Tools panel too (it opens in a call-out in the plugin): <out>-tools.png
    {
        PatLookAndFeel laf;
        juce::LookAndFeel::setDefaultLookAndFeel (&laf);
        rgpe::EditContext ctx (*p);
        ToolsPanel panel (ctx, [] { return 0; }, [] (bool) {});
        struct Backdrop : juce::Component { void paint (juce::Graphics& g) override { g.fillAll (palette::panel); } } back;
        back.setSize (panel.getWidth(), panel.getHeight());
        back.addAndMakeVisible (panel);
        const auto toolsImg = back.createComponentSnapshot (back.getLocalBounds(), true, 1.0f);
        const auto toolsFile = out.getSiblingFile (out.getFileNameWithoutExtension() + "-tools.png");
        toolsFile.deleteFile();
        juce::FileOutputStream ts (toolsFile);
        png.writeImageToStream (toolsImg, ts);
        back.removeAllChildren();
        juce::LookAndFeel::setDefaultLookAndFeel (nullptr);
    }

    ed.reset();
    return ok ? 0 : 1;
}
