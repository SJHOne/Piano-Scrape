// Plays the strokes of the approved trials through the engine. Usage: trial folder. Writes groans.wav, pressed.wav, strings.wav and raw.wav.
#include "Engine.h"
#include <cstdio>
#include <functional>
#include <string>
#include <thread>
#include <chrono>
#include <xmmintrin.h>
using namespace scrape;
static void save (const std::string& name, const std::vector<float>& y, int rate = 48000)
{
    FILE* f = std::fopen (name.c_str(), "wb"); const auto n = (uint32_t) y.size() * 2; auto u4 = [&] (uint32_t v) { std::fwrite (&v, 4, 1, f); }; auto u2 = [&] (uint16_t v) { std::fwrite (&v, 2, 1, f); };
    std::fwrite ("RIFF", 1, 4, f); u4 (36 + n); std::fwrite ("WAVEfmt ", 1, 8, f); u4 (16); u2 (1); u2 (1); u4 ((uint32_t) rate); u4 ((uint32_t) rate * 2); u2 (2); u2 (16); std::fwrite ("data", 1, 4, f); u4 (n);
    for (float v : y) u2 ((uint16_t) (int16_t) std::lround (std::clamp (v, -1.0f, 1.0f) * 32767)); std::fclose (f);
}
/** One stroke: when, how long, the fastest it goes in turns of copper a second, the string, and where it ends across. */
struct Stroke { double at, lasts, peak, from, to; double soft = 0.25; };
static std::vector<float> play (const std::vector<Stroke>& all, double seconds, Settings s, double press, double rate = 48000)
{
    _mm_setcsr (_mm_getcsr() | 0x8040);           // as a music program does: numbers too small to hear count as nothing
    Engine e; e.prepare (rate); const auto t0 = std::chrono::steady_clock::now(); std::vector<float> y; double along = 0.12; size_t was = 99; const int step = (int) (rate / 125);         // a mouse that reports 125 times a second
    for (int i = 0; i < (int) (seconds * rate); ++i)
    {
        if (i % step == 0)
        {
            const double t = i / rate; Hand h; h.press = press; h.along = along;
            for (size_t k = 0; k < all.size(); ++k) if (auto& g = all[k]; t >= g.at && t < g.at + g.lasts)
            {
                if (was != k) { along = 0.12; was = k; }
                const double u = (t - g.at) / g.lasts, x = 1 - std::abs (u - 0.55) / 0.55, shape = (0.5 + 0.5 * std::sin (std::clamp (x, 0.0, 1.0) * pi / 2)) * std::sin (std::min (1.0, (t - g.at) / g.soft) * pi / 2) * std::sin (std::clamp ((g.at + g.lasts - t) / g.soft, 0.0, 1.0) * pi / 2);
                h.across = mix (g.from, g.to, u); h.down = true; along += shape * g.peak * copper (h.across) / metres (h.across) * step / rate; h.along = along;
            }
            e.move (h);
        }
        y.push_back ((float) e.next (s));
    }
    std::printf ("%.0f s of sound: %.1f%% of one core\n", seconds, std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count() / seconds * 100);
    return y;
}
int main (int argc, char** argv)
{
    const std::string to = argc > 1 ? std::string (argv[1]) + "/" : ""; const double G[][2] = { { 6.95, 8.1 }, { 8.55, 9.95 }, { 10.3, 11.7 }, { 12.05, 13.4 }, { 13.9, 15.2 }, { 15.6, 17.3 } }; const double peak[] = { 650, 650, 575, 575, 510, 510 };
    std::vector<Stroke> groans; for (int i = 0; i < 6; ++i) groans.push_back ({ G[i][0] - 6.8, G[i][1] - G[i][0], peak[i], 7, 7 });
    std::vector<Stroke> five; const double on[] = { 1, 5, 10, 15, 19 }; for (int i = 0; i < 5; ++i) five.push_back ({ i * 1.8, 1.3, 0.62 / copper (on[i]), on[i], on[i], 0.12 }); five.push_back ({ 9, 2.4, 500, 1, 19, 0.1 });
    Settings s, plain; plain.size = 1; plain.colour = plain.echo = plain.plate = 0; auto raw = plain; raw.tape = 0; auto quiet = raw; quiet.size = 0.5; quiet.output = 0.05; auto sharp = raw; sharp.edge = 1;
    std::vector<std::thread> all; auto go = [&] (const char* name, std::vector<Stroke> k, double seconds, Settings x, double press) { all.emplace_back ([=] { save (to + name, play (k, seconds, x, press)); }); };
    go ("groans.wav", groans, 14, s, 0); go ("pressed.wav", groans, 14, s, 1); go ("strings.wav", five, 12.2, plain, 0); go ("before tape.wav", groans, 14, quiet, 0); go ("before tape, pressed.wav", groans, 14, quiet, 1);
    auto noPlate = s; noPlate.plate = 0; go ("no plate.wav", groans, 14, noPlate, 0); go ("raw.wav", { { 0.05, 1.2, 560, 7, 7, 0.1 }, { 2.05, 1.2, 500, 7, 7, 0.1 }, { 4.05, 1.2, 680, 7, 7, 0.1 } }, 6, sharp, 0); for (auto& t : all) t.join(); return 0;
}
