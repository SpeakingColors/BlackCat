// Factory and user presets. User presets are small JSON files in <app data>/Studio 87/Black Cat/presets.
#pragma once
#include <juce_core/juce_core.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include "../Parameters.h"
using namespace juce;

namespace bc

{
struct Preset { juce::String name; bool user = false; std::map<juce::String, float> v; };

inline File presetDir()
{
    auto base = File::getSpecialLocation (File::userApplicationDataDirectory);
   #if JUCE_MAC
    base = base.getChildFile ("Application Support");   // JUCE gives ~/Library on macOS
   #endif
    return base.getChildFile ("Studio 87").getChildFile ("Black Cat").getChildFile ("presets");
}
inline bool validPresetName (const String& n)
{
    if (n.isEmpty() || n.length() > 24) return false;
    return n.containsOnly ("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789 ._-");
}
inline std::vector<Preset> factoryPresets()
{
    return { { "Init", false, {} },
             { "Warm Master", false, { { "pent", 3 }, { "tri", 5 }, { "dens", 25 }, { "air", 25 }, { "b1f", 80 }, { "b1g", 2 }, { "c3g", -1 } } },
             { "Hard Kick Bus", false, { { "pent", 7 }, { "tri", 4 }, { "dens", 55 }, { "sat", 4 }, { "satOn", 1 }, { "b1f", 55 }, { "b1g", 5 }, { "c1f", 180 }, { "c1g", -3 } } },
             { "Open Air", false, { { "pent", 2 }, { "tri", 2 }, { "air", 60 }, { "b3f", 10000 }, { "b3g", 5 }, { "turbo", 3 } } } };
}
// parameters a preset stores (everything except the module on/off LEDs, channel mode and order)
inline bool inPreset (const String& id) { return id != "tubeOn" && id != "eqOn" && id != "mode" && id != "order"; }

inline std::vector<Preset> userPresets()
{
    std::vector<Preset> out;
    for (auto& f : presetDir().findChildFiles (File::findFiles, false, "*.bcpreset"))
    {
        auto j = JSON::parse (f);
        if (! j.isObject()) continue;
        Preset p; p.user = true; p.name = f.getFileNameWithoutExtension();
        if (auto* o = j.getProperty ("params", {}).getDynamicObject())
            for (auto& kv : o->getProperties())
                if (auto* d = par::find (kv.name.toString()); d && inPreset (kv.name.toString()) && (kv.value.isDouble() || kv.value.isInt()))
                {
                    float v = (float) (double) kv.value;
                    if (d->kind == par::Kind::Float) v = jlimit (d->mn, d->mx, v);
                    p.v[kv.name.toString()] = v;
                }
        out.push_back (p);
    }
    std::sort (out.begin(), out.end(), [] (auto& a, auto& b) { return a.name.compareIgnoreCase (b.name) < 0; });
    return out;
}
inline String presetToJson (const String& name, const std::map<String, float>& v)
{
    auto* o = new DynamicObject(); auto* pr = new DynamicObject();
    for (auto& kv : v) pr->setProperty (kv.first, kv.second);
    o->setProperty ("plugin", "Black Cat"); o->setProperty ("name", name); o->setProperty ("params", var (pr));
    return JSON::toString (var (o), false);
}
inline bool writePreset (const String& name, const std::map<String, float>& v)
{
    auto d = presetDir(); if (! d.createDirectory().wasOk()) return false;
    return d.getChildFile (name + ".bcpreset").replaceWithText (presetToJson (name, v));
}
}  // namespace bc
