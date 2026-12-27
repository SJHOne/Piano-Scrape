#include "Editor.h"
using namespace juce;
using namespace scrape;
static const Colour pencil { 0xff343236 }, red { 0xff96281e };

Board::Board (ScrapeProcessor& p, art::Backdrop& b) : backdrop (b), processor (p) { setTitle ("Strings"); setMouseCursor (MouseCursor::NoCursor); startTimerHz (60); }
Line<float> Board::string (int i) const { const float y = firstY - gap * (float) i; return { left, y, left + reach * (float) (metres (i) / metres (0)), y - 6 }; }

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
/** Smears a string up and down in the picture, most in its middle. Nothing at all puts it back as it was. */
void Board::blurred (int i, float much)
{
    const float k = backdrop.scale; const auto l = string (i); const Image::BitmapData from (backdrop.image, Image::BitmapData::readOnly), to (live, Image::BitmapData::writeOnly); const int half = roundToInt (10.5f * k), x0 = roundToInt (l.getStartX() * k), x1 = jmin (from.width, roundToInt (l.getEndX() * k)), above = roundToInt (top * k);
    int sum[3][160];
    for (int x = x0; x < x1; ++x)
    {
        const float u = (float) (x - x0) / (float) (x1 - x0); const int c = roundToInt ((top + l.getStartY() - 6 * u) * k), wide = roundToInt (256 * much * k * std::sin (MathConstants<float>::pi * u)), a = (wide + 255) / 256, part = wide - 256 * (a - 1), n = 2 * (half + a) + 1, first = jlimit (0, jmax (0, from.height - n), c - half - a);
        const uint8* p = from.getPixelPointer (x, first); uint8* q = to.getPixelPointer (x, first + a - above); if (n > 158) continue;
        if (a == 0) { for (int y = 0; y <= 2 * half; ++y, p += from.lineStride, q += to.lineStride) *(PixelARGB*) q = *(const PixelARGB*) p; continue; }
        sum[0][0] = sum[1][0] = sum[2][0] = 0; for (int y = 0; y < n; ++y, p += from.lineStride) for (int z = 0; z < 3; ++z) sum[z][y + 1] = sum[z][y] + p[z];
        // The outermost dots count in part, or the blur would grow along the string in steps.
        const int w = 2 * a + 1, by = (1 << 24) / (256 * (w - 2) + 2 * part); for (int y = 0; y <= 2 * half; ++y, q += to.lineStride) { for (int z = 0; z < 3; ++z) { const int inner = sum[z][y + w - 1] - sum[z][y + 1], all = sum[z][y + w] - sum[z][y]; q[z] = (uint8) jmin ((int64) 255, ((int64) (256 * inner + part * (all - inner)) * by + (1 << 23)) >> 24); } q[3] = 255; }
    }
}
void Board::paint (Graphics& g)
{
    backdrop.fit (g);
    if (liveScale != backdrop.scale)
    {
        // The names of the notes are written on the iron once, and then belong to the picture.
        liveScale = backdrop.scale; const char* const names[] = { "A", "A#", "B", "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#" }; { Graphics p (backdrop.image); p.addTransform (AffineTransform::scale (liveScale)); p.setColour (Colour (0xff2a1808)); for (int i = 0; i < strings; ++i) { const String n (names[i % 12]); p.setFont (art::face (n.length() > 1 ? 9.5f : 11.0f, true)); p.drawText (n, Rectangle<float> (1, top + firstY - gap * (float) i - 8, 24, 16), Justification::centred); } }
        live = backdrop.image.getClippedImage ({ 0, roundToInt (top * liveScale), backdrop.image.getWidth(), roundToInt (510 * liveScale) }).createCopy(); shown.fill (0);
    }
    for (int i = 0; i < strings; ++i) { const float now = jmin (6.0f, std::sqrt (moving[(size_t) i]) * 5), much = now * liveScale < 0.5f ? 0.0f : now; auto& was = shown[(size_t) i]; if (std::abs (much - was) > 0.25f || (much == 0 && was != 0)) { blurred (i, much); was = much; } }
    g.setImageResamplingQuality (Graphics::mediumResamplingQuality); backdrop.draw (g, live, 0);
    if (processor.repeating && ! down) art::coin (g, string (jlimit (0, strings - 1, roundToInt (processor.shownAcross.load()))).getPointAlongLineProportionally (jlimit (0.0f, 1.0f, processor.shownAlong.load())), 0, 0.8f);
    if (pointer.x > -50)
    {
        const float press = jlimit (0.0f, 1.0f, processor.state.getRawParameterValue ("press")->load() / 10 + extra); const auto l = string (groove); auto c = pointer;
        if (down) c = l.getPointAlongLineProportionally (jlimit (0.0f, 1.0f, (pointer.x - l.getStartX()) / (l.getEndX() - l.getStartX())));
        art::coin (g, c.translated (0, down ? 4 * press : 0), down ? 0.0f : 1.0f, down || ! processor.repeating ? 1.0f : 0.5f, down ? 0.16f * press : 0);
    }
    if (idle >= 40) { const auto r = getLocalBounds().toFloat().removeFromBottom (44).withTrimmedBottom (14).reduced (170, 0); g.setColour (Colours::black.withAlpha (0.75f)); g.fillRoundedRectangle (r, 5); g.setColour (art::cream); g.setFont (art::face (14)); g.drawText ("No sound is being asked for: check the audio settings, or that this track is switched on.", r, Justification::centred); }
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
    // A card, laid down by hand: never quite straight.
    const float turned[] = { 0.4f, -0.7f, 0.8f, -0.3f, 0.6f, -0.9f, 0.3f, 0.9f, -0.5f }; const auto r = getLocalBounds().toFloat().reduced (3, 2.5f); g.addTransform (AffineTransform::rotation (degreesToRadians (turned[index]), r.getCentreX(), r.getCentreY()));
    const bool on = processor.chosen() == index; for (int k = 3; k > 0; --k) { g.setColour (Colours::black.withAlpha (0.16f)); g.fillRoundedRectangle (r.translated (0.6f * (float) k, 0.8f * (float) k), 1.5f); }
    g.setColour (on ? Colour (0xfffbf2d8) : Colour (0xffe6dcc2)); g.fillRect (r); g.setColour (Colour (0x507896aa)); for (int k = 0; k < 3; ++k) g.fillRect (r.getX(), r.getY() + 27 + 13.5f * (float) k, r.getWidth(), 0.7f);
    if (on || wanted) { g.setColour (wanted ? Colour (0xff2c6a35) : red); g.drawRect (r.reduced (1), wanted ? 2.5f : 1.5f); }
    g.setFont (art::face (12, true)); g.setColour (on ? red : art::ink); g.drawText (index == 0 ? "Last" : String (index), r.reduced (5, 3).removeFromTop (15), Justification::left);
    const auto k = processor.stroke (index); if (k == nullptr) return;
    // Time goes along; the place on the string goes up, and each string a little higher.
    const auto a = r.reduced (6, 6).withTrimmedTop (13); Path p; bool begun = false; const double all = jmax (0.05, k->seconds()); for (auto& m : k->moves) { const Point<float> c (a.getX() + a.getWidth() * (float) (m.at / all), a.getBottom() - a.getHeight() * (float) jlimit (0.0, 1.0, 0.6 * m.hand.along + 0.4 * m.hand.across / (strings - 1))); if (begun) p.lineTo (c); else p.startNewSubPath (c); begun = true; }
    g.setColour (pencil); g.strokePath (p, PathStrokeType (1.8f, PathStrokeType::curved));
}

void Handle::paint (Graphics& g)
{
    // A luggage label.
    g.addTransform (AffineTransform::rotation (-0.008f, (float) getWidth() / 2, (float) getHeight() / 2)); const auto r = getLocalBounds().toFloat().reduced (2, 2.5f); Path p; p.startNewSubPath (r.getX() + 11, r.getY()); p.lineTo (r.getTopRight()); p.lineTo (r.getBottomRight()); p.lineTo (r.getX() + 11, r.getBottom()); p.lineTo (r.getX(), r.getBottom() - 8); p.lineTo (r.getX(), r.getY() + 8); p.closeSubPath();
    for (int k = 3; k > 0; --k) { g.setColour (Colours::black.withAlpha (0.16f)); g.fillPath (p, AffineTransform::translation (0.6f * (float) k, 0.7f * (float) k)); } g.setColour (Colour (isMouseOver() ? 0xffdcb87c : 0xffceaa70)); g.fillPath (p);
    const Point<float> eye (r.getX() + 13, r.getCentreY()); g.setColour (red); g.fillEllipse (Rectangle<float> (10, 10).withCentre (eye)); g.setColour (Colour (0xff1e140e)); g.fillEllipse (Rectangle<float> (4, 4).withCentre (eye)); g.setColour (art::ink); g.setFont (art::face (13)); g.drawText ("Drag as WAV", r, Justification::centred);
}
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

void Tag::paintButton (Graphics& g, bool over, bool down)
{
    const auto r = getLocalBounds().toFloat().reduced (1); g.setColour (paper ? Colour (over ? 0xffd9c9a0 : 0xffe6dcc2) : Colours::black.withAlpha (over ? 0.2f : 0.45f)); g.fillRoundedRectangle (r, 4); g.setColour (paper ? red : art::gilt.withAlpha (over ? 1.0f : 0.75f)); g.drawRoundedRectangle (r, 4, hasKeyboardFocus (true) ? 2.0f : 1.0f);
    g.setFont (art::face (12)); const auto t = r.translated (0, down ? 1.0f : 0.0f); if (paper) { g.setColour (art::ink); g.drawText (getButtonText(), t, Justification::centred); } else art::gold (g, getButtonText(), t, Justification::centred);
}

const char* const About::quote = "\xe2\x80\x9cThere arose a sound as though the very fabric of existence were being rent asunder \xe2\x80\x94 which, as it happened, was precisely what was occurring.\xe2\x80\x9d";
About::About() { setTitle ("About Piano Scrape"); setDescription ("Dedicated to Brian Hodgson. " + String::fromUTF8 (quote)); setWantsKeyboardFocus (true); setFocusContainerType (FocusContainerType::keyboardFocusContainer); addAndMakeVisible (done); done.onClick = [this] { close(); }; }
void About::show() { setVisible (true); toFront (false); if (isShowing()) done.grabKeyboardFocus(); }
bool About::keyPressed (const KeyPress& k) { if (k == KeyPress::escapeKey) close(); return true; }
void About::resized() { done.setBounds (card().toNearestInt().removeFromBottom (92).withSizeKeepingCentre (96, 28)); }
void About::paint (Graphics& g)
{
    g.fillAll (Colours::black.withAlpha (0.62f)); auto r = card(); for (int k = 6; k > 0; --k) { g.setColour (Colours::black.withAlpha (0.1f)); g.fillRoundedRectangle (r.translated (0, 1.5f * (float) k).expanded ((float) k), 5); }
    g.setColour (Colour (0xfff6ecd2)); g.fillRoundedRectangle (r, 3); g.setColour (red); g.drawRect (r.reduced (10), 1.5f); g.drawRect (r.reduced (14), 0.6f);
    r = r.reduced (56, 30); auto line = [&] (const String& t, float high, Font f, Colour c) { g.setFont (f); g.setColour (c); g.drawFittedText (t, r.removeFromTop (high).toNearestInt(), Justification::centred, 5, 1.0f); };
    line ("Piano Scrape", 40, art::face (27, true), art::ink); line ("Version " JucePlugin_VersionString, 20, art::face (11.5f), pencil); r.removeFromTop (18);
    line ("Dedicated to", 20, art::face (13, false, true), pencil); line ("Brian Hodgson", 34, art::face (22, true), red); r.removeFromTop (12);
    { const auto whole = r; r = r.reduced (36, 0); line (String::fromUTF8 (quote), 84, art::face (15.5f, false, true), art::ink); r = whole.withTop (r.getY() + 10); }
    line (String::fromUTF8 ("Copyright \xc2\xa9 2026 Stephen Hobley.\nFree software, with no warranty, under the GNU Affero General Public License, version 3.\nAn independent project, not made or endorsed by the BBC."), 48, art::face (10.5f), pencil);
}

File ScrapeEditor::manualFor (const File& program)
{
    const String name ("Piano Scrape Manual.pdf"); for (auto& f : { program.getSiblingFile (name), program.getParentDirectory().getSiblingFile ("Resources").getChildFile (name) }) if (f.existsAsFile()) return f;
    return {};
}
void ScrapeEditor::openManual()
{
    const auto f = manualFor (File::getSpecialLocation (File::currentExecutableFile));
    if (f == File() || ! f.startAsProcess()) AlertWindow::showMessageBoxAsync (MessageBoxIconType::InfoIcon, "Piano Scrape", "The manual could not be opened. It is \"Piano Scrape Manual.pdf\", which came with the plugin.");
}

ScrapeEditor::ScrapeEditor (ScrapeProcessor& p) : AudioProcessorEditor (p), processor (p), board (p, backdrop)
{
    setLookAndFeel (&style); addAndMakeVisible (content); content.setInterceptsMouseClicks (false, true); content.addAndMakeVisible (board); board.setBounds (0, 44, width, 510);
    for (int k = 0; k < ScrapeProcessor::shelves; ++k) { auto* t = tiles.add (new Tile (p, k)); content.addAndMakeVisible (t); t->setBounds (k == 0 ? 24 : 142 + 68 * (k - 1), 564, k == 0 ? 108 : 64, 72); }
    content.addAndMakeVisible (again); again.setBounds (706, 568, 116, 30); again.setTooltip ("Repeats the chosen stroke with the settings as they are now"); again.onClick = [this] { processor.playAgain(); };
    content.addAndMakeVisible (over); over.setBounds (706, 605, 116, 30); over.setClickingTogglesState (true); over.setTooltip ("Strokes are played backwards, as a tape turned over: by Play again, by keys, and in WAV files. Not while you draw"); overLink = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (p.state, "over", over);
    content.addAndMakeVisible (handle); handle.setBounds (834, 565, 244, 35); handle.setMouseCursor (MouseCursor::DraggingHandCursor); handle.setRepaintsOnMouseActivity (true); handle.setTooltip ("Drag from here to the Studio's window, a folder or a track. The file is kept in Documents, Piano Scrape"); handle.make = [this] { const auto f = inDocuments(); return processor.writeWav (f) ? f : File(); };
    content.addAndMakeVisible (saver); saver.setBounds (836, 605, 240, 30); saver.onClick = [this] { save(); };
    presets.addItemList (ScrapeProcessor::presetNames(), 1); presets.setTextWhenNothingSelected ("Choose a sound"); presets.setTitle ("Presets"); content.addAndMakeVisible (presets); presets.setBounds (190, 9, 230, 24); presets.onChange = [this] { processor.usePreset (presets.getSelectedItemIndex()); };
    struct K { const char *id, *name, *unit, *help; };
    const K ks[] = { { "press", "Press", "", "How hard the coin is pressed. The wheel does the same while you scrape. Harder is darker and grittier" }, { "edge", "Edge", "", "From a blunt key to a sharp coin" }, { "damping", "Damping", "", "A hand resting on the strings. Up is softer, down lets them ring" }, { "tapespeed", "Tape speed", " st", "The scrape as if taped and slowed down, in semitones" }, { "vary", "Vary", "", "Makes each repeat of a stroke a little different. At 0 they are all the same" }, { "output", "Output", " dB", "" } };
    int x = 10;
    for (auto& k : ks)
    {
        if (&k - ks == 5) x = 940; auto* s = knobs.add (new Slider (Slider::RotaryHorizontalVerticalDrag, Slider::TextBoxBelow)); s->setTextBoxStyle (Slider::TextBoxBelow, false, 80, 18); s->setTitle (k.name); s->setTooltip (k.help); s->setTextValueSuffix (k.unit); content.addAndMakeVisible (s); s->setBounds (x, 671, 110, 106);
        knobLinks.add (new AudioProcessorValueTreeState::SliderAttachment (p.state, k.id, *s)); x += 125;
    }
    const K ts[] = { { "tape", "Tape", "", "Tape recorded too loud: squashes and softens" }, { "tone", "Tone", "", "The balance of the finished groans" }, { "echo", "Echo", "", "Repeats off tape" }, { "plate", "Plate", "", "A metal plate, as a room" } }; int i = 0;
    for (auto& t : ts) { auto* b = toggles.add (new ToggleButton (t.name)); b->setTooltip (t.help); content.addAndMakeVisible (b); b->setBounds (690 + 120 * (i % 2), 680 + 40 * (i / 2), 110, 40); toggleLinks.add (new AudioProcessorValueTreeState::ButtonAttachment (p.state, t.id, *b)); ++i; }
    content.addAndMakeVisible (help); help.setBounds (802, 9, 48, 25); help.setTooltip ("Opens the manual, a PDF"); help.onClick = [this] { openManual(); };
    content.addAndMakeVisible (about); about.setBounds (856, 9, 52, 25); about.setTooltip ("What this is, and whom it is for"); about.onClick = [this] { card.show(); }; content.addChildComponent (card); card.setBounds (0, 0, width, height);
    setResizable (true, true); getConstrainer()->setFixedAspectRatio ((double) width / height); setResizeLimits (width * 2 / 3, height * 2 / 3, width * 2, height * 2); setSize (width, height); startTimerHz (20);
}
void ScrapeEditor::paint (Graphics& g)
{
    backdrop.fit (g); g.addTransform (AffineTransform::scale ((float) getWidth() / width)); g.setImageResamplingQuality (Graphics::mediumResamplingQuality); backdrop.draw (g, backdrop.image, 0);
    g.setFont (art::face (21, true)); art::gold (g, "Piano Scrape", { 34, 6, 152, 30 }, Justification::centredLeft);
    g.setFont (art::face (12, false, true)); const float turns = processor.turns; art::gold (g, turns > 20 ? String (roundToInt (turns / 10) * 10) + " turns of copper a second" : "Hold the mouse button and draw along a string, or across them", { 440, 7, 356, 28 }, Justification::centredLeft);
    const float db = Decibels::gainToDecibels (processor.level.load(), -50.0f); g.setColour (db > -3 ? Colour (0xffe04a30) : Colour (0xffe2a03c)); g.fillRoundedRectangle (922.0f, 19.0f, 136 * jlimit (0.0f, 1.0f, (db + 50) / 50), 5.0f, 2);
    g.setFont (art::face (13.5f)); for (int k = 0; k < knobs.size(); ++k) { auto* s = knobs[k]; art::gold (g, s->getTitle(), { (float) s->getX(), 651, 110, 20 }, Justification::centred); }
}
void ScrapeEditor::resized() { content.setBounds (0, 0, width, height); content.setTransform (AffineTransform::scale ((float) getWidth() / width)); }
