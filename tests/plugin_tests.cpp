// The plugin's own code, scraped with pretend mouse events. Usage: plugin_tests [picture file.png [scale [other]]], or plugin_tests wav file.wav
#include "../plugin/Editor.h"
#include <cstdio>
using namespace juce;
AudioProcessor* JUCE_CALLTYPE createPluginFilter();
static int failures = 0;
static void check (bool ok, const String& what) { std::printf ("%s  %s\n", ok ? "ok  " : "FAIL", what.toRawUTF8()); failures += ! ok; }
struct Rig
{
    std::unique_ptr<AudioProcessor> base { createPluginFilter() }; ScrapeProcessor& p = static_cast<ScrapeProcessor&> (*base); std::unique_ptr<AudioProcessorEditor> e; Board* board = nullptr; int block;
    explicit Rig (int size = 256) : block (size) { p.setRateAndBufferSizeDetails (48000, size); p.prepareToPlay (48000, size); e.reset (p.createEditor()); for (auto* c : e->getChildComponent (0)->getChildren()) if (auto* b = dynamic_cast<Board*> (c)) board = b; }
    MouseEvent event (Point<float> at, bool held) { return { Desktop::getInstance().getMainMouseSource(), at, ModifierKeys (held ? ModifierKeys::leftButtonModifier : 0), MouseInputSource::defaultPressure, 0, 0, 0, 0, board, board, Time(), at, Time(), 1, true }; }
    std::vector<float> run (double seconds) { std::vector<float> y; AudioBuffer<float> b (2, block); MidiBuffer m; for (int i = 0; i < seconds * 48000 / block; ++i) { b.clear(); p.processBlock (b, m); y.insert (y.end(), b.getReadPointer (0), b.getReadPointer (0) + block); } return y; }
    /** Draws the coin from one place to another in this many seconds, as a mouse would, and gives the sound. */
    std::vector<float> draw (Point<float> from, Point<float> to, double seconds, bool lift = true)
    {
        std::vector<float> y; board->mouseDown (event (from, true)); const int steps = roundToInt (seconds * 48000 / block);
        for (int i = 1; i <= steps; ++i) { const float t = (float) i / (float) steps; board->mouseDrag (event (from + (to - from) * (0.5f - 0.5f * std::cos (t * MathConstants<float>::pi)), true)); const auto part = run ((double) block / 48000); y.insert (y.end(), part.begin(), part.end()); }
        if (lift) board->mouseUp (event (to, false)); return y;
    }
};
static const int across = ScrapeProcessor::presetNames().indexOf ("Across the strings");
static float peak (const std::vector<float>& y, size_t from = 0) { float m = 0; for (size_t i = from; i < y.size(); ++i) m = jmax (m, std::abs (y[i])); return m; }
int main (int argc, char** argv)
{
    ScopedJuceInitialiser_GUI init;
    if (argc > 2 && String (argv[1]) == "wav") { Rig r; return r.p.writeWav (File::getCurrentWorkingDirectory().getChildFile (String::fromUTF8 (argv[2]))) ? 0 : 1; }
    if (argc > 2)
    {
        Rig r; if (argc > 3) { const double s = String (argv[3]).getDoubleValue(); r.e->setSize (roundToInt (ScrapeEditor::width * s), roundToInt (ScrapeEditor::height * s)); }
        r.draw (r.board->string (4).getPointAlongLineProportionally (0.4f), r.board->string (9).getPointAlongLineProportionally (0.6f), 0.4, false); r.board->timerCallback();
        if (argc > 4 && String (argv[4]) == "about") dynamic_cast<ScrapeEditor&> (*r.e).card.show(); else if (argc > 4 && String (argv[4]) == "idle") { r.run (10); r.e->repaint(); } else if (argc > 4) { for (auto* id : { "tone", "plate" }) r.p.state.getParameter (id)->setValueNotifyingHost (0); r.p.state.getParameter ("over")->setValueNotifyingHost (1); r.p.state.getParameter ("stroke")->setValueNotifyingHost (0.25f); }       // the other way for the switches
        File f (File::getCurrentWorkingDirectory().getChildFile (String::fromUTF8 (argv[2]))); f.deleteFile(); FileOutputStream out (f); PNGImageFormat().writeImageToStream (r.e->createComponentSnapshot (r.e->getLocalBounds()), out); return 0;
    }
    Rig r; auto place = [&] (int s, float t) { return r.board->string (s).getPointAlongLineProportionally (t); };
    check (peak (r.run (0.5)) == 0, "silent until touched");
    const auto groan = r.draw (place (7, 0.15f), place (7, 0.7f), 1.2); check (peak (groan) > 0.15f && peak (groan) < 1, "drawing along a string sounds, peak " + String (peak (groan), 2));
    r.run (8); check (peak (r.run (0.5)) < 1e-3f, "and dies away after the coin is lifted: " + String (peak (r.run (0.5)), 6));
    // It stays in its groove with an unsteady hand, but goes over when it is meant to.
    { Rig a; a.p.usePreset (across); a.draw (place (7, 0.2f), place (7, 0.6f).translated (0, -13), 0.5, false); int n = 0; for (auto& s : a.p.swing) n += s > 0.0005f; check (n == 1, "a wandering hand keeps to one string: " + String (n)); }
    { Rig a; a.p.usePreset (across); const auto y = a.draw (place (1, 0.4f), place (18, 0.4f), 0.5, false); int n = 0; for (auto& s : a.p.swing) n += s > 0.0005f; check (n >= 6 && peak (y) > 0.1f, "drawing across starts many strings: " + String (n) + ", peak " + String (peak (y), 2)); }
    { float least = 1, most = 0; for (int k = 0; k < ScrapeProcessor::presetNames().size(); ++k) { Rig a; a.p.usePreset (k); const float v = peak (a.draw (place (7, 0.15f), place (7, 0.7f), 1.2)); std::printf ("      %-24s peak %.2f\n", ScrapeProcessor::presetNames()[k].toRawUTF8(), v); least = jmin (least, v); most = jmax (most, v); } check (least > 0.1f && most < 1, "every preset sounds, and none is too loud"); }
    { MouseWheelDetails w { 0, 1, false, false, false }; const float was = r.p.state.getRawParameterValue ("press")->load(); r.board->mouseWheelMove (r.event (place (7, 0.5f), true), w); check (r.p.state.getRawParameterValue ("press")->load() > was, "the wheel presses harder"); }
    { MemoryBlock m; r.p.usePreset (ScrapeProcessor::presetNames().size() - 1); r.p.getStateInformation (m); Rig a; a.p.setStateInformation (m.getData(), (int) m.getSize()); check (a.p.state.getRawParameterValue ("edge")->load() == 10 && a.p.state.getRawParameterValue ("plate")->load() == 0, "settings are saved and come back"); }
    { Rig a; for (int i = 0; i < 5000; ++i) a.board->mouseDrag (a.event (place (7, 0.5f), true)); a.draw (place (7, 0.2f), place (7, 0.21f), 0.02, false); for (int i = 0; i < 3000; ++i) a.board->mouseDrag (a.event (place (7, (float) (i % 100) / 100), true)); a.board->mouseUp (a.event (place (7, 0.2f), false)); a.run (9); check (peak (a.run (0.3)) < 1e-3f, "the coin comes off even when moves have been lost"); }
    { Rig a (4096); const auto y = a.draw (place (7, 0.15f), place (7, 0.7f), 1.2); check (peak (y) > 0.1f && peak (y) < 1, "large blocks work, peak " + String (peak (y), 2)); }
    { Rig a; a.p.usePreset (across); a.draw (place (0, 0.4f), place (19, 0.4f), 0.3, false); const auto t0 = Time::getMillisecondCounterHiRes(); for (int i = 0; i < 5; ++i) a.draw (place (i % 2 ? 0 : 19, 0.4f), place (i % 2 ? 19 : 0, 0.4f), 0.4, false); const double c = (Time::getMillisecondCounterHiRes() - t0) / 2000 * 100; check (c < 15, "cost with all the strings going: " + String (c, 1) + "% of one core"); }
    // Strokes: kept, repeated, on another string, turned over, saved.
    auto loud = [] (const std::vector<float>& y) { double t = 0; for (float v : y) t += v * v; return Decibels::gainToDecibels (std::sqrt (t / 48000)); };
    // How much of one sound is left when the other is taken from it, in dB: a long way down means that nobody could tell.
    auto apart = [&] (std::vector<float> x, const std::vector<float>& y) { const double all = loud (y); for (size_t i = 0; i < jmin (x.size(), y.size()); ++i) x[i] -= y[i]; return loud (x) - all; };
    auto set = [] (ScrapeProcessor& p, const char* id, float v) { auto* q = p.state.getParameter (id); q->setValueNotifyingHost (q->convertTo0to1 (v)); };
    auto key = [] (Rig& a, int note, float velocity, double seconds) { MidiBuffer m; m.addEvent (MidiMessage::noteOn (1, note, velocity), 7); AudioBuffer<float> b (2, a.block); b.clear(); a.p.processBlock (b, m); std::vector<float> y (b.getReadPointer (0), b.getReadPointer (0) + a.block); const auto more = a.run (seconds); y.insert (y.end(), more.begin(), more.end()); return y; };
    {
        Rig a; const auto before = a.p.stroke (0); auto live = a.draw (place (4, 0.2f), place (4, 0.75f), 1.1); const auto tail = a.run (6); live.insert (live.end(), tail.begin(), tail.end()); a.p.collect(); const auto k = a.p.stroke (0);
        check (k != before && k->first() == 4 && std::abs (k->seconds() - 1.1) < 0.02, "what was drawn is kept as the last stroke, seconds " + String (k->seconds(), 2));
        a.p.playAgain(); const auto again = a.run (7); check (std::abs (loud (again) - loud (live)) < 1, "and Play again repeats it, dB apart " + String (loud (again) - loud (live), 2)); a.p.playAgain(); { const auto d = apart (a.run (7), again); check (d < -30, "the same every time, difference dB " + String (d, 1)); }
        a.board->mouseDown (a.event (place (9, 0.5f), true)); a.run (0.05); a.board->mouseUp (a.event (place (9, 0.5f), false)); a.run (0.1); a.p.collect(); check (a.p.stroke (0) == k, "a tap is not kept in its place");
        a.p.keep (6, k); check (a.p.stroke (6) == k, "it can be put on a shelf"); set (a.p, "stroke", 6); MemoryBlock m; a.p.getStateInformation (m); Rig b; b.p.setStateInformation (m.getData(), (int) m.getSize()); const auto l = b.p.stroke (6);
        check (l != nullptr && l->moves.size() == k->moves.size() && b.p.chosen() == 6 && b.p.stroke (7) == nullptr, "strokes are saved in the song: " + String (m.getSize()) + " bytes"); b.p.playAgain(); { const auto d = apart (b.run (7), again); check (d < -30, "and sound the same when it is opened, difference dB " + String (d, 1)); }
        const auto low = key (a, 21, 0.8f, 6), high = key (a, 40, 0.8f, 6), folded = key (a, 64, 0.8f, 6); check (peak (low) > 0.05f && peak (high) > 0.05f && apart (low, high) > -10 && apart (folded, high) < -30, "keys play it on their own strings, and higher keys use the top octave, difference dB " + String (apart (folded, high), 1));
        const auto softly = key (a, 25, 0.2f, 6), hard = key (a, 25, 1, 6); check (loud (hard) > loud (softly) + 4, "harder keys are louder, dB " + String (loud (hard) - loud (softly), 1));
        set (a.p, "vary", 10); const auto v1 = key (a, 25, 0.8f, 6), v2 = key (a, 25, 0.8f, 6); check (v1 != v2, "Vary makes them differ"); set (a.p, "vary", 0);
        set (a.p, "over", 1); const auto t0 = Time::getMillisecondCounterHiRes(); std::vector<float> back; for (int i = 0; i < 200 && peak (back) < 0.02f; ++i) { if (i == 0) a.p.playAgain(); back = a.run (0.05); Thread::sleep (10); } check (peak (back) >= 0.02f, "turned over, it is ready soon after being asked for, ms " + String (roundToInt (Time::getMillisecondCounterHiRes() - t0)));
        a.run (8); Thread::sleep (1500); const auto o = key (a, 25, 0.8f, 7); check (peak (o) > 0.05f && peak (o) < 1, "keys play it turned over, peak " + String (peak (o), 2));
        const auto f = File::createTempFile (".wav"); check (a.p.writeWav (f), "a WAV is written"); WavAudioFormat w; std::unique_ptr<AudioFormatReader> q (w.createReaderFor (f.createInputStream().release(), true)); check (q != nullptr && q->sampleRate == 48000 && q->lengthInSamples > 48000 && q->bitsPerSample == 24, "that can be read, seconds " + String (q != nullptr ? (double) q->lengthInSamples / 48000 : 0, 1)); q.reset(); f.deleteFile();
    }
    {   // A song repeats a hand by moving the coin.
        Rig a; set (a.p, "coinstring", 6); set (a.p, "coindown", 1); std::vector<float> y; for (int i = 0; i < 225; ++i) { set (a.p, "coinplace", 0.15f + 0.5f * (0.5f - 0.5f * std::cos ((float) i / 225 * MathConstants<float>::pi))); const auto part = a.run (256.0 / 48000); y.insert (y.end(), part.begin(), part.end()); } check (peak (y) > 0.1f, "automation scrapes, peak " + String (peak (y), 2));
        MemoryBlock m; a.p.getStateInformation (m); set (a.p, "coindown", 0); a.run (8); check (peak (a.run (0.3)) < 1e-3f, "and lifts the coin"); Rig b; b.p.setStateInformation (m.getData(), (int) m.getSize()); check (b.p.state.getRawParameterValue ("coindown")->load() == 0, "a song saved in the middle of it opens with the coin up");
        struct Seen : AudioProcessorParameter::Listener { int moves = 0, starts = 0, ends = 0; void parameterValueChanged (int, float) override { ++moves; } void parameterGestureChanged (int, bool s) override { s ? ++starts : ++ends; } } seen; auto* c = b.p.state.getParameter ("coinplace"); c->addListener (&seen); b.draw (place (5, 0.2f), place (5, 0.6f), 0.5); c->removeListener (&seen); check (seen.moves > 40 && seen.starts == 1 && seen.ends == 1, "drawing writes automation, moves " + String (seen.moves));
    }
    {   // The thump: a flick over all the strings is deep, and sounds at once.
        Rig a; a.p.usePreset (ScrapeProcessor::presetNames().indexOf ("Thump")); check (a.p.state.getRawParameterValue ("tapespeed")->load() == -24 && std::abs (a.p.state.getRawParameterValue ("damping")->load() - 1) < 0.01f, "Thump sets the tape and the damping"); const auto y = a.draw (place (19, 0.45f), place (0, 0.48f), 0.06); auto x = y; const auto more = a.run (1); x.insert (x.end(), more.begin(), more.end());
        double low = 0, all = 0, l = 0; for (float v : x) { l += 0.08 * (v - l); low += l * l; all += v * v; } check (peak (x) > 0.1f && peak (x) < 1 && low > 0.5 * all, "and a flick over the strings is a deep one, peak " + String (peak (x), 2) + ", share below 600 c/s " + String (low / all, 2));
    }
    {   // Help and About.
        Rig a; auto& w = dynamic_cast<ScrapeEditor&> (*a.e); auto& c = w.card; check (! c.isVisible(), "the About card is away at first"); w.about.onClick(); check (c.isVisible() && c.getParentComponent()->getComponentAt (500, 300) == &c, "About lays it over everything"); c.keyPressed (KeyPress (KeyPress::escapeKey)); check (! c.isVisible(), "Escape puts it away"); w.about.onClick(); c.done.onClick(); check (! c.isVisible(), "and so does Close");
        check (String::fromUTF8 (About::quote).startsWith (String::fromUTF8 ("\xe2\x80\x9cThere arose a sound")) && c.getDescription().contains ("Brian Hodgson"), "a screen reader is told the words");
        const auto built = File::getSpecialLocation (File::currentExecutableFile).getParentDirectory().getParentDirectory().getSiblingFile ("PianoScrape_artefacts").getChildFile ("Release"); for (auto* p : { "VST3/Piano Scrape.vst3/Contents/x86_64-win/Piano Scrape.vst3", "Standalone/Piano Scrape.exe" }) { const auto f = ScrapeEditor::manualFor (built.getChildFile (p)); check (f.getSize() > 100000, "the manual is found from " + String (p)); } check (ScrapeEditor::manualFor (File ("C:\\nowhere\\x.exe")) == File(), "and its absence is noticed");
    }
    {   // Each switch is seen to be on or off.
        Rig a; auto* q = a.p.state.getParameter ("plate"); const juce::Rectangle<int> there (810, 679, 32, 80); auto look = [&] { return a.e->createComponentSnapshot (there); }; const auto on = look(); q->setValueNotifyingHost (0); const auto off = look(); double d = 0; for (int y = 0; y < 80; ++y) for (int x = 0; x < 32; ++x) d = jmax (d, (double) std::abs (on.getPixelAt (x, y).getBrightness() - off.getPixelAt (x, y).getBrightness())); check (d > 0.2, "a switch is seen to move: " + String (d, 2));
    }
    {   // Every string moving, drawn at twice the size: the picture must keep up, and come to rest as it was.
        Rig a; a.p.usePreset (across); a.run (0.1); Image i (Image::ARGB, 2200, 1020, true, SoftwareImageType()); auto draw = [&] { Graphics g (i); g.addTransform (AffineTransform::scale (2)); a.board->paint (g); }; a.board->mouseExit (a.event ({ -100, -100 }, false)); draw(); const auto still = i.createCopy();
        auto apart2 = [&] { double d = 0; for (int y = 0; y < 1020; y += 3) for (int x = 0; x < 2200; x += 7) d = jmax (d, (double) std::abs (i.getPixelAt (x, y).getBrightness() - still.getPixelAt (x, y).getBrightness())); return d; };
        double seen = 0; a.draw (place (0, 0.4f), place (19, 0.6f), 0.8); a.board->mouseExit (a.event ({ -100, -100 }, false)); double t = 0; int n = 0; for (; n < 20; ++n) { a.run (0.05); a.board->timerCallback(); const auto t0 = Time::getMillisecondCounterHiRes(); draw(); t += Time::getMillisecondCounterHiRes() - t0; if (n < 3) seen = jmax (seen, apart2()); }
        check (seen > 0.05, "strings that ring are seen to move: " + String (seen, 2)); check (t / n < 16, "a moving picture takes " + String (t / n, 1) + " ms at twice the size"); a.run (20); a.board->timerCallback(); draw(); check (apart2() == 0, "and come to rest exactly as they were");
    }
    std::printf ("\n%d failure(s)\n", failures); return failures != 0;
}
