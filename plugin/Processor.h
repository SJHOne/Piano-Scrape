#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "Engine.h"

class ScrapeProcessor : public juce::AudioProcessor
{
public:
    ScrapeProcessor();
    void prepareToPlay (double, int) override;
    void releaseResources() override {}
    void reset() override { engine.reset(); }
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    /** The mouse can start a sound when nothing is playing, so a host must never put it to sleep. */
    double getTailLengthSeconds() const override { return std::numeric_limits<double>::infinity(); }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    static juce::StringArray presetNames();
    void usePreset (int);

    /** From the window: where the coin is now. */
    void hand (const scrape::Hand&);

    juce::AudioProcessorValueTreeState state;
    // For the picture.
    std::array<std::atomic<float>, scrape::strings> swing {};
    std::atomic<float> turns { 0 }, level { 0 };
    std::atomic<int> blocks { 0 };

private:
    float value (const char* id) const { return state.getRawParameterValue (id)->load(); }
    scrape::Engine engine;
    juce::AbstractFifo queue { 1024 };
    std::array<scrape::Hand, 1024> moves;
    std::atomic<bool> lifted { false };       // even if the queue is full, the coin must come off
};
