// Loads the built VST3 as a DAW would. Usage: host_test plugin.vst3
#include <juce_audio_processors/juce_audio_processors.h>
#include <cstdio>
using namespace juce;
static int failures = 0;
static void check (bool ok, const String& what) { std::printf ("%s  %s\n", ok ? "ok  " : "FAIL", what.toRawUTF8()); failures += ! ok; }
int main (int argc, char** argv)
{
    ScopedJuceInitialiser_GUI init; if (argc < 2) return 2;
    VST3PluginFormat format; OwnedArray<PluginDescription> found; format.findAllTypesForFile (found, String::fromUTF8 (argv[1])); check (found.size() == 1 && found[0]->isInstrument, "scans as an instrument"); if (found.isEmpty()) return 1;
    String error; auto plugin = format.createInstanceFromDescription (*found[0], 48000, 512, error); check (plugin != nullptr, "loads " + error); if (plugin == nullptr) return 1;
    plugin->prepareToPlay (48000, 512); AudioBuffer<float> b (jmax (2, plugin->getTotalNumOutputChannels()), 512); MidiBuffer m; float peak = 0; for (int i = 0; i < 200; ++i) { b.clear(); m.clear(); if (i == 5) m.addEvent (MidiMessage::noteOn (1, 40, 1.0f), 3); plugin->processBlock (b, m); peak = jmax (peak, b.getMagnitude (0, 512)); }
    check (peak == 0, "silent until it is scraped");
    AudioProcessorParameter* press = nullptr; for (auto* q : plugin->getParameters()) if (q->getName (64) == "Press") press = q; check (press != nullptr, "has its controls"); if (press == nullptr) return 1;
    press->setValue (0.7f); plugin->processBlock (b, m); MemoryBlock s; plugin->getStateInformation (s); press->setValue (0.1f); plugin->processBlock (b, m); plugin->setStateInformation (s.getData(), (int) s.getSize()); check (std::abs (press->getValue() - 0.7f) < 0.01f, "a song keeps the settings: " + String (press->getValue(), 2));
    { std::unique_ptr<AudioProcessorEditor> e (plugin->createEditorIfNeeded()); check (e != nullptr && e->getWidth() > 500, "its window opens"); }
    plugin->releaseResources(); std::printf ("\n%d failure(s)\n", failures); return failures != 0;
}
