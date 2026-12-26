#pragma once
#include "Processor.h"
#include "Art.h"

/** The strings. Those that sound are blurred from the picture itself. */
class Board : public juce::Component, public juce::SettableTooltipClient, private juce::Timer
{
public:
    Board (ScrapeProcessor&, art::Backdrop&);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent& e) override { pointer = e.position; repaint(); }
    void mouseExit (const juce::MouseEvent&) override { pointer = { -100, -100 }; repaint(); }
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    /** The ends of a string, and the string nearest to a height: the lowest is at the foot. */
    juce::Line<float> string (int) const;
    static constexpr float firstY = 470, gap = 22, left = 96, reach = 905, top = 44;
    /** Looks at what is ringing. */
    void timerCallback() override;
private:
    void blurred (int i, float much);
    art::Backdrop& backdrop; juce::Image live; float liveScale = 0; std::array<float, scrape::strings> shown {};
    void send (const juce::MouseEvent&, bool down);
    ScrapeProcessor& processor; juce::Point<float> pointer { -100, -100 }; bool down = false; int groove = 7, seen = 0, idle = 0; float extra = 0;
    std::array<float, scrape::strings> moving {};
};

/** One of the strokes, as a small picture. Click to choose it, double-click to play it, drag it on to another to keep it there. */
class Tile : public juce::Component, public juce::SettableTooltipClient
{
public:
    Tile (ScrapeProcessor&, int);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override { processor.playAgain(); }
    const int index;
private:
    Tile* under (const juce::MouseEvent&) const;
    ScrapeProcessor& processor; juce::Component::SafePointer<Tile> target; bool wanted = false;
};

/** Drag from here to a tape shelf, a folder or a track. */
class Handle : public juce::Component, public juce::SettableTooltipClient
{
public:
    std::function<juce::File()> make;
    void paint (juce::Graphics&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override { dragging = false; }
private: bool dragging = false;
};

/** A small brass-edged button. */
class Tag : public juce::Button
{
public:
    explicit Tag (const juce::String& t, bool onPaper = false) : juce::Button (t), paper (onPaper) { setMouseCursor (juce::MouseCursor::PointingHandCursor); }
    void paintButton (juce::Graphics&, bool, bool) override;
private: const bool paper;
};

/** What this is and whom it is for, on a card over the window. Everything behind waits until it is closed. */
class About : public juce::Component
{
public:
    About();
    void show();
    void close() { setVisible (false); }
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent& e) override { if (! card().contains (e.position)) close(); }
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override {}
    bool keyPressed (const juce::KeyPress&) override;
    Tag done { "Close", true };
    static const char* const quote;
private: juce::Rectangle<float> card() const { return getLocalBounds().toFloat().withSizeKeepingCentre (600, 430); }
};

class ScrapeEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit ScrapeEditor (ScrapeProcessor&);
    ~ScrapeEditor() override { setLookAndFeel (nullptr); }
    void paint (juce::Graphics&) override;
    void resized() override;
    static constexpr int width = 1100, height = 790;
    /** The PDF: inside the plugin's own folder, or beside the program that runs alone. A program is given to test this. */
    static juce::File manualFor (const juce::File& program);
    Tag help { "Help" }, about { "About" }; About card;
private:
    void timerCallback() override;
    void save();
    void openManual();
    juce::File inDocuments() const;
    ScrapeProcessor& processor; art::Look style; art::Backdrop backdrop; juce::Component content; Board board; juce::ComboBox presets; juce::OwnedArray<Tile> tiles; juce::TextButton again { "Play again" }, over { "Turn over" }, saver { "Save as WAV..." }; Handle handle; std::unique_ptr<juce::FileChooser> chooser; int seen = -1; std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> overLink;
    juce::OwnedArray<juce::Slider> knobs; juce::OwnedArray<juce::ToggleButton> toggles;
    juce::OwnedArray<juce::AudioProcessorValueTreeState::SliderAttachment> knobLinks; juce::OwnedArray<juce::AudioProcessorValueTreeState::ButtonAttachment> toggleLinks;
    juce::TooltipWindow tips { this, 700 };
};
