#include "Editor.h"
using namespace juce;
using namespace scrape;
static const Colour iron { 0xff2a2622 }, gold { 0xffa8843f }, pale { 0xffeadfc4 }, wire { 0xffc07a4a };

Board::Board (ScrapeProcessor& p) : processor (p) { setTitle ("Strings"); setMouseCursor (MouseCursor::NoCursor); startTimerHz (60); }
Line<float> Board::string (int i) const { const float y = firstY - gap * (float) i, reach = 975.0f * (float) (metres (i) / metres (0)); return { left, y, left + reach, y - 6 }; }

void Board::send (const MouseEvent& e, bool isDown)
{
    // The coin rides in the groove of its string until it is well over towards the next.
    const float at = (firstY - 3 - e.position.y) / gap; if (std::abs (at - (float) groove) > (down ? 0.8f : 0.5f)) groove = jlimit (0, strings - 1, roundToInt (at));
    const auto l = string (groove); Hand h; h.down = isDown; h.across = groove; h.along = jlimit (0.0f, 1.0f, (e.position.x - l.getStartX()) / (l.getEndX() - l.getStartX()));
    h.press = processor.state.getRawParameterValue ("press")->load() / 10; if (e.source.getType() == MouseInputSource::InputSourceType::pen && e.isPressureValid()) h.press = e.pressure;
    processor.hand (h); down = isDown; pointer = e.position; repaint();
}
void Board::mouseDown (const MouseEvent& e) { if (e.mods.isLeftButtonDown()) { down = false; send (e, true); } }
void Board::mouseDrag (const MouseEvent& e) { if (down) send (e, true); }
void Board::mouseUp (const MouseEvent& e) { if (down) send (e, false); }
void Board::mouseWheelMove (const MouseEvent&, const MouseWheelDetails& w)
{
    auto* p = processor.state.getParameter ("press"); const float v = jlimit (0.0f, 1.0f, p->getValue() + w.deltaY * 0.4f); p->beginChangeGesture(); p->setValueNotifyingHost (v); p->endChangeGesture();
}
void Board::timerCallback()
{
    const int now = processor.blocks; idle = now == seen ? jmin (idle + 1, 1000) : 0; seen = now; shake += 1; bool any = idle == 40;
    for (size_t i = 0; i < moving.size(); ++i) { const float v = processor.swing[i] * (idle > 5 ? 0.0f : 1.0f); any = any || v > 0.001f || moving[i] > 0.001f; moving[i] = v; } if (any || idle > 0) repaint();
}
void Board::paint (Graphics& g)
{
    g.fillAll (iron); g.setColour (gold.darker (0.3f)); g.fillRoundedRectangle (left - 34, 24, 30, firstY, 6);
    Path bridge; bridge.startNewSubPath (string (0).getEnd().translated (4, 12)); bridge.lineTo (string (strings - 1).getEnd().translated (4, -12)); g.strokePath (bridge, PathStrokeType (14, PathStrokeType::curved, PathStrokeType::rounded));
    for (int i = 0; i < strings; ++i)
    {
        const auto l = string (i); const float thick = 2.0f + 4.0f * (float) (copper (i) / copper (0)), blur = jmin (6.0f, std::sqrt (moving[(size_t) i]) * 5);
        g.setColour (Colours::black.withAlpha (0.4f)); g.drawLine (Line<float> (l.getStart().translated (0, 4), l.getEnd().translated (0, 4)), thick);
        if (blur > 0.1f) for (int k = -2; k <= 2; ++k) { Path p; p.startNewSubPath (l.getStart()); const float off = (float) k * blur; p.quadraticTo (l.getPointAlongLineProportionally (0.5f).translated (0, off * 1.6f), l.getEnd()); g.setColour (wire.withAlpha (0.25f)); g.strokePath (p, PathStrokeType (thick)); }
        const bool chosen = i == groove && down; g.setColour (chosen ? wire.brighter (0.35f) : wire.withMultipliedAlpha (blur > 0.1f ? 0.6f : 1.0f)); g.drawLine (l, thick);
        g.setColour (Colours::black.withAlpha (0.35f)); const float dash[] = { 1.0f, 2.5f }; g.drawDashedLine (l, dash, 2, thick);
        g.setColour (pale.withAlpha (0.6f)); g.setFont (FontOptions (11.0f)); g.drawText (MidiMessage::getMidiNoteName (21 + i, true, true, 3), Rectangle<float> (left - 34, l.getStartY() - 8, 30, 16), Justification::centred);
    }
    if (pointer.x > -50)
    {
        const float press = processor.state.getRawParameterValue ("press")->load() / 10; const auto l = string (groove); auto c = pointer;
        if (down) { const float t = jlimit (0.0f, 1.0f, (pointer.x - l.getStartX()) / (l.getEndX() - l.getStartX())); c = l.getPointAlongLineProportionally (t); }
        const auto coin = Rectangle<float> (14, 40).withCentre (c.translated (0, down ? -12.0f + 5 * press : -20.0f)); g.setColour (Colours::black.withAlpha (0.4f)); g.fillEllipse (coin.translated (4, down ? 3.0f : 9.0f));
        g.setColour (Colour (0xffb98a4c)); g.fillEllipse (coin); g.setColour (Colour (0xffe8c88c)); g.drawEllipse (coin.reduced (1), 1.6f);
    }
    if (idle >= 40) { g.setColour (pale); g.setFont (FontOptions (16.0f)); g.drawText ("No sound is being asked for: check the audio settings, or that this track is switched on.", getLocalBounds().removeFromBottom (26), Justification::centred); }
}

ScrapeEditor::ScrapeEditor (ScrapeProcessor& p) : AudioProcessorEditor (p), processor (p), board (p)
{
    style.setColour (Slider::rotarySliderFillColourId, gold); style.setColour (Slider::rotarySliderOutlineColourId, Colour (0xff4a4238)); style.setColour (Slider::thumbColourId, pale); style.setColour (Slider::textBoxOutlineColourId, Colours::transparentBlack);
    style.setColour (Slider::textBoxTextColourId, pale); style.setColour (Label::textColourId, pale); style.setColour (ToggleButton::textColourId, pale); style.setColour (ToggleButton::tickColourId, gold.brighter (0.4f)); style.setColour (ToggleButton::tickDisabledColourId, pale.withAlpha (0.5f)); style.setColour (ComboBox::backgroundColourId, Colour (0xff3a332b));
    setLookAndFeel (&style); addAndMakeVisible (content); content.setInterceptsMouseClicks (false, true); content.addAndMakeVisible (board); board.setBounds (0, 44, width, 510);
    presets.addItemList (ScrapeProcessor::presetNames(), 1); presets.setTextWhenNothingSelected ("Choose a sound"); presets.setTitle ("Presets"); content.addAndMakeVisible (presets); presets.setBounds (190, 9, 230, 26); presets.onChange = [this] { processor.usePreset (presets.getSelectedItemIndex()); };
    struct K { const char *id, *name, *unit, *help; };
    const K ks[] = { { "press", "Press", "", "How hard the coin is pressed. The wheel does the same while you scrape. Harder is darker and grittier" }, { "edge", "Edge", "", "From a blunt key to a sharp coin" }, { "damping", "Damping", "", "A hand resting on the strings. Up is softer, down lets them ring" }, { "tapespeed", "Tape speed", " st", "The scrape as if taped and slowed down, in semitones" }, { "output", "Output", " dB", "" } };
    int x = 30;
    for (auto& k : ks)
    {
        if (&k - ks == 4) x = 940; auto* s = knobs.add (new Slider (Slider::RotaryHorizontalVerticalDrag, Slider::TextBoxBelow)); s->setTextBoxStyle (Slider::TextBoxBelow, false, 80, 18); s->setTitle (k.name); s->setTooltip (k.help); s->setTextValueSuffix (k.unit); content.addAndMakeVisible (s); s->setBounds (x, 584, 110, 98);
        auto* n = names.add (new Label ({}, k.name)); n->setJustificationType (Justification::centred); content.addAndMakeVisible (n); n->setBounds (x, 562, 110, 20); knobLinks.add (new AudioProcessorValueTreeState::SliderAttachment (p.state, k.id, *s)); x += 125;
    }
    const K ts[] = { { "tape", "Tape", "", "Tape recorded too loud: squashes and softens" }, { "tone", "Tone", "", "The balance of the finished groans" }, { "echo", "Echo", "", "Repeats off tape" }, { "plate", "Plate", "", "A metal plate, as a room" } }; int i = 0;
    for (auto& t : ts) { auto* b = toggles.add (new ToggleButton (t.name)); b->setTooltip (t.help); content.addAndMakeVisible (b); b->setBounds (580 + 150 * (i % 2), 588 + 40 * (i / 2), 130, 30); toggleLinks.add (new AudioProcessorValueTreeState::ButtonAttachment (p.state, t.id, *b)); ++i; }
    setResizable (true, true); getConstrainer()->setFixedAspectRatio ((double) width / height); setResizeLimits (width * 2 / 3, height * 2 / 3, width * 2, height * 2); setSize (width, height); startTimerHz (20);
}
void ScrapeEditor::paint (Graphics& g)
{
    g.fillAll (Colour (0xff1c1916)); g.addTransform (AffineTransform::scale ((float) getWidth() / width)); g.setColour (pale); g.setFont (FontOptions (20.0f, Font::bold)); g.drawText ("Piano Scrape", 20, 8, 160, 28, Justification::centredLeft);
    g.setFont (FontOptions (13.0f)); g.setColour (pale.withAlpha (0.75f)); const float turns = processor.turns; g.drawText (turns > 20 ? String (roundToInt (turns / 10) * 10) + " turns of copper a second" : "Hold the mouse button and draw the coin along a string, or across them", 440, 8, 480, 28, Justification::centredLeft);
    const float db = Decibels::gainToDecibels (processor.level.load(), -50.0f); g.setColour (Colour (0xff3a332b)); g.fillRect (930, 18, 150, 8); g.setColour (db > -3 ? Colours::red : gold); g.fillRect (930.0f, 18.0f, 150 * (db + 50) / 50, 8.0f);
}
void ScrapeEditor::resized() { content.setBounds (0, 0, width, height); content.setTransform (AffineTransform::scale ((float) getWidth() / width)); }
