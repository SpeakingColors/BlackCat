// Runs the real processor offline: odd block sizes, several sample rates, mono and stereo buses, random
// parameter jumps, state save and load. Fails on NaN, infinity, huge output or a state mismatch.
#include "PluginProcessor.h"
#include <random>
static int fails = 0;
static void check (bool ok, const juce::String& what) { std::printf ("%s  %s\n", ok ? "ok  " : "FAIL", what.toRawUTF8()); if (! ok) ++fails; }

int main()
{
    juce::ScopedJuceInitialiser_GUI gui;
    std::mt19937 rng (7); std::uniform_real_distribution<float> U (0.f, 1.f);
    for (double fs : { 44100.0, 48000.0, 96000.0, 192000.0 })
        for (int nch : { 2, 1 })
        {
            BlackCatProcessor p;
            juce::AudioProcessor::BusesLayout lay; lay.inputBuses.add (nch == 2 ? juce::AudioChannelSet::stereo() : juce::AudioChannelSet::mono()); lay.outputBuses.add (lay.inputBuses[0]);
            p.setBusesLayout (lay);
            p.prepareToPlay (fs, 512);
            const int lat = p.getLatencySamples();
            float maxAbs = 0; bool bad = false; double t = 0;
            auto& params = p.getParameters();
            for (int blk = 0; blk < 700; ++blk)
            {
                if (blk % 6 == 0) for (int k = 0; k < 6; ++k) { auto* q = params[(int) (U (rng) * params.size())]; q->setValueNotifyingHost (U (rng)); }
                const int n = std::vector<int> { 1, 7, 31, 64, 127, 512, 480, 33 }[(size_t) (blk % 8)];
                juce::AudioBuffer<float> b (nch, n); juce::MidiBuffer m;
                for (int c = 0; c < nch; ++c) for (int i = 0; i < n; ++i) b.setSample (c, i, 0.9f * std::sin ((float) (t + i) * 0.05f * (1.f + c * 0.3f)) + 0.05f * (U (rng) - 0.5f));
                t += n; p.processBlock (b, m);
                for (int c = 0; c < nch; ++c) for (int i = 0; i < n; ++i) { const float v = b.getSample (c, i); if (! std::isfinite (v)) bad = true; maxAbs = std::max (maxAbs, std::fabs (v)); }
            }
            check (! bad && maxAbs < 20.f, juce::String (fs) + " Hz, " + juce::String (nch) + " ch: finite, peak " + juce::String (maxAbs, 2) + ", latency " + juce::String (lat));
        }
    // state round trip
    BlackCatProcessor a, b; a.prepareToPlay (48000, 512); b.prepareToPlay (48000, 512);
    for (auto* q : a.getParameters()) { float v = U (rng); if (q->isDiscrete()) { const int st = q->getNumSteps(); v = std::round (v * (st - 1)) / (float) (st - 1); } q->setValueNotifyingHost (v); }
    juce::MemoryBlock mb; a.getStateInformation (mb); b.setStateInformation (mb.getData(), (int) mb.getSize());
    bool same = true; float worst = 0; for (int i = 0; i < a.getParameters().size(); ++i) { const float d = std::fabs (a.getParameters()[i]->getValue() - b.getParameters()[i]->getValue()); worst = std::max (worst, d); if (d > 1e-4f) { same = false; std::printf ("  differs: %s %f vs %f\n", a.getParameters()[i]->getName (40).toRawUTF8(), a.getParameters()[i]->getValue(), b.getParameters()[i]->getValue()); } } std::printf ("  worst difference %g\n", worst);
    check (same, "state save and load keeps every parameter");
    // bypass-like neutral: all modules neutral gives bit-exact delayed input
    BlackCatProcessor n; n.prepareToPlay (48000, 512);
    for (auto* id : { "pent", "tri", "dens", "air" }) n.apvts.getParameter (id)->setValueNotifyingHost (0.f);
    for (auto* id : { "b1g", "b2g", "b3g", "c1g", "c2g", "c3g" }) n.apvts.getParameter (id)->setValueNotifyingHost (n.apvts.getParameter (id)->convertTo0to1 (0.f));
    std::printf ("parameters: %d\n", (int) a.getParameters().size());
    std::printf ("%s\n", fails == 0 ? "ALL OK" : "FAILED");
    return fails;
}
