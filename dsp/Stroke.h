#pragma once
#include "Engine.h"

namespace scrape
{
/** What a hand did, from touching the strings to leaving them. In a stroke that is kept, press is how far it moved from where it began. */
struct Move { double at = 0; Hand hand; };
struct Stroke
{
    static constexpr double longest = 20; static constexpr size_t most = 20000;
    std::vector<Move> moves;
    double seconds() const { return moves.empty() ? 0 : moves.back().at; }
    int first() const { return moves.empty() ? 0 : std::clamp ((int) std::lround (moves.front().hand.across), 0, strings - 1); }
    /** How far it went, in strings and in lengths of string. A tap is not worth keeping. */
    double travel() const { double t = 0; for (size_t i = 1; i < moves.size(); ++i) if (moves[i].hand.down) t += std::abs (moves[i].hand.across - moves[i - 1].hand.across) + std::abs (moves[i].hand.along - moves[i - 1].hand.along); return t; }

    /** Made by rule: speeds up to turns of copper a second and slows again, there and back if asked, ending on another string if asked. */
    static Stroke drawn (double lasts, double turns, double from, double to, bool back = false, double begin = 0.12)
    {
        Stroke s; double along = begin; const double step = 0.008;
        for (double t = 0; t < lasts; t += step)
        {
            const double u = t / lasts, x = back ? std::sin (2 * pi * u) : (0.5 + 0.5 * std::sin (std::clamp (1 - std::abs (u - 0.55) / 0.55, 0.0, 1.0) * pi / 2)) * std::sin (std::min (1.0, t / 0.25) * pi / 2) * std::sin (std::clamp ((lasts - t) / 0.25, 0.0, 1.0) * pi / 2);
            Hand h; h.down = true; h.across = mix (from, to, 0.5 - 0.5 * std::cos (pi * u)); h.along = along = std::clamp (along + x * turns * copper (h.across) / metres (h.across) * step, 0.0, 1.0); s.moves.push_back ({ t, h });
        }
        Hand h = s.moves.back().hand; h.down = false; s.moves.push_back ({ lasts, h }); return s;
    }
};

/** Repeats a stroke on the engine, a sample at a time. */
class Player
{
public:
    /** shift: strings higher. base: the press it is added to. pace: 1 as it was, 2 twice as fast. nudge: along the string. */
    void start (const Stroke* s, int shift_, double base_, double rate, double pace = 1, double nudge_ = 0) { stroke = s; shift = shift_; base = base_; step = pace / rate; nudge = nudge_; t = 0; i = 0; }
    void stop (Engine& e) { if (stroke != nullptr) { e.move ({}); stroke = nullptr; } }
    bool playing() const { return stroke != nullptr; }
    void next (Engine& e)
    {
        if (stroke == nullptr) return;
        const auto& m = stroke->moves; while (i < m.size() && m[i].at <= t + 1e-9) { Hand h = m[i++].hand; h.across = std::clamp (h.across + shift, 0.0, strings - 1.0); h.along = std::clamp (h.along + nudge, 0.0, 1.0); h.press = std::clamp (h.press + base, 0.0, 1.0); e.move (h); }
        if (i >= m.size()) { e.move ({}); stroke = nullptr; } t += step;
    }
    double base = 0;
private: const Stroke* stroke = nullptr; int shift = 0; double step = 0, nudge = 0, t = 0; size_t i = 0;
};

/** The strings alone, turned over: the end first. */
inline std::vector<float> turnedOver (Engine& e, const Stroke& s, const Settings& set, int shift, double press, double rate)
{
    e.prepare (rate); Player p; p.start (&s, shift, press, rate); std::vector<float> y; y.reserve ((size_t) ((s.seconds() + 3) * rate)); size_t last = 0; float loudest = 0;
    for (size_t i = 0; i < (size_t) ((s.seconds() + 3) * rate); ++i) { p.next (e); y.push_back ((float) e.scraped (set)); e.treat (0); loudest = std::max (loudest, std::abs (y.back())); if (std::abs (y.back()) > 0.02f * loudest) last = i; if (! p.playing() && e.sounding() == 0) break; }
    y.resize (std::min (y.size(), last + 1)); std::reverse (y.begin(), y.end()); // The faintest ringing is left out, or a key would seem to answer late.
    const size_t in = std::min (y.size() / 2, (size_t) (0.15 * rate)), out = std::min (y.size() / 2, (size_t) (0.01 * rate)); for (size_t i = 0; i < in; ++i) y[i] *= (float) i / (float) in; for (size_t i = 0; i < out; ++i) y[y.size() - 1 - i] *= (float) i / (float) out;
    return y;
}
/** The whole sound of a stroke, to the end of its echoes. */
inline std::vector<float> rendered (const Stroke& s, const Settings& set, int shift, double press, bool over, double rate)
{
    Engine e; std::vector<float> back; if (over) back = turnedOver (e, s, set, shift, press, rate);
    e.prepare (rate); e.reseed(); Player p; if (! over) p.start (&s, shift, press, rate); std::vector<float> y;
    for (size_t i = 0; i < (size_t) ((s.seconds() + 15) * rate); ++i)
    {
        p.next (e); if (over) e.pressure (press); const double dry = e.scraped (set); y.push_back ((float) e.treat (over ? (i < back.size() ? back[i] : 0.0) : dry));
        if (! p.playing() && i > back.size() && i > (size_t) (0.5 * rate) && e.loudness() < 2e-4) break;
    }
    return y;
}
}
