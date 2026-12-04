#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "Parameters.h"
#include "blackcat/Core.h"

class BlackCatProcessor : public juce::AudioProcessor
{
public:
    BlackCatProcessor();
    ~BlackCatProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Black Cat"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    juce::AudioProcessorValueTreeState apvts;
    double sampleRateNow() const { return sr; }

    // Peak meters, linear, written by the audio thread and read (and cleared) by the editor.
    std::atomic<float> mIn[2] { { 0.f }, { 0.f } }, mOut[2] { { 0.f }, { 0.f } };

private:
    bc::par::Reader reader;
    bc::Engine engine;
    double sr = 44100.0;
    juce::AudioBuffer<float> scratch;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BlackCatProcessor)
};
