#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "Stroke.h"

class ScrapeProcessor : public juce::AudioProcessor, private juce::Timer, private juce::Thread
{
public:
    ScrapeProcessor();
    ~ScrapeProcessor() override { stopTimer(); stopThread (4000); }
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

    // Strokes: 0 is the last one, 1 to 8 are kept. All from the message thread.
    using Kept = std::shared_ptr<const scrape::Stroke>;
    static constexpr int shelves = 9;
    Kept stroke (int) const;
    void keep (int, Kept);
    int chosen() const { return (int) value ("stroke"); }
    void playAgain() { asked = true; }
    /** The chosen stroke with the present settings, as a WAV file. */
    bool writeWav (const juce::File&) const;
    /** Takes a stroke that has just been finished off the audio thread. A timer does this. */
    void collect();
    std::atomic<int> changes { 0 };

    /** From the window: where the coin is now. The three automated controls are moved too, so that a song can record them. */
    void hand (const scrape::Hand&);

    juce::AudioProcessorValueTreeState state;
    // For the picture.
    std::array<std::atomic<float>, scrape::strings> swing {};
    std::atomic<float> turns { 0 }, level { 0 };
    std::atomic<int> blocks { 0 };
    std::atomic<float> shownAcross { 0 }, shownAlong { 0 }; std::atomic<bool> repeating { false };

private:
    float value (const char* id) const { return state.getRawParameterValue (id)->load(); }
    scrape::Engine engine;
    juce::AbstractFifo queue { 1024 };
    std::array<scrape::Hand, 1024> moves;
    std::atomic<bool> lifted { false };       // even if the queue is full, the coin must come off

    // Being recorded, on the audio thread, and handed over when finished.
    void record (const scrape::Hand&);
    scrape::Stroke recording, finished; std::atomic<bool> ready { false }; bool isRecording = false; int64_t clock = 0, began = 0;

    // Shared by the threads. A stroke or take that is replaced waits in the old list until nobody is using it, so that the audio thread never frees memory.
    mutable juce::SpinLock shelfLock, takeLock; std::array<Kept, shelves> shelf; std::vector<Kept> oldStrokes;

    /** One stroke on one string, turned over beforehand, since its end has to come first. */
    struct Key { Kept stroke; double size = 0, edge = 0, damping = 0, press = 0, rate = 0; bool operator== (const Key&) const; };
    struct Take { Key key; std::vector<float> sound; };
    using TakePointer = std::shared_ptr<const Take>;
    Key keyNow() const; TakePointer take (const Key&, int string, scrape::Engine&) const; void put (int string, TakePointer);
    void run() override; void timerCallback() override { collect(); }
    std::array<TakePointer, scrape::strings> takes; std::vector<TakePointer> oldTakes;

    // Playing back, on the audio thread.
    scrape::Settings settings() const;
    void begin (int note, float velocity); bool beginOver (int string, float velocity); void silence();
    struct Reel { TakePointer take; size_t at = 0; float gain = 0, goal = 0; }; std::array<Reel, 2> reels;
    scrape::Player player; Kept playing; scrape::Random chance; std::atomic<bool> asked { false }, held { false };
    float weight = 1, weightGoal = 1, waitingVelocity = 0; int waiting = -1, waited = 0; double keyPress = 0; bool automated = false;
};
