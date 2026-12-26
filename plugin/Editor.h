#pragma once
#include "Processor.h"

/** The strings. Plain drawing for now: the feel comes first. */
class Board : public juce::Component, public juce::SettableTooltipClient, private juce::Timer
{
public:
    explicit Board (ScrapeProcessor&);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent& e) override { pointer = e.position; repaint(); }
    void mouseExit (const juce::MouseEvent&) override { pointer = { -100, -100 }; repaint(); }
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    /** The ends of a string, and the string nearest to a height: the lowest is at the foot. */
    juce::Line<float> string (int) const;
    static constexpr float firstY = 470, gap = 22, left = 60;
    /** Looks at what is ringing. */
    void timerCallback() override;
private:
    void send (const juce::MouseEvent&, bool down);
    ScrapeProcessor& processor; juce::Point<float> pointer { -100, -100 }; bool down = false; int groove = 7, seen = 0, idle = 0; double shake = 0;
    std::array<float, scrape::strings> moving {};
};

class ScrapeEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit ScrapeEditor (ScrapeProcessor&);
    ~ScrapeEditor() override { setLookAndFeel (nullptr); }
    void paint (juce::Graphics&) override;
    void resized() override;
    static constexpr int width = 1100, height = 690;
private:
    void timerCallback() override { repaint (0, 0, getWidth(), getHeight() * 44 / height); }
    ScrapeProcessor& processor; juce::LookAndFeel_V4 style; juce::Component content; Board board; juce::ComboBox presets;
    juce::OwnedArray<juce::Slider> knobs; juce::OwnedArray<juce::Label> names; juce::OwnedArray<juce::ToggleButton> toggles;
    juce::OwnedArray<juce::AudioProcessorValueTreeState::SliderAttachment> knobLinks; juce::OwnedArray<juce::AudioProcessorValueTreeState::ButtonAttachment> toggleLinks;
    juce::TooltipWindow tips { this, 700 };
};
