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
    return layout;
}

ScrapeProcessor::ScrapeProcessor() : AudioProcessor (BusesProperties().withOutput ("Output", AudioChannelSet::stereo())), state (*this, nullptr, "PianoScrape", makeParameters()) {}

bool ScrapeProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto& s = l.getMainOutputChannelSet(); return l.inputBuses.isEmpty() && (s == AudioChannelSet::mono() || s == AudioChannelSet::stereo());
}

void ScrapeProcessor::prepareToPlay (double sampleRate, int) { engine.prepare (sampleRate); queue.reset(); lifted = false; }

void ScrapeProcessor::hand (const scrape::Hand& h)
{
    const auto w = queue.write (1);
    if (w.blockSize1 > 0) moves[(size_t) w.startIndex1] = h; else if (w.blockSize2 > 0) moves[(size_t) w.startIndex2] = h; else if (! h.down) lifted = true;
}

void ScrapeProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer& messages)
{
    ScopedNoDenormals noDenormals; messages.clear();
    const int total = buffer.getNumSamples(); if (total == 0) return;
    scrape::Settings s;
    s.size = std::pow (2.0, value ("tapespeed") / 12); s.edge = value ("edge") / 10; s.output = Decibels::decibelsToGain (value ("output"));
    const double d = value ("damping") / 5; s.damping = d <= 1 ? 0.15 + 0.85 * d : 1 + 2 * (d - 1);          // the middle is as in the trial
    s.tape = value ("tape"); s.colour = value ("tone"); s.echo = value ("echo"); s.plate = value ("plate");

    // Several moves may arrive at once. Spread over the block they make a smoother stroke.
    const int waiting = queue.getNumReady(); const auto r = queue.read (waiting); int taken = 0; float peak = 0;
    auto* out = buffer.getWritePointer (0);
    for (int i = 0; i < total; ++i)
    {
        while (taken < waiting && (int64) taken * total <= (int64) i * waiting) { engine.move (moves[(size_t) (taken < r.blockSize1 ? r.startIndex1 + taken : r.startIndex2 + taken - r.blockSize1)]); ++taken; }
        out[i] = (float) engine.next (s); peak = jmax (peak, std::abs (out[i]));
    }
    for (; taken < waiting; ++taken) engine.move (moves[(size_t) (taken < r.blockSize1 ? r.startIndex1 + taken : r.startIndex2 + taken - r.blockSize1)]);
    if (lifted.exchange (false)) engine.move ({});
    for (int ch = 1; ch < buffer.getNumChannels(); ++ch) buffer.copyFrom (ch, 0, buffer, 0, 0, total);

    for (int i = 0; i < scrape::strings; ++i) swing[(size_t) i] = engine.ringing (i);
    turns = (float) engine.turnsPerSecond(); level = jmax (peak, level.load() * std::exp ((float) -total / (0.3f * (float) getSampleRate()))); ++blocks;
}

void ScrapeProcessor::getStateInformation (MemoryBlock& block) { if (auto xml = state.copyState().createXml()) copyXmlToBinary (*xml, block); }
void ScrapeProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size)) if (xml->hasTagName (state.state.getType())) state.replaceState (ValueTree::fromXml (*xml));
}

// Each lists only what differs from the standard settings, which are the groan.
struct Preset { const char* name; std::vector<std::pair<const char*, float>> values; };
static const std::vector<Preset>& presets()
{
    static const std::vector<Preset> all { { "Groan", {} }, { "Groan, pressed hard", { { "press", 10.0f } } },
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
        float v = p->getDefaultValue(); if (p->getParameterID() == "output") continue; for (auto& [id, plain] : presets()[(size_t) index].values) if (p->getParameterID() == id) v = p->convertTo0to1 (plain);
        if (std::abs (v - p->getValue()) > 1e-6f) { p->beginChangeGesture(); p->setValueNotifyingHost (v); p->endChangeGesture(); }
    }
}
AudioProcessorEditor* ScrapeProcessor::createEditor() { return new ScrapeEditor (*this); }
AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new ScrapeProcessor(); }
