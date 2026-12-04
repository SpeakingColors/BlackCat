// Renders the real editor offscreen to a PNG so it can be compared with the mockup.
// usage: BlackCatRender out.png [look 0..2] [key=value ...]   (parameter values in real units)
#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <typeinfo>

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    if (argc < 2) return 1;
    BlackCatProcessor proc;
    proc.prepareToPlay (48000.0, 512);
    int look = 0;
    for (int i = 2; i < argc; ++i)
    {
        juce::String a (argv[i]);
        if (a.containsChar ('='))
        {
            auto k = a.upToFirstOccurrenceOf ("=", false, false); auto v = a.fromFirstOccurrenceOf ("=", false, false).getFloatValue();
            if (k == "look") look = (int) v;
            else if (auto* p = proc.apvts.getParameter (k)) p->setValueNotifyingHost (p->convertTo0to1 (v));
        }
    }
    proc.apvts.state.setProperty ("look", look, nullptr);
    std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
    ed->setBounds (0, 0, 1204, 720);
    for (int i = 0; i < 3; ++i) { juce::MessageManager::getInstance()->runDispatchLoopUntil (30); }
    if (std::getenv ("BC_HIT"))
    {
        const std::pair<const char*, juce::Point<int>> pts[] = { { "tube subtitle", { 300, 87 } }, { "tube title", { 140, 87 } }, { "grip", { 69, 87 } }, { "knob", { 82, 193 } }, { "tube graphic", { 130, 150 } },
            { "tube scope", { 200, 560 } }, { "panel edge", { 52, 400 } }, { "eq subtitle", { 880, 87 } }, { "eq scope", { 900, 200 } }, { "eq label cap", { 1050, 567 } }, { "mid panel gap", { 600, 600 } }, { "turbo knob", { 602, 330 } } };
        for (auto& pt : pts) { auto* c = ed->getComponentAt (pt.second); auto* cc = ed->getChildComponent (0)->getComponentAt (pt.second); std::printf ("%-14s -> %s\n", pt.first, cc ? typeid (*cc).name() : "none"); juce::ignoreUnused (c); }
    }
    auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
    juce::File f (argv[1]); f.deleteFile();
    juce::FileOutputStream os (f); juce::PNGImageFormat png; png.writeImageToStream (img, os);
    ed.reset();
    return 0;
}
