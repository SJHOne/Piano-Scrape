// The plugin's own code, scraped with pretend mouse events. Usage: plugin_tests [picture file.png [scale]]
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
static float peak (const std::vector<float>& y, size_t from = 0) { float m = 0; for (size_t i = from; i < y.size(); ++i) m = jmax (m, std::abs (y[i])); return m; }
int main (int argc, char** argv)
{
    ScopedJuceInitialiser_GUI init;
    if (argc > 2)
    {
        Rig r; if (argc > 3) { const double s = String (argv[3]).getDoubleValue(); r.e->setSize (roundToInt (ScrapeEditor::width * s), roundToInt (ScrapeEditor::height * s)); }
        r.draw (r.board->string (4).getPointAlongLineProportionally (0.4f), r.board->string (9).getPointAlongLineProportionally (0.6f), 0.4, false); r.board->timerCallback();
        File f (File::getCurrentWorkingDirectory().getChildFile (String::fromUTF8 (argv[2]))); f.deleteFile(); FileOutputStream out (f); PNGImageFormat().writeImageToStream (r.e->createComponentSnapshot (r.e->getLocalBounds()), out); return 0;
    }
    Rig r; auto place = [&] (int s, float t) { return r.board->string (s).getPointAlongLineProportionally (t); };
    check (peak (r.run (0.5)) == 0, "silent until touched");
    const auto groan = r.draw (place (7, 0.15f), place (7, 0.7f), 1.2); check (peak (groan) > 0.15f && peak (groan) < 1, "drawing along a string sounds, peak " + String (peak (groan), 2));
    r.run (8); check (peak (r.run (0.5)) < 1e-3f, "and dies away after the coin is lifted: " + String (peak (r.run (0.5)), 6));
    // It stays in its groove with an unsteady hand, but goes over when it is meant to.
    { Rig a; a.p.usePreset (2); a.draw (place (7, 0.2f), place (7, 0.6f).translated (0, -13), 0.5, false); int n = 0; for (auto& s : a.p.swing) n += s > 0.0005f; check (n == 1, "a wandering hand keeps to one string: " + String (n)); }
    { Rig a; a.p.usePreset (2); const auto y = a.draw (place (1, 0.4f), place (18, 0.4f), 0.5, false); int n = 0; for (auto& s : a.p.swing) n += s > 0.0005f; check (n >= 6 && peak (y) > 0.1f, "drawing across starts many strings: " + String (n) + ", peak " + String (peak (y), 2)); }
    { float least = 1, most = 0; for (int k = 0; k < ScrapeProcessor::presetNames().size(); ++k) { Rig a; a.p.usePreset (k); const float v = peak (a.draw (place (7, 0.15f), place (7, 0.7f), 1.2)); std::printf ("      %-24s peak %.2f\n", ScrapeProcessor::presetNames()[k].toRawUTF8(), v); least = jmin (least, v); most = jmax (most, v); } check (least > 0.1f && most < 1, "every preset sounds, and none is too loud"); }
    { MouseWheelDetails w { 0, 1, false, false, false }; const float was = r.p.state.getRawParameterValue ("press")->load(); r.board->mouseWheelMove (r.event (place (7, 0.5f), true), w); check (r.p.state.getRawParameterValue ("press")->load() > was, "the wheel presses harder"); }
    { MemoryBlock m; r.p.usePreset (3); r.p.getStateInformation (m); Rig a; a.p.setStateInformation (m.getData(), (int) m.getSize()); check (a.p.state.getRawParameterValue ("edge")->load() == 10 && a.p.state.getRawParameterValue ("plate")->load() == 0, "settings are saved and come back"); }
    { Rig a; for (int i = 0; i < 5000; ++i) a.board->mouseDrag (a.event (place (7, 0.5f), true)); a.draw (place (7, 0.2f), place (7, 0.21f), 0.02, false); for (int i = 0; i < 3000; ++i) a.board->mouseDrag (a.event (place (7, (float) (i % 100) / 100), true)); a.board->mouseUp (a.event (place (7, 0.2f), false)); a.run (9); check (peak (a.run (0.3)) < 1e-3f, "the coin comes off even when moves have been lost"); }
    { Rig a (4096); const auto y = a.draw (place (7, 0.15f), place (7, 0.7f), 1.2); check (peak (y) > 0.1f && peak (y) < 1, "large blocks work, peak " + String (peak (y), 2)); }
    { Rig a; a.p.usePreset (2); a.draw (place (0, 0.4f), place (19, 0.4f), 0.3, false); const auto t0 = Time::getMillisecondCounterHiRes(); for (int i = 0; i < 5; ++i) a.draw (place (i % 2 ? 0 : 19, 0.4f), place (i % 2 ? 19 : 0, 0.4f), 0.4, false); const double c = (Time::getMillisecondCounterHiRes() - t0) / 2000 * 100; check (c < 15, "cost with all the strings going: " + String (c, 1) + "% of one core"); }
    std::printf ("\n%d failure(s)\n", failures); return failures != 0;
}
