// Parameter table: one list drives the host parameters, the editor, presets and the manual.
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "blackcat/Core.h"

namespace bc::par
{
enum class Kind { Float, Bool, Choice };
struct Def
{
    const char* id; const char* name; Kind kind; float mn, mx, def; bool logScale; const char* choices;  // choices: "A|B|C"
    const char* unit; int dec;                                                                           // display only
};

#define F(id, name, mn, mx, def, unit, dec) { id, name, Kind::Float, mn, mx, def, false, "", unit, dec }
#define FL(id, name, mn, mx, def, unit, dec) { id, name, Kind::Float, mn, mx, def, true, "", unit, dec }
#define B(id, name, def) { id, name, Kind::Bool, 0, 1, def, false, "Off|On", "", 0 }
#define C(id, name, def, choices) { id, name, Kind::Choice, 0, 0, def, false, choices, "", 0 }

inline const Def defs[] = {
    // Tube
    F ("inG", "Input", -12, 12, 0, " dB", 1), F ("pent", "Pentode", 0, 10, 4, "", 1), F ("tri", "Triode", 0, 10, 3, "", 1),
    F ("dens", "Density", 0, 100, 30, "%", 0), F ("sat", "Saturation", 0, 10, 0, "", 1), F ("air", "Air", 0, 100, 20, "%", 0),
    F ("mix", "Mix", 0, 100, 100, "%", 0), F ("out", "Output", -12, 12, 0, " dB", 1),
    C ("satOn", "Saturation On", 0, "Off|On"), C ("alt", "Alt Tube", 0, "A|B"), C ("satF", "Sat Frequency", 1, "Low|Mid|High"), C ("cal", "Calibration", 1, "Dark|Normal|Bright"),
    // EQ boost bands (tube) and cut bands (clean)
    FL("b1f", "B1 Freq", 20, 20000, 60, "Hz", 0), F ("b1g", "B1 Gain", 0, 16, 3, " dB", 1), F ("b1q", "B1 Q", 0.3f, 3, 1, "", 2), B ("b1on", "B1 On", 1),
    FL("b2f", "B2 Freq", 20, 20000, 1000, "Hz", 0), F ("b2g", "B2 Gain", 0, 16, 2, " dB", 1), F ("b2q", "B2 Q", 0.3f, 3, 1, "", 2), B ("b2on", "B2 On", 1),
    FL("b3f", "B3 Freq", 20, 20000, 8000, "Hz", 0), F ("b3g", "B3 Gain", 0, 16, 3, " dB", 1), F ("b3q", "B3 Q", 0.3f, 3, 1, "", 2), B ("b3on", "B3 On", 1),
    FL("c1f", "C1 Freq", 20, 20000, 120, "Hz", 0), F ("c1g", "C1 Gain", -16, 0, -2, " dB", 1), F ("c1q", "C1 Q", 0.3f, 3, 1, "", 2), B ("c1on", "C1 On", 1),
    FL("c2f", "C2 Freq", 20, 20000, 2500, "Hz", 0), F ("c2g", "C2 Gain", -16, 0, -2, " dB", 1), F ("c2q", "C2 Q", 0.3f, 3, 1, "", 2), B ("c2on", "C2 On", 1),
    FL("c3f", "C3 Freq", 20, 20000, 12000, "Hz", 0), F ("c3g", "C3 Gain", -16, 0, -1, " dB", 1), F ("c3q", "C3 Q", 0.3f, 3, 1, "", 2), B ("c3on", "C3 On", 1),
    F ("hp", "HP", 20, 400, 20, "Hz", 0), F ("lp", "LP", 2000, 20000, 20000, "Hz", 0), F ("esat", "E-SAT", 0, 10, 0, "", 1), F ("eout", "EQ Out", -12, 12, 0, " dB", 1),
    C ("x2", "EQ Range", 0, "1X|2X"), C ("par", "EQ Routing", 0, "Series|Parallel"),
    // Global
    F ("turbo", "Stereo Turbo", 0, 12, 0, " ms", 1), F ("mid", "Mid", -12, 12, 0, " dB", 1), F ("side", "Side", -12, 12, 0, " dB", 1), FL("bass", "Bass Mono", 20, 300, 20, "Hz", 0),
    C ("mode", "Channel Mode", 1, "Mono|Stereo|M/S|Dual"), C ("order", "Signal Order", 0, "Tube > EQ|EQ > Tube"),
    B ("tubeOn", "Tube On", 1), B ("eqOn", "EQ On", 1),
};
#undef F
#undef FL
#undef B
#undef C

inline constexpr int count = (int) (sizeof (defs) / sizeof (defs[0]));
inline const Def* find (const juce::String& id)
{
    for (auto& d : defs) if (id == d.id) return &d;
    return nullptr;
}
inline juce::StringArray choiceList (const Def& d) { return juce::StringArray::fromTokens (d.choices, "|", ""); }

inline juce::AudioProcessorValueTreeState::ParameterLayout makeLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout l;
    for (auto& d : defs)
    {
        const juce::ParameterID pid { d.id, 1 };
        switch (d.kind)
        {
            case Kind::Float:
            {
                juce::NormalisableRange<float> r (d.mn, d.mx);
                if (d.logScale)
                    r = juce::NormalisableRange<float> (d.mn, d.mx,
                        [] (float s, float e, float n) { return s * std::pow (e / s, n); },
                        [] (float s, float e, float v) { return std::log (juce::jlimit (s, e, v) / s) / std::log (e / s); }, {});
                l.add (std::make_unique<juce::AudioParameterFloat> (pid, d.name, r, d.def,
                    juce::AudioParameterFloatAttributes().withLabel (juce::String (d.unit).trim())));
                break;
            }
            case Kind::Bool: l.add (std::make_unique<juce::AudioParameterBool> (pid, d.name, d.def > 0.5f)); break;
            case Kind::Choice: l.add (std::make_unique<juce::AudioParameterChoice> (pid, d.name, choiceList (d), (int) d.def)); break;
        }
    }
    return l;
}

// Reads every parameter into the core's struct. Safe on the audio thread (atomics only).
struct Reader
{
    explicit Reader (juce::AudioProcessorValueTreeState& a) { for (int i = 0; i < count; ++i) raw[i] = a.getRawParameterValue (defs[i].id); }
    float v (const char* id) const { for (int i = 0; i < count; ++i) if (std::strcmp (defs[i].id, id) == 0) return raw[i]->load(); return 0.0f; }
    bc::Params read() const
    {
        bc::Params p;
        auto g = [this] (int i) { return raw[i]->load(); };
        int i = 0;
        p.inG = g (i++); p.pent = g (i++); p.tri = g (i++); p.dens = g (i++); p.sat = g (i++); p.air = g (i++); p.mix = g (i++); p.out = g (i++);
        p.satOn = (int) g (i++); p.alt = (int) g (i++); p.satF = (int) g (i++); p.cal = (int) g (i++);
        for (int b = 0; b < 6; ++b) { p.f[b] = g (i++); p.g[b] = g (i++); p.q[b] = g (i++); p.on[b] = g (i++) > 0.5f; }
        p.hp = g (i++); p.lp = g (i++); p.esat = g (i++); p.eout = g (i++); p.x2 = (int) g (i++); p.par = (int) g (i++);
        p.turbo = g (i++); p.mid = g (i++); p.side = g (i++); p.bass = g (i++); p.mode = (int) g (i++); p.order = (int) g (i++);
        p.tubeOn = g (i++) > 0.5f; p.eqOn = g (i++) > 0.5f;
        return p;
    }
    std::atomic<float>* raw[64] {};
};
}  // namespace bc::par
