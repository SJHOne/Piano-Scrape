#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

/** The bass strings of a piano frame, scraped with a coin. Plain C++, no JUCE. The figures come from the trials in trial/,
    which were measured against recordings; what they mean about real strings is partly a guess. */
namespace scrape
{
constexpr double pi = 3.14159265358979323846;
inline double towards (double seconds, double rate) { return seconds <= 0 ? 1.0 : 1 - std::exp (-1 / (seconds * rate)); }
inline double mix (double a, double b, double x) { return a + (b - a) * x; }

struct Random
{
    uint32_t s = 1963;
    double even() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s * (1 / 4294967296.0); }
    /** Close enough to the bell curve, and never far from the middle. */
    double bell() { double t = -3; for (int i = 0; i < 6; ++i) t += even(); return t * 1.4142; }
};

/** Copper-wound strings, A0 to E2, lowest first. Going up they get shorter, and the copper thinner. */
constexpr int strings = 20;
inline double hertz (int i) { return 27.5 * std::pow (2.0, i / 12.0); }
inline double metres (double i) { return 1.95 * std::pow (1.25 / 1.95, i / (strings - 1)); }
inline double copper (double i) { return 0.00175 * std::pow (0.7 / 1.75, i / (strings - 1)); }        // from one turn to the next

/** Where the coin is. across: the string, 0 to 19. along: the place on it, 0 to 1. press: 0 to 1. */
struct Hand { bool down = false; double across = 7, along = 0.5, press = 0; };
}
