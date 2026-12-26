#pragma once
#include "Strings.h"
#include "Treatment.h"

namespace scrape
{
struct Settings
{
    double size = 0.5;                  // tape speed: 0.5 is an octave down
    double damping = 1;                 // of the strings, by the hand
    double edge = 0;                    // 0 is a blunt key, 1 a sharp coin
    double tape = 1, colour = 1, echo = 1, plate = 1, output = 1;       // amounts; 0 is out of the way
};

class Engine
{
public:
    Engine() { for (int i = 0; i < strings; ++i) notes[(size_t) i].make (i); }
    void prepare (double r)
    {
        rate = r; path = towards (0.007, r); ease = towards (0.02, r); lift = towards (0.025, r); fade = 1 - towards (0.05, r); quick = towards (0.004, r);
        tape.prepare (r); echo.prepare (r); plate.prepare (r); colour.prepare (r); reset();
    }
    void reset()
    {
        for (auto& n : notes) n.reset();
        random = {}; air = {}; air.s = 7331; hand = {}; touching = 0; speed = turns = noiseA = noiseB = click = wander = 0; edge = 0.5; count = 0; on = -1; quiet = 0; press = 0; heard = 0; bright.clear();
        tape.prepare (rate); echo.prepare (rate); plate.prepare (rate); colour.prepare (rate); for (auto& v : amount) v = -1;
    }
    /** From the mouse, or a stored stroke. */
    void move (const Hand& h)
    {
        if (h.down && (! hand.down || touching < 0.001)) { a = b = along = h.along; p = q = across = h.across; speed = 0; on = -1; press = h.press; }
        if (h.down) hand = h; else hand.down = false;          // once lifted, the coin goes nowhere
    }
    double next (const Settings& s) { return treat (scraped (s)); }
    /** How hard the coin is pressed when nothing else says: a stroke played backwards has no coin. */
    void pressure (double much) { if (! hand.down) hand.press = much; }
    /** The same chances as last time, so that a stroke kept is a sound kept. */
    void reseed() { random = {}; air = {}; air.s = 7331; turns = wander = 0; edge = 0.5; if (heard < 1e-4) tape.begin(); }
    double loudness() const { return heard; }

    /** The strings alone, ready for the tape. */
    double scraped (const Settings& s)
    {
        if (count == 0) control (s);
        count = (count + 1) % every;

        // The hand's path, smoothed three times, as the mouse arrives in steps.
        const double was = along, wasAcross = across;
        a += path * (hand.along - a); b += path * (a - b); along += path * (b - along);
        p += path * (hand.across - p); q += path * (p - q); across += path * (q - across);
        touching += (hand.down ? lift : quick * 0.5) * ((hand.down ? 1 : 0) - touching);
        const int here = std::clamp ((int) std::lround (across), 0, strings - 1);
        const double sweep = std::abs (across - wasAcross) * rate;                   // strings a second
        const double metresNow = std::abs (along - was) * length * rate;             // metres a second
        speed += ease * (metresNow - speed);
        double e = 0;
        if (here != on && (hand.down || touching > 1e-5))
        {
            if (on >= 0 && touching > 0.05) pluck = std::min (1.0, 0.25 + sweep / 30) * touching;      // a string crossed is a string plucked
            on = here; length = metres (here); wrap = copper (here); auto& n = notes[(size_t) here]; n.alive = true; n.tune (size, damp, rate); n.touch (along);
        }
        if (touching > 1e-5)
        {
            const double v = std::min (2.0, speed / 0.8) * (1 + 0.06 * wander);
            turns += metresNow / rate / wrap; if (turns >= edge) { click += (1 + 0.8 * random.bell()) * v * clickGain; turns -= 1; edge = std::clamp (0.12 * random.bell(), -0.45, 0.45); }
            click -= blunt * click;
            const double hiss = air.bell(); noiseA += hissTop * (hiss - noiseA); noiseB += hissTop * (noiseA - noiseB);
            e = touching * (click * blunt * 120 + hissGain * noiseB * (v + 0.05 * std::min (1.0, sweep / 20)) * (0.725 + 0.275 * std::cos (2 * pi * (turns - edge))) * (1 + 0.5 * press));
        }
        if (pluck > 0) { e += pluck * 300 * clickGain * blunt; pluck -= quick * pluck; if (pluck < 1e-4) pluck = 0; }

        double y = 0; for (int i = 0; i < strings; ++i) if (auto& n = notes[(size_t) i]; n.alive) { const float v = n.next (i == on ? (float) e : 0.0f); n.swing = std::max (n.swing * 0.9995f, std::abs (v)); y += v; }
        y = loud * (sharp > 0.001 ? bright.next (y) : y);
        return y;
    }
    /** Tape, echo, plate and tone. Follows scraped, once a sample. */
    double treat (double y)
    {
        if (amount[0] > 0.001) { const double t = tape.next (y); y += amount[0] * (t * makeup - y); }
        const double dry = y; y += amount[2] * echo.next (dry) + amount[3] * 0.07 * plate.next (dry);
        if (amount[1] > 0.001) y += amount[1] * (colour.next (y) - y);
        y *= 0.2 * amount[4];
        const double m = std::abs (y); heard = std::max (m, heard * fade); return m < 0.7 ? y : std::copysign (0.7 + 0.3 * std::tanh ((m - 0.7) / 0.3), y);
    }
    // For the picture.
    float ringing (int i) const { return notes[(size_t) i].alive ? notes[(size_t) i].swing * (float) loud : 0; }
    int sounding() const { int n = 0; for (auto& x : notes) n += x.alive; return n; }
    bool touched() const { return touching > 0.01; }
    double shownAcross() const { return across; }
    double shownAlong() const { return along; }
    double turnsPerSecond() const { return touching > 0.01 ? speed / wrap : 0; }

    Balance colour;
private:
    static constexpr int every = 16;
    void control (const Settings& s)
    {
        const double goal[] = { s.tape, s.colour, s.echo, s.plate, s.output }; const double k = towards (0.02, rate / every);
        for (size_t i = 0; i < 5; ++i) amount[i] = amount[i] < 0 ? goal[i] : amount[i] + k * (goal[i] - amount[i]);
        press += k * (hand.press - press); wander += 0.02 * (random.bell() * 7 - wander) * 48000 / rate;
        size = s.size; damp = std::round ((s.damping * 1.5 * (1 + 0.8 * press)) * 25) / 25;
        sharp += k * (s.edge - sharp); bright.shelf (3600 * size, 13 * sharp, true, rate); blunt = 1 - std::exp (-2 * pi * 900 * size / rate); hissTop = 1 - std::exp (-2 * pi * std::min (19000 * size, rate * 0.4) / rate); hissGain = 2.2 / std::sqrt (size) * std::sqrt (44100 / rate);
        clickGain = 1 / size;        // a slowed click lasts longer
        tape.set (mix (0.6, 2.2, press), mix (6500, 2900, press)); makeup = mix (1, 1.8, press); loud = 0.0048 * std::pow (2 * size, 1.0) * (1 - 0.6 * sharp);      // so that the raw scrape is as loud as the slowed one
        if (++quiet >= 32) quiet = 0;
        for (int i = 0; i < strings; ++i) if (auto& n = notes[(size_t) i]; n.alive) { n.tune (size, damp, rate); if (i == on) n.touch (along); if (quiet == i) if (i != on || touching < 1e-5) n.settle(); }
        if (touching < 1e-5 && on >= 0 && ! notes[(size_t) on].alive) on = -1;
    }
    std::array<Note, strings> notes; Biquad bright; Tape tape; Echo echo; Plate plate; Random random, air;       // separate, so that one click a moment later leaves the hiss as it was
    Hand hand;
    double rate = 48000, path = 0, ease = 0, lift = 0, quick = 0, touching = 0, speed = 0, turns = 0, edge = 0.5, wrap = 0.0012, length = 1.6, click = 0, pluck = 0, noiseA = 0, noiseB = 0, wander = 0;
    double a = 0.5, b = 0.5, along = 0.5, p = 7, q = 7, across = 7, press = 0, size = 0.5, damp = 1, blunt = 0.1, clickGain = 1, hissTop = 1, hissGain = 2.2, makeup = 1, sharp = 0, heard = 0, fade = 0, loud = 0.0004;
    std::array<double, 5> amount { -1, -1, -1, -1, -1 }; int count = 0, on = -1, quiet = 0;
};
}
