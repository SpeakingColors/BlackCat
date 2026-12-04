#include "PluginProcessor.h"
#include "PluginEditor.h"

BlackCatProcessor::BlackCatProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true).withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "STATE", bc::par::makeLayout()), reader (apvts)
{
}

bool BlackCatProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto in = l.getMainInputChannelSet(), out = l.getMainOutputChannelSet();
    return in == out && (in == juce::AudioChannelSet::mono() || in == juce::AudioChannelSet::stereo());
}

void BlackCatProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    sr = sampleRate;
    engine.prepare (sampleRate, samplesPerBlock);
    engine.setParams (reader.read());
    setLatencySamples (engine.latency());
    scratch.setSize (1, samplesPerBlock + 64);
}

void BlackCatProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples(), nch = buffer.getNumChannels();
    for (int c = 2; c < nch; ++c) buffer.clear (c, 0, n);
    engine.setParams (reader.read());
    if (nch >= 2)
        engine.process (buffer.getWritePointer (0), buffer.getWritePointer (1), n);
    else if (nch == 1)
    {
        if (scratch.getNumSamples() < n) scratch.setSize (1, n, false, false, true);  // only if the host exceeds its promise
        auto* l = buffer.getWritePointer (0); auto* r = scratch.getWritePointer (0);
        std::memcpy (r, l, sizeof (float) * (size_t) n);
        engine.process (l, r, n);
    }
    const auto m = engine.takeMeters();
    auto bump = [] (std::atomic<float>& a, float v) { float o = a.load (std::memory_order_relaxed); while (v > o && ! a.compare_exchange_weak (o, v)) {} };
    bump (mIn[0], m.inL); bump (mIn[1], m.inR); bump (mOut[0], m.outL); bump (mOut[1], m.outR);
}

juce::AudioProcessorEditor* BlackCatProcessor::createEditor() { return new BlackCatEditor (*this); }

void BlackCatProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto state = apvts.copyState();
    state.setProperty ("version", 1, nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, dest);
}

void BlackCatProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new BlackCatProcessor(); }
