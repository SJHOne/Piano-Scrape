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
    h.press = jlimit (0.0f, 1.0f, processor.state.getRawParameterValue ("press")->load() / 10 + extra); if (e.source.getType() == MouseInputSource::InputSourceType::pen && e.isPressureValid()) h.press = e.pressure;
    processor.hand (h); down = isDown; if (! down) extra = 0; pointer = e.position; repaint();
}
void Board::mouseDown (const MouseEvent& e) { if (e.mods.isLeftButtonDown()) { down = false; send (e, true); } }
void Board::mouseDrag (const MouseEvent& e) { if (down) send (e, true); }
void Board::mouseUp (const MouseEvent& e) { if (down) send (e, false); }
void Board::mouseWheelMove (const MouseEvent& e, const MouseWheelDetails& w)
{
    // While scraping, it belongs to the stroke and is kept with it. Otherwise it turns the knob.
    if (down) { const float knob = processor.state.getRawParameterValue ("press")->load() / 10; extra = jlimit (0.0f, 1.0f, knob + extra + w.deltaY * 0.4f) - knob; send (e, true); return; }
    auto* p = processor.state.getParameter ("press"); const float v = jlimit (0.0f, 1.0f, p->getValue() + w.deltaY * 0.4f); p->beginChangeGesture(); p->setValueNotifyingHost (v); p->endChangeGesture();
}
void Board::timerCallback()
{
    const int now = processor.blocks; idle = now == seen ? jmin (idle + 1, 1000) : 0; seen = now; bool any = idle == 40 || processor.repeating;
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
    if (processor.repeating && ! down)
    {
        const auto c = string (jlimit (0, strings - 1, roundToInt (processor.shownAcross.load()))).getPointAlongLineProportionally (jlimit (0.0f, 1.0f, processor.shownAlong.load())); g.setColour (Colour (0xffe8c88c).withAlpha (0.55f)); g.fillEllipse (Rectangle<float> (14, 40).withCentre (c.translated (0, -10)));
    }
    if (pointer.x > -50)
    {
        const float press = jlimit (0.0f, 1.0f, processor.state.getRawParameterValue ("press")->load() / 10 + extra); const auto l = string (groove); auto c = pointer;
        if (down) { const float t = jlimit (0.0f, 1.0f, (pointer.x - l.getStartX()) / (l.getEndX() - l.getStartX())); c = l.getPointAlongLineProportionally (t); }
        const auto coin = Rectangle<float> (14, 40).withCentre (c.translated (0, down ? -12.0f + 5 * press : -20.0f)); g.setColour (Colours::black.withAlpha (0.4f)); g.fillEllipse (coin.translated (4, down ? 3.0f : 9.0f));
        g.setColour (Colour (0xffb98a4c)); g.fillEllipse (coin); g.setColour (Colour (0xffe8c88c)); g.drawEllipse (coin.reduced (1), 1.6f);
    }
    if (idle >= 40) { g.setColour (pale); g.setFont (FontOptions (16.0f)); g.drawText ("No sound is being asked for: check the audio settings, or that this track is switched on.", getLocalBounds().removeFromBottom (26), Justification::centred); }
}

Tile::Tile (ScrapeProcessor& p, int i) : index (i), processor (p) { setTitle (i == 0 ? "Last stroke" : "Stroke " + String (i)); setTooltip (i == 0 ? "What you drew last. Drag it on to a number to keep it. The chosen stroke is the one that keys play" : "Click to choose, double-click to hear. Drag the last stroke here to keep it. Right-click to clear"); setMouseCursor (MouseCursor::PointingHandCursor); }
Tile* Tile::under (const MouseEvent& e) const { auto* p = getParentComponent(); return p == nullptr ? nullptr : dynamic_cast<Tile*> (p->getComponentAt (p->getLocalPoint (this, e.getPosition()))); }
void Tile::mouseDown (const MouseEvent& e)
{
    if (! e.mods.isPopupMenu()) return;
    PopupMenu m; const bool full = processor.stroke (index) != nullptr; if (index > 0) { m.addItem (1, "Keep the last stroke here", processor.stroke (0) != nullptr); m.addItem (2, "Clear", full); } m.addItem (3, "Play", full);
    m.showMenuAsync (PopupMenu::Options().withTargetComponent (this), [safe = SafePointer<Tile> (this)] (int r) { if (safe == nullptr || r == 0) return; auto& p = safe->processor; if (r == 1) p.keep (safe->index, p.stroke (0)); else if (r == 2) p.keep (safe->index, nullptr); else { auto* q = p.state.getParameter ("stroke"); q->setValueNotifyingHost (q->convertTo0to1 ((float) safe->index)); p.playAgain(); } });
}
void Tile::mouseDrag (const MouseEvent& e)
{
    if (e.mods.isPopupMenu() || e.getDistanceFromDragStart() < 6 || processor.stroke (index) == nullptr) return;
    setMouseCursor (MouseCursor::DraggingHandCursor); auto* t = under (e); if (t == this || (t != nullptr && t->index == 0)) t = nullptr; if (t == target.getComponent()) return;
    if (target != nullptr) { target->wanted = false; target->repaint(); } target = t; if (t != nullptr) { t->wanted = true; t->repaint(); }
}
void Tile::mouseUp (const MouseEvent& e)
{
    setMouseCursor (MouseCursor::PointingHandCursor); if (e.mods.isPopupMenu()) return;
    if (target != nullptr) { processor.keep (target->index, processor.stroke (index)); target->wanted = false; target->repaint(); target = nullptr; }
    else if (e.getDistanceFromDragStart() < 6) { auto* q = processor.state.getParameter ("stroke"); q->beginChangeGesture(); q->setValueNotifyingHost (q->convertTo0to1 ((float) index)); q->endChangeGesture(); }
}
void Tile::paint (Graphics& g)
{
    const auto r = getLocalBounds().toFloat().reduced (1.5f); const bool on = processor.chosen() == index; g.setColour (Colour (on ? 0xff4d4030 : 0xff2c2721)); g.fillRoundedRectangle (r, 4); g.setColour (wanted ? Colours::white : on ? gold.brighter (0.3f) : Colour (0xff4a4238)); g.drawRoundedRectangle (r, 4, on || wanted ? 2.0f : 1.0f);
    g.setFont (FontOptions (12.0f)); g.setColour (pale.withAlpha (on ? 1.0f : 0.7f)); g.drawText (index == 0 ? "Last" : String (index), r.reduced (5, 2).removeFromTop (14), Justification::left);
    const auto k = processor.stroke (index); if (k == nullptr) return;
    // Time goes along; the place on the string goes up, and each string a little higher.
    const auto a = r.reduced (6, 5).withTrimmedTop (12); Path p; bool begun = false; const double all = jmax (0.05, k->seconds()); for (auto& m : k->moves) { const Point<float> c (a.getX() + a.getWidth() * (float) (m.at / all), a.getBottom() - a.getHeight() * (float) jlimit (0.0, 1.0, 0.6 * m.hand.along + 0.4 * m.hand.across / (strings - 1))); if (begun) p.lineTo (c); else p.startNewSubPath (c); begun = true; }
    g.setColour (wire.brighter (0.3f)); g.strokePath (p, PathStrokeType (1.8f, PathStrokeType::curved));
}

void Handle::paint (Graphics& g) { const auto r = getLocalBounds().toFloat().reduced (1.5f); g.setColour (gold.withAlpha (0.25f)); g.fillRoundedRectangle (r, 4); g.setColour (gold.brighter (0.3f)); const float dash[] = { 4, 3 }; Path p, q; p.addRoundedRectangle (r, 4); PathStrokeType (1.2f).createDashedStroke (q, p, dash, 2); g.fillPath (q); g.setColour (pale); g.setFont (FontOptions (13.5f)); g.drawText ("Drag as WAV", r, Justification::centred); }
void Handle::mouseDrag (const MouseEvent& e)
{
    if (dragging || e.getDistanceFromDragStart() < 6 || make == nullptr) return;
    dragging = true; if (const auto f = make(); f.existsAsFile()) DragAndDropContainer::performExternalDragDropOfFiles ({ f.getFullPathName() }, false, this);
}
File ScrapeEditor::inDocuments() const { return File::getSpecialLocation (File::userDocumentsDirectory).getChildFile ("Piano Scrape").getNonexistentChildFile ("Scrape " + Time::getCurrentTime().formatted ("%Y-%m-%d %H-%M-%S"), ".wav"); }
void ScrapeEditor::save()
{
    chooser = std::make_unique<FileChooser> ("Save the chosen stroke", inDocuments(), "*.wav");
    chooser->launchAsync (FileBrowserComponent::saveMode | FileBrowserComponent::canSelectFiles | FileBrowserComponent::warnAboutOverwriting, [this] (const FileChooser& c) { const auto f = c.getResult(); if (f != File() && ! processor.writeWav (f.withFileExtension ("wav"))) AlertWindow::showMessageBoxAsync (MessageBoxIconType::WarningIcon, "Piano Scrape", "That file could not be written."); });
}
void ScrapeEditor::timerCallback()
{
    repaint (0, 0, getWidth(), getHeight() * 44 / height); const int now = processor.changes * 16 + processor.chosen(); if (now != seen) { seen = now; for (auto* t : tiles) t->repaint(); }
}

ScrapeEditor::ScrapeEditor (ScrapeProcessor& p) : AudioProcessorEditor (p), processor (p), board (p)
{
    style.setColour (Slider::rotarySliderFillColourId, gold); style.setColour (Slider::rotarySliderOutlineColourId, Colour (0xff4a4238)); style.setColour (Slider::thumbColourId, pale); style.setColour (Slider::textBoxOutlineColourId, Colours::transparentBlack);
    style.setColour (Slider::textBoxTextColourId, pale); style.setColour (Label::textColourId, pale); style.setColour (ToggleButton::textColourId, pale); style.setColour (ToggleButton::tickColourId, gold.brighter (0.4f)); style.setColour (ToggleButton::tickDisabledColourId, pale.withAlpha (0.5f)); style.setColour (ComboBox::backgroundColourId, Colour (0xff3a332b)); style.setColour (TextButton::buttonColourId, Colour (0xff3a332b)); style.setColour (TextButton::textColourOffId, pale); style.setColour (TextButton::buttonOnColourId, gold); style.setColour (TextButton::textColourOnId, Colours::black);
    setLookAndFeel (&style); addAndMakeVisible (content); content.setInterceptsMouseClicks (false, true); content.addAndMakeVisible (board); board.setBounds (0, 44, width, 510);
    for (int k = 0; k < ScrapeProcessor::shelves; ++k) { auto* t = tiles.add (new Tile (p, k)); content.addAndMakeVisible (t); t->setBounds (k == 0 ? 24 : 142 + 68 * (k - 1), 564, k == 0 ? 108 : 64, 72); }
    content.addAndMakeVisible (again); again.setBounds (706, 566, 116, 32); again.setTooltip ("Repeats the chosen stroke with the settings as they are now"); again.onClick = [this] { processor.playAgain(); };
    content.addAndMakeVisible (over); over.setBounds (706, 602, 116, 32); over.setClickingTogglesState (true); over.setTooltip ("Strokes are played backwards, as a tape turned over: by Play again, by keys, and in WAV files. Not while you draw"); overLink = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (p.state, "over", over);
    content.addAndMakeVisible (handle); handle.setBounds (836, 566, 240, 32); handle.setTooltip ("Drag from here to the Studio's window, a folder or a track. The file is kept in Documents, Piano Scrape"); handle.make = [this] { const auto f = inDocuments(); return processor.writeWav (f) ? f : File(); };
    content.addAndMakeVisible (saver); saver.setBounds (836, 602, 240, 32); saver.onClick = [this] { save(); };
    presets.addItemList (ScrapeProcessor::presetNames(), 1); presets.setTextWhenNothingSelected ("Choose a sound"); presets.setTitle ("Presets"); content.addAndMakeVisible (presets); presets.setBounds (190, 9, 230, 26); presets.onChange = [this] { processor.usePreset (presets.getSelectedItemIndex()); };
    struct K { const char *id, *name, *unit, *help; };
    const K ks[] = { { "press", "Press", "", "How hard the coin is pressed. The wheel does the same while you scrape. Harder is darker and grittier" }, { "edge", "Edge", "", "From a blunt key to a sharp coin" }, { "damping", "Damping", "", "A hand resting on the strings. Up is softer, down lets them ring" }, { "tapespeed", "Tape speed", " st", "The scrape as if taped and slowed down, in semitones" }, { "vary", "Vary", "", "Makes each repeat of a stroke a little different. At 0 they are all the same" }, { "output", "Output", " dB", "" } };
    int x = 30;
    for (auto& k : ks)
    {
        if (&k - ks == 5) x = 940; auto* s = knobs.add (new Slider (Slider::RotaryHorizontalVerticalDrag, Slider::TextBoxBelow)); s->setTextBoxStyle (Slider::TextBoxBelow, false, 80, 18); s->setTitle (k.name); s->setTooltip (k.help); s->setTextValueSuffix (k.unit); content.addAndMakeVisible (s); s->setBounds (x, 680, 110, 98);
        auto* n = names.add (new Label ({}, k.name)); n->setJustificationType (Justification::centred); content.addAndMakeVisible (n); n->setBounds (x, 658, 110, 20); knobLinks.add (new AudioProcessorValueTreeState::SliderAttachment (p.state, k.id, *s)); x += 125;
    }
    const K ts[] = { { "tape", "Tape", "", "Tape recorded too loud: squashes and softens" }, { "tone", "Tone", "", "The balance of the finished groans" }, { "echo", "Echo", "", "Repeats off tape" }, { "plate", "Plate", "", "A metal plate, as a room" } }; int i = 0;
    for (auto& t : ts) { auto* b = toggles.add (new ToggleButton (t.name)); b->setTooltip (t.help); content.addAndMakeVisible (b); b->setBounds (690 + 120 * (i % 2), 684 + 40 * (i / 2), 110, 30); toggleLinks.add (new AudioProcessorValueTreeState::ButtonAttachment (p.state, t.id, *b)); ++i; }
    setResizable (true, true); getConstrainer()->setFixedAspectRatio ((double) width / height); setResizeLimits (width * 2 / 3, height * 2 / 3, width * 2, height * 2); setSize (width, height); startTimerHz (20);
}
void ScrapeEditor::paint (Graphics& g)
{
    g.fillAll (Colour (0xff1c1916)); g.addTransform (AffineTransform::scale ((float) getWidth() / width)); g.setColour (pale); g.setFont (FontOptions (20.0f, Font::bold)); g.drawText ("Piano Scrape", 20, 8, 160, 28, Justification::centredLeft);
    g.setFont (FontOptions (13.0f)); g.setColour (pale.withAlpha (0.75f)); const float turns = processor.turns; g.drawText (turns > 20 ? String (roundToInt (turns / 10) * 10) + " turns of copper a second" : "Hold the mouse button and draw the coin along a string, or across them", 440, 8, 480, 28, Justification::centredLeft);
    const float db = Decibels::gainToDecibels (processor.level.load(), -50.0f); g.setColour (Colour (0xff3a332b)); g.fillRect (930, 18, 150, 8); g.setColour (db > -3 ? Colours::red : gold); g.fillRect (930.0f, 18.0f, 150 * (db + 50) / 50, 8.0f);
}
void ScrapeEditor::resized() { content.setBounds (0, 0, width, height); content.setTransform (AffineTransform::scale ((float) getWidth() / width)); }
