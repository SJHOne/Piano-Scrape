#include "Processor.h"
#include "Editor.h"
using namespace juce;

static AudioProcessorValueTreeState::ParameterLayout makeParameters()
{
    AudioProcessorValueTreeState::ParameterLayout layout;
    auto number = [&] (const char* id, const char* name, float lo, float hi, float def, const char* unit, int places)
    {
        layout.add (std::make_unique<AudioParameterFloat> (ParameterID (id, 1), name, NormalisableRange<float> (lo, hi), def, AudioParameterFloatAttributes().withLabel (unit)
            .withStringFromValueFunction ([places] (float v, int) { return places > 0 ? String (v, places) : String (roundToInt (v)); })));
    };
    auto toggle = [&] (const char* id, const char* name) { layout.add (std::make_unique<AudioParameterBool> (ParameterID (id, 1), name, true)); };
    number ("press", "Press", 0, 10, 0, "", 1);
    number ("edge", "Edge", 0, 10, 0, "", 1);
    number ("damping", "Damping", 0, 10, 5, "", 1);
    number ("tapespeed", "Tape Speed", -24, 0, -12, "semitones", 1);
    toggle ("tape", "Tape"); toggle ("tone", "Tone"); toggle ("echo", "Echo"); toggle ("plate", "Plate");
    number ("output", "Output", -24, 12, 0, "dB", 1);
    StringArray names { "Last stroke" }; for (int i = 1; i < ScrapeProcessor::shelves; ++i) names.add ("Stroke " + String (i));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID ("stroke", 1), "Stroke", names, 0)); layout.add (std::make_unique<AudioParameterBool> (ParameterID ("over", 1), "Turn Over", false));
    number ("vary", "Vary", 0, 10, 0, "", 1);
    // The coin itself, so that a song can record a hand and repeat it.
    layout.add (std::make_unique<AudioParameterBool> (ParameterID ("coindown", 1), "Coin Down", false)); number ("coinstring", "Coin String", 1, scrape::strings, 8, "", 1); number ("coinplace", "Coin Place", 0, 1, 0.5f, "", 3);
    return layout;
}

ScrapeProcessor::ScrapeProcessor() : AudioProcessor (BusesProperties().withOutput ("Output", AudioChannelSet::stereo())), Thread ("Piano Scrape, turning over"), state (*this, nullptr, "PianoScrape", makeParameters())
{
    using S = scrape::Stroke; const S own[] = { S::drawn (1.3, 640, 7, 7), S::drawn (1.3, 640, 7, 7), S::drawn (2.4, 620, 5, 5, true, 0.2), S::drawn (2.2, 480, 1, 18) };       // so that a key sounds before anything has been drawn
    for (size_t i = 0; i < 4; ++i) shelf[i] = std::make_shared<const S> (own[i]);
    recording.moves.reserve (S::most + 8); finished.moves.reserve (S::most + 8); startTimerHz (30);
}

bool ScrapeProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto& s = l.getMainOutputChannelSet(); return l.inputBuses.isEmpty() && (s == AudioChannelSet::mono() || s == AudioChannelSet::stereo());
}

void ScrapeProcessor::prepareToPlay (double sampleRate, int)
{
    engine.prepare (sampleRate); queue.reset(); lifted = false; asked = false; player = {}; playing = nullptr; reels = {}; waiting = -1; chance = {}; weight = weightGoal = 1; isRecording = false; clock = 0; automated = false;
    if (! isThreadRunning()) startThread (Priority::low);
}

ScrapeProcessor::Kept ScrapeProcessor::stroke (int i) const { const SpinLock::ScopedLockType l (shelfLock); return shelf[(size_t) jlimit (0, shelves - 1, i)]; }
void ScrapeProcessor::keep (int i, Kept k)
{
    if (! isPositiveAndBelow (i, (int) shelves)) return;
    oldStrokes.reserve (oldStrokes.size() + 1); { const SpinLock::ScopedLockType l (shelfLock); std::swap (shelf[(size_t) i], k); } if (k != nullptr) oldStrokes.push_back (std::move (k));
    oldStrokes.erase (std::remove_if (oldStrokes.begin(), oldStrokes.end(), [] (const Kept& x) { return x.use_count() == 1; }), oldStrokes.end()); ++changes;
}
void ScrapeProcessor::collect() { if (! ready) return; auto k = std::make_shared<scrape::Stroke> (finished); ready = false; if (k->travel() > 0.02) keep (0, std::move (k)); }

void ScrapeProcessor::record (const scrape::Hand& h)
{
    if (h.down && ! isRecording) { isRecording = true; began = clock; recording.moves.clear(); }
    if (! isRecording) return;
    auto& m = recording.moves; const double at = (double) (clock - began) / getSampleRate(); const bool full = at > scrape::Stroke::longest || m.size() >= scrape::Stroke::most;
    auto x = h; if (h.down) x.press -= value ("press") / 10; else if (! m.empty()) { x = m.back().hand; x.down = false; } if (full) x.down = false; m.push_back ({ at, x });
    if (! x.down) { isRecording = false; if (! ready) { std::swap (recording, finished); ready = true; } }
}
void ScrapeProcessor::hand (const scrape::Hand& h)
{
    auto set = [&] (const char* id, float v, int gesture) { auto* p = state.getParameter (id); if (gesture > 0) p->beginChangeGesture(); p->setValueNotifyingHost (p->convertTo0to1 (v)); if (gesture < 0) p->endChangeGesture(); };
    const bool was = held.load(); if (h.down) held = true; const int g = h.down ? (was ? 0 : 1) : -1;
    if (h.down || was) { set ("coinstring", (float) h.across + 1, g); set ("coinplace", (float) h.along, g); set ("coindown", h.down ? 1.0f : 0.0f, g); }
    const auto w = queue.write (1);
    if (w.blockSize1 > 0) moves[(size_t) w.startIndex1] = h; else if (w.blockSize2 > 0) moves[(size_t) w.startIndex2] = h; else if (! h.down) lifted = true;
    if (! h.down) held = false;
}

scrape::Settings ScrapeProcessor::settings() const
{
    scrape::Settings s; s.size = std::pow (2.0, value ("tapespeed") / 12); s.edge = value ("edge") / 10; s.output = Decibels::decibelsToGain (value ("output"));
    const double d = value ("damping") / 5; s.damping = d <= 1 ? 0.15 + 0.85 * d : 1 + 2 * (d - 1);          // the middle is as in the trial
    s.tape = value ("tape"); s.colour = value ("tone"); s.echo = value ("echo"); s.plate = value ("plate"); return s;
}

// Turning over.
bool ScrapeProcessor::Key::operator== (const Key& k) const { auto same = [] (double a, double b) { return std::abs (a - b) < 1e-6; }; return stroke == k.stroke && same (size, k.size) && same (edge, k.edge) && same (damping, k.damping) && same (press, k.press) && same (rate, k.rate); }
ScrapeProcessor::Key ScrapeProcessor::keyNow() const { const auto s = settings(); return { stroke (chosen()), s.size, s.edge, s.damping, value ("press") / 10, getSampleRate() }; }
ScrapeProcessor::TakePointer ScrapeProcessor::take (const Key& k, int string, scrape::Engine& e) const
{
    scrape::Settings s; s.size = k.size; s.edge = k.edge; s.damping = k.damping; auto t = std::make_shared<Take>(); t->key = k; t->sound = scrape::turnedOver (e, *k.stroke, s, string - k.stroke->first(), k.press, k.rate); return t;
}
void ScrapeProcessor::put (int string, TakePointer t)
{
    oldTakes.reserve (oldTakes.size() + 1); const SpinLock::ScopedLockType l (takeLock); std::swap (takes[(size_t) string], t); if (t != nullptr) oldTakes.push_back (std::move (t));
}
void ScrapeProcessor::run()
{
    auto e = std::make_unique<scrape::Engine>();
    while (! threadShouldExit())
    {
        wait (40);
        std::vector<TakePointer> gone;              // let go of here, after the lock
        { const SpinLock::ScopedLockType l (takeLock); auto from = std::partition (oldTakes.begin(), oldTakes.end(), [] (const TakePointer& t) { return t.use_count() > 1; }); gone.assign (std::make_move_iterator (from), std::make_move_iterator (oldTakes.end())); oldTakes.erase (from, oldTakes.end()); }
        gone.clear();
        if (value ("over") < 0.5f) continue;
        const auto k = keyNow(); if (k.stroke == nullptr || k.stroke->moves.empty() || k.rate <= 0) continue;
        for (int n = 0; n < scrape::strings && ! threadShouldExit() && keyNow() == k; ++n)
        {
            const int i = (k.stroke->first() + n) % scrape::strings; { const SpinLock::ScopedLockType l (takeLock); if (auto& t = takes[(size_t) i]; t != nullptr && t->key == k) continue; }
            put (i, take (k, i, *e));
        }
    }
}

// Playing back.
void ScrapeProcessor::silence() { player.stop (engine); for (auto& x : reels) x.goal = 0; waiting = -1; }
/** note: a MIDI note, or -1 for the string it was drawn on. */
void ScrapeProcessor::begin (int note, float velocity)
{
    auto k = stroke (chosen()); if (k == nullptr || k->moves.empty()) return;
    int string = k->first(); if (note >= 0) { string = note - 21; while (string >= scrape::strings) string -= 12; while (string < 0) string += 12; }
    silence(); weightGoal = note < 0 ? 1.0f : jlimit (0.2f, 1.25f, 0.2f + velocity); keyPress = note < 0 ? 0 : 0.6 * (velocity - 0.8);
    if (value ("over") > 0.5f) { if (! beginOver (string, velocity)) { waiting = string; waited = 0; waitingVelocity = velocity; } return; }
    const double v = value ("vary") / 10; double pace = 1, nudge = 0; if (v > 0) { pace = 1 + 0.12 * v * chance.bell(); nudge = 0.06 * v * chance.bell(); } else engine.reseed();
    playing = std::move (k); player.start (playing.get(), string - playing->first(), value ("press") / 10 + keyPress, getSampleRate(), jlimit (0.5, 2.0, pace), nudge);
}
bool ScrapeProcessor::beginOver (int string, float)
{
    const auto k = keyNow(); if (k.stroke == nullptr) return true;
    TakePointer t; { const SpinLock::ScopedLockType l (takeLock); t = takes[(size_t) string]; }
    if (t == nullptr || ! (t->key == k)) { if (! isNonRealtime()) return false; auto e = std::make_unique<scrape::Engine>(); t = take (k, string, *e); put (string, t); }        // in an export there is time to wait
    if (value ("vary") <= 0) engine.reseed();
    auto& x = reels[0].gain <= reels[1].gain ? reels[0] : reels[1]; x = { std::move (t), 0, 1, 1 }; return true;
}

void ScrapeProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer& messages)
{
    ScopedNoDenormals noDenormals; const int total = buffer.getNumSamples(); if (total == 0) return;
    const auto s = settings(); const double press = value ("press") / 10;
    // Several moves may arrive at once. Spread over the block they make a smoother stroke.
    const int ready_ = queue.getNumReady(); const auto r = queue.read (ready_); int taken = 0; float peak = 0;
    auto fromHand = [&] { const auto h = moves[(size_t) (taken < r.blockSize1 ? r.startIndex1 + taken : r.startIndex2 + taken - r.blockSize1)]; ++taken; if (h.down) { silence(); weightGoal = 1; } engine.move (h); record (h); };
    // A song moving the coin. The mouse comes first.
    if (! held && ready_ == 0)
    {
        const bool down = value ("coindown") > 0.5f; if (down) { if (! automated) silence(); weightGoal = 1; engine.move ({ true, value ("coinstring") - 1.0, value ("coinplace"), press }); } else if (automated) engine.move ({}); automated = down;
    }
    else automated = false;
    if (asked.exchange (false)) begin (-1, 0.8f);
    if (waiting >= 0) { if (beginOver (waiting, waitingVelocity)) waiting = -1; else if ((waited += total) > 3 * getSampleRate()) waiting = -1; }
    player.base = press + keyPress; const float soft = (float) scrape::towards (0.004, getSampleRate());

    auto* out = buffer.getWritePointer (0); auto next = messages.begin();
    for (int i = 0; i < total; ++i)
    {
        while (taken < ready_ && (int64) taken * total <= (int64) i * ready_) fromHand();
        for (; next != messages.end() && (*next).samplePosition <= i; ++next)
        {
            const auto m = (*next).getMessage(); if (m.isNoteOn() && ! held && ! automated) begin (m.getNoteNumber(), m.getFloatVelocity()); else if (m.isAllNotesOff() || m.isAllSoundOff()) silence();
        }
        player.next (engine); double y = engine.scraped (s);
        for (auto& x : reels) if (x.take != nullptr)
        {
            if (x.at < x.take->sound.size() && (x.gain > 1e-4f || x.goal > 0)) { x.gain += soft * (x.goal - x.gain); y += x.gain * x.take->sound[x.at++]; engine.pressure (jlimit (0.0, 1.0, press + keyPress)); } else x = {};
        }
        weight += soft * (weightGoal - weight); out[i] = (float) engine.treat (y * weight); peak = jmax (peak, std::abs (out[i])); ++clock;
    }
    while (taken < ready_) fromHand();
    messages.clear(); if (lifted.exchange (false)) { const scrape::Hand up; engine.move (up); record (up); }
    for (int ch = 1; ch < buffer.getNumChannels(); ++ch) buffer.copyFrom (ch, 0, buffer, 0, 0, total);

    for (int i = 0; i < scrape::strings; ++i) swing[(size_t) i] = engine.ringing (i);
    repeating = player.playing() || automated; shownAcross = (float) engine.shownAcross(); shownAlong = (float) engine.shownAlong();
    turns = (float) engine.turnsPerSecond(); level = jmax (peak, level.load() * std::exp ((float) -total / (0.3f * (float) getSampleRate()))); ++blocks;
}

bool ScrapeProcessor::writeWav (const File& f) const
{
    const auto k = stroke (chosen()); if (k == nullptr || k->moves.empty()) return false;
    const auto y = scrape::rendered (*k, settings(), 0, value ("press") / 10, value ("over") > 0.5f, 48000); if (y.empty() || ! f.getParentDirectory().createDirectory() || ! f.deleteFile()) return false;
    std::unique_ptr<OutputStream> out = f.createOutputStream(); if (out == nullptr) return false;
    WavAudioFormat wav; auto w = wav.createWriterFor (out, AudioFormatWriterOptions().withSampleRate (48000).withNumChannels (1).withBitsPerSample (24)); if (w == nullptr) return false;
    const float* const data[] = { y.data() }; return w->writeFromFloatArrays (data, 1, (int) y.size());
}

// Saving. The strokes go beside the settings.
void ScrapeProcessor::getStateInformation (MemoryBlock& block)
{
    auto xml = state.copyState().createXml(); if (xml == nullptr) return;
    for (int i = 0; i < shelves; ++i) if (const auto k = stroke (i); k != nullptr)
    {
        MemoryOutputStream o; for (auto& m : k->moves) { for (double v : { m.at, m.hand.across, m.hand.along, m.hand.press }) o.writeDouble (v); o.writeByte (m.hand.down); }
        auto* x = xml->createNewChildElement ("STROKE"); x->setAttribute ("place", i); x->setAttribute ("moves", o.getMemoryBlock().toBase64Encoding());
    }
    copyXmlToBinary (*xml, block);
}
void ScrapeProcessor::setStateInformation (const void* data, int size)
{
    auto xml = getXmlFromBinary (data, size); if (xml == nullptr || ! xml->hasTagName (state.state.getType())) return;
    std::array<Kept, shelves> found; bool any = false;
    for (auto* x = xml->getChildByName ("STROKE"); x != nullptr;)
    {
        auto* after = x->getNextElementWithTagName ("STROKE"); const int place = x->getIntAttribute ("place", -1); MemoryBlock b;
        if (isPositiveAndBelow (place, (int) shelves) && b.fromBase64Encoding (x->getStringAttribute ("moves")) && b.getSize() % 33 == 0 && b.getSize() / 33 <= scrape::Stroke::most + 8)
        {
            MemoryInputStream in (b, false); auto k = std::make_shared<scrape::Stroke>(); double last = 0; bool good = true;
            while (! in.isExhausted()) { scrape::Move m; m.at = in.readDouble(); m.hand.across = in.readDouble(); m.hand.along = in.readDouble(); m.hand.press = in.readDouble(); m.hand.down = in.readByte() != 0; good = good && m.at >= last && m.at < 60 && std::isfinite (m.hand.across + m.hand.along + m.hand.press); last = m.at; k->moves.push_back (m); }
            if (good) { found[(size_t) place] = std::move (k); any = true; }
        }
        xml->removeChildElement (x, true); x = after;
    }
    state.replaceState (ValueTree::fromXml (*xml)); auto* down = state.getParameter ("coindown"); down->setValueNotifyingHost (0);       // a song saved in the middle of a stroke must not come back scraping
    if (any) for (int i = 0; i < shelves; ++i) keep (i, found[(size_t) i]);
}

// Each lists only what differs from the standard settings, which are the groan.
struct Preset { const char* name; std::vector<std::pair<const char*, float>> values; };
static const std::vector<Preset>& presets()
{
    static const std::vector<Preset> all { { "Groan", {} }, { "Groan, pressed hard", { { "press", 10.0f } } },
        { "Groan, turned over", { { "over", 1.0f } } },
        { "Thump", { { "tapespeed", -24.0f }, { "damping", 1.0f } } },
        { "Across the strings", { { "tapespeed", 0.0f }, { "tone", 0.0f }, { "echo", 0.0f }, { "plate", 0.0f } } },
        { "Raw scrape, sharp coin", { { "tapespeed", 0.0f }, { "edge", 10.0f }, { "tape", 0.0f }, { "tone", 0.0f }, { "echo", 0.0f }, { "plate", 0.0f } } } };
    return all;
}
StringArray ScrapeProcessor::presetNames() { StringArray n; for (auto& p : presets()) n.add (p.name); return n; }
void ScrapeProcessor::usePreset (int index)
{
    if (! isPositiveAndBelow (index, (int) presets().size())) return;
    for (auto* raw : getParameters()) if (auto* p = dynamic_cast<RangedAudioParameter*> (raw))
    {
        float v = p->getDefaultValue(); if (StringArray { "output", "stroke", "coindown", "coinstring", "coinplace" }.contains (p->getParameterID())) continue; for (auto& [id, plain] : presets()[(size_t) index].values) if (p->getParameterID() == id) v = p->convertTo0to1 (plain);
        if (std::abs (v - p->getValue()) > 1e-6f) { p->beginChangeGesture(); p->setValueNotifyingHost (v); p->endChangeGesture(); }
    }
}
AudioProcessorEditor* ScrapeProcessor::createEditor() { return new ScrapeEditor (*this); }
AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new ScrapeProcessor(); }
