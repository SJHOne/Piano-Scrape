// The engine's promises, measured.
#include "Stroke.h"
#include <cstdio>
#include <functional>
#include <xmmintrin.h>
using namespace scrape;
static int failures = 0;
static void check (bool ok, const char* what, double v = 0) { std::printf ("%s  %s: %.4g\n", ok ? "ok  " : "FAIL", what, v); failures += ! ok; }
static double rms (const std::vector<double>& y, double from, double to, double rate = 48000) { double t = 0; const auto a = (size_t) (from * rate), b = std::min (y.size(), (size_t) (to * rate)); for (size_t i = a; i < b; ++i) t += y[i] * y[i]; return std::sqrt (t / (double) (b - a)); }
static double dB (double x) { return 20 * std::log10 (x + 1e-12); }
/** Loudness of one pitch. */
static double at (const std::vector<double>& y, double hz, double from, double to, double rate = 48000)
{
    double c = 0, s = 0, n = 0; const auto a = (size_t) (from * rate), b = (size_t) (to * rate); for (size_t i = a; i < b; ++i) { const double w = 0.5 - 0.5 * std::cos (2 * pi * (double) (i - a) / (double) (b - a)); c += w * y[i] * std::cos (2 * pi * hz * (double) i / rate); s += w * y[i] * std::sin (2 * pi * hz * (double) i / rate); n += w; }
    return 2 * std::sqrt (c * c + s * s) / n;
}
static std::vector<double> run (double seconds, const Settings& s, const std::function<Hand (double)>& hand, double rate = 48000, double every = 0.008, Engine* use = nullptr)
{
    Engine own; Engine& e = use != nullptr ? *use : own; if (use == nullptr) e.prepare (rate);
    std::vector<double> y; const int step = std::max (1, (int) (every * rate)); for (int i = 0; i < (int) (seconds * rate); ++i) { if (i % step == 0) e.move (hand (i / rate)); y.push_back (e.next (s)); } return y;
}
int main()
{
    _mm_setcsr (_mm_getcsr() | 0x8040);
    Settings raw; raw.size = 1; raw.tape = raw.colour = raw.echo = raw.plate = 0; Settings low = raw; low.size = 0.5; const Settings all;
    // Back and forth would turn round at the ends, so these strokes are short enough to stay on the string.
    const auto steady = [] (double speed, double string) { return [=] (double t) { Hand h; h.across = string; h.down = t < 0.8; h.along = 0.1 + speed * std::min (t, 0.8) / metres (string); return h; }; };

    { const auto y = run (1, all, [] (double) { return Hand {}; }); check (rms (y, 0, 1) == 0, "silent until touched", rms (y, 0, 1)); }
    { Hand h; h.down = true; const auto y = run (2, raw, [&] (double) { return h; }); check (dB (rms (y, 1, 2)) < -90, "a coin held still makes no sound, dB", dB (rms (y, 1, 2))); }
    {   // The moving tone: turns of copper crossed each second. It stands out of the pitches round it.
        for (double v : { 0.5, 0.9 })
        {
            const double want = v / copper (7); double best = 0, found = 0; std::vector<double> sum (400, 0);
            const auto y = run (1, raw, steady (v, 7), 48000, 0.001); double near = 0; int n = 0;
            for (double f = want * 0.8; f < want * 1.2; f += 2) { double p = 0; for (int k = 0; k < 6; ++k) { const double a = at (y, f, 0.2 + k * 0.1, 0.3 + k * 0.1); p += a * a; } near += p; ++n; if (p > best) { best = p; found = f; } }
            check (std::abs (found / want - 1) < 0.08 && best > 2 * near / n, "speed sets the moving tone, c/s", found); std::printf ("      wanted %.0f\n", want);
        }
        const double slow = rms (run (1, raw, steady (0.3, 7)), 0.3, 0.8), fast = rms (run (1, raw, steady (0.9, 7)), 0.3, 0.8); check (fast > 2 * slow, "faster is louder, dB", dB (fast / slow));
    }
    { const auto y = run (1.5, raw, [] (double t) { Hand h; h.down = t < 0.5; h.across = t < 0.5 ? 3 : 15; return h; }); check (rms (y, 0, 1.5) == 0, "lifting the coin away touches nothing", rms (y, 0, 1.5)); }
    {   // Slowed tape is a bigger instrument: after a pluck, the same notes an octave down.
        Engine e; e.prepare (48000); Hand h; h.down = true; const auto a = run (1, raw, [&] (double t) { h.across = t < 0.2 ? 7 : 8; return h; }); const auto b = run (1, low, [&] (double t) { h.across = t < 0.2 ? 7 : 8; return h; });
        const auto top = [&] (const std::vector<double>& y, double lo, double hi) { double m = 0, f = 0; for (double x = lo; x < hi; x += 1) { const double v = at (y, x, 0.22, 0.6); if (v > m) { m = v; f = x; } } return f; };
        const double x = top (a, 100, 1500), y = top (b, 50, 750); check (std::abs (x / y - 2) < 0.03, "an octave down is half the pitch, ratio", x / y);
    }
    {   // Crossing the strings.
        Engine e; e.prepare (48000); int most = 0; for (int i = 0; i < 48000; ++i) { Hand h; h.down = i < 40000; h.along = 0.4; h.across = 19.0 * std::min (1.0, i / 24000.0); if (i % 384 == 0) e.move (h); e.next (raw); most = std::max (most, e.sounding()); }
        check (most >= 8, "strings crossed go on ringing together", most); for (int i = 0; i < 48000 * 8; ++i) e.next (raw); check (e.sounding() == 0, "and are left out when they have died away", e.sounding());
        double tail = 0; for (int i = 0; i < 48000 * 6; ++i) tail = std::max (tail, std::abs (e.next (raw))); check (tail < 1e-6, "then silence", tail);
    }
    {   // The same whatever the rate of the mouse or of the sound card.
        const double a = rms (run (1, all, steady (0.6, 7), 48000, 0.002), 0.2, 0.8), b = rms (run (1, all, steady (0.6, 7), 48000, 0.016), 0.2, 0.8); check (std::abs (dB (a / b)) < 1.5, "a slow mouse and a quick one agree, dB", dB (a / b));
        const auto c = run (1, all, steady (0.6, 7), 96000), d = run (1, all, steady (0.6, 7), 44100); check (std::abs (dB (rms (c, 0.2, 0.8, 96000) / a)) < 1.5 && std::abs (dB (rms (d, 0.2, 0.8, 44100) / a)) < 1.5, "44.1, 48 and 96 kHz agree, dB", dB (rms (c, 0.2, 0.8, 96000) / a)); std::printf ("      44.1: %.2f\n", dB (rms (d, 0.2, 0.8, 44100) / a));
        // A mouse that reports 60 times a second must not be heard as a buzz of 60: loudness should not ripple.
        const auto y = run (1, raw, steady (0.6, 7), 48000, 1 / 60.0); std::vector<double> e; for (double v : y) e.push_back (v * v); double buzz = at (e, 60, 0.2, 0.8), mean = 0; for (size_t i = 9600; i < 38400; ++i) mean += e[i] / 28800; check (buzz < 0.35 * mean, "no buzz from the mouse's steps", buzz / mean);
    }
    { auto a = run (2, all, steady (0.7, 3)), b = run (2, all, steady (0.7, 3)); check (a == b, "two goes at one stroke are identical"); Engine e; e.prepare (48000); run (2, all, steady (0.9, 12), 48000, 0.008, &e); e.reset(); check (run (2, all, steady (0.7, 3), 48000, 0.008, &e) == a, "and so after a reset"); }
    {   // Strokes that are kept.
        const auto k = Stroke::drawn (1.3, 620, 7, 7); const auto a = rendered (k, all, 0, 0, false, 48000), b = rendered (k, all, 0, 0, false, 48000), o = rendered (k, all, 0, 0, true, 48000); std::vector<double> A (a.begin(), a.end()), O (o.begin(), o.end());
        check (a == b, "a kept stroke gives the same sound twice, seconds", (double) a.size() / 48000); const auto most = [] (const std::vector<double>& y) { double m = 0; for (double t = 0; t + 0.3 < (double) y.size() / 48000; t += 0.1) m = std::max (m, rms (y, t, t + 0.3)); return m; };
        check (most (A) > 0.05 && std::abs (dB (most (O) / most (A))) < 2, "and is as loud turned over, dB", dB (most (O) / most (A))); double starts = 0; while (starts < 3 && rms (O, starts, starts + 0.05) < most (O) / 10) starts += 0.05; check (starts < 1.2, "and turned over it starts soon enough, seconds", starts);
        // Turned over, the ringing comes before the scrape and it stops dead.
        const auto s = Stroke::drawn (0.6, 620, 2, 12); Settings open = raw; open.damping = 0.15; Engine e; const auto f = rendered (s, open, 0, 0, false, 48000), r = rendered (s, open, 0, 0, true, 48000); std::vector<double> F (f.begin(), f.end()), R (r.begin(), r.end());
        const auto middle = [] (const std::vector<double>& y) { double t = 0, w = 0; for (size_t i = 0; i < y.size(); ++i) { t += y[i] * y[i] * (double) i; w += y[i] * y[i]; } return t / w / (double) y.size(); }; check (middle (F) < 0.5 && middle (R) > middle (F) + 0.1, "turned over, it swells to its start", middle (R) - middle (F));
        const auto up = rendered (k, raw, 12, 0, false, 48000); check (up != a && ! up.empty(), "it can be played on another string", (double) up.size() / 48000);
    }
    {   // Anything a hand can do, with everything changing.
        Random r; Engine e; for (double rate : { 44100.0, 192000.0 }) { e.prepare (rate); double most = 0; bool good = true; Settings s; Hand h; for (int i = 0; i < 480000; ++i) { if (i % 200 == 0) { h.down = r.even() > 0.15; h.across = r.even() * 25 - 3; h.along = r.even() * 1.4 - 0.2; h.press = r.even(); s.size = std::pow (2, -2 * r.even()); s.damping = 3 * r.even(); s.edge = r.even(); s.tape = r.even(); s.output = 2; } if (i % 200 == 0) e.move (h); const double y = e.next (s); good = good && std::isfinite (y); most = std::max (most, std::abs (y)); } check (good && most <= 1, "a mad hand stays in bounds, peak", most); }
    }
    std::printf ("\n%d failure(s)\n", failures); return failures != 0;
}
