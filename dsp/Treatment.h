#pragma once
#include "Common.h"

namespace scrape
{
/** A second-order filter. */
struct Biquad
{
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
    double next (double x) { const double y = b0 * x + z1; z1 = b1 * x - a1 * y + z2; z2 = b2 * x - a2 * y; return y; }
    void clear() { z1 = z2 = 0; }
    void set (double B0, double B1, double B2, double A0, double A1, double A2) { b0 = B0 / A0; b1 = B1 / A0; b2 = B2 / A0; a1 = A1 / A0; a2 = A2 / A0; }
    void low (double f, double rate) { const double w = 2 * pi * std::min (f, rate * 0.45) / rate, c = std::cos (w), a = std::sin (w) / 1.41421356; set ((1 - c) / 2, 1 - c, (1 - c) / 2, 1 + a, -2 * c, 1 - a); }
    void peak (double f, double dB, double q, double rate) { const double A = std::pow (10, dB / 40), w = 2 * pi * f / rate, c = std::cos (w), a = std::sin (w) / (2 * q); set (1 + a * A, -2 * c, 1 - a * A, 1 + a / A, -2 * c, 1 - a / A); }
    void shelf (double f, double dB, bool high, double rate)
    {
        const double A = std::pow (10, dB / 40), w = 2 * pi * f / rate, c = std::cos (w) * (high ? -1 : 1), a = std::sin (w) / 1.41421356, r = 2 * std::sqrt (A) * a, k = high ? -1 : 1;
        set (A * (A + 1 - (A - 1) * c + r), k * 2 * A * (A - 1 - (A + 1) * c), A * (A + 1 - (A - 1) * c - r), A + 1 + (A - 1) * c + r, k * -2 * (A - 1 + (A + 1) * c), A + 1 + (A - 1) * c - r);
    }
};
struct OnePole { double y = 0, k = 1; void at (double f, double rate) { k = 1 - std::exp (-2 * pi * std::min (f, rate * 0.45) / rate); } double low (double x) { return y += k * (x - y); } double high (double x) { return x - low (x); } };

/** Tape taken too loud: the treble is pushed before the squash, so it gives way first. Then lost highs and unsteady speed. */
class Tape
{
public:
    void prepare (double r) { rate = r; push.at (2500, r); line.assign (4096, 0); at = 0; phase = 0; was = 0; first.y = 0; second.clear(); push.y = 0; set (0.6, 5200); }
    void begin() { phase = 0; }
    void set (double d, double top) { drive = d; first.at (top * 0.55, rate); second.low (top, rate); }
    double next (double x)
    {
        const double z = (x + 1.2 * push.high (x)) * drive;
        // The average of the curve between samples, which keeps false tones out.
        const double y = std::abs (z - was) < 1e-4 ? std::tanh (0.5 * (z + was)) : (area (z) - area (was)) / (z - was); was = z;
        line[(size_t) at] = second.next (first.low (y / drive));
        phase += 1 / rate; if (phase >= 10) phase -= 10;
        const double back = 60 + rate * (0.0012 / (2 * pi * 0.9) * std::sin (2 * pi * 0.9 * phase) + 0.0006 / (2 * pi * 9) * std::sin (2 * pi * 9 * phase));
        const double p = at - back + 4096; const int i = (int) p; const double f = p - i, a = line[(size_t) (i & 4095)], b = line[(size_t) ((i + 1) & 4095)]; at = (at + 1) & 4095;
        return a + f * (b - a);
    }
private:
    static double area (double x) { const double a = std::abs (x); return a + std::log1p (std::exp (-2 * a)) - 0.69314718; }
    double rate = 48000, drive = 0.6, was = 0, phase = 0; OnePole push, first; Biquad second; std::vector<double> line; int at = 0;
};

/** Repeats off tape, each duller than the last. */
class Echo
{
public:
    void prepare (double r) { line.assign ((size_t) (0.43 * r) + 1, 0); at = 0; dull.at (1800, r); thin.at (150, r); dull.y = thin.y = 0; }
    double next (double x) { const double heard = thin.high (dull.low (line[at])); line[at] = x + 0.32 * heard; at = (at + 1) % line.size(); return 0.32 * heard; }
private: std::vector<double> line; size_t at = 0; OnePole dull, thin;
};

/** A metal plate: sixteen delays that feed one another. Dark, and three seconds long. */
class Plate
{
public:
    void prepare (double r)
    {
        const double ms[] = { 23.1, 27.7, 31.3, 36.9, 41.1, 46.7, 51.3, 57.9, 62.3, 67.1, 72.7, 78.1, 83.9, 89.3, 94.7, 101.3 };
        for (size_t i = 0; i < n; ++i) { line[i].assign ((size_t) (ms[i] * 0.001 * r) | 1, 0); at[i] = 0; keep[i] = std::exp (-(double) line[i].size() / (0.45 * r)); dull[i].at (6000, r); dull[i].y = 0; }
        top.at (1800, r); top.y = 0;
    }
    double next (double x)
    {
        x = top.low (x); double v[n], all = 0, out = 0; for (size_t i = 0; i < n; ++i) { v[i] = keep[i] * dull[i].low (line[i][at[i]]); all += v[i]; out += i % 2 ? -v[i] : v[i]; }
        for (size_t i = 0; i < n; ++i) { line[i][at[i]] = x * (i % 3 ? 1 : -1) + v[i] - all * (2.0 / n); at[i] = (at[i] + 1) % line[i].size(); }
        return out;
    }
private: static constexpr size_t n = 16; std::array<std::vector<double>, n> line; std::array<size_t, n> at {}; std::array<double, n> keep {}; std::array<OnePole, n> dull; OnePole top;
};

/** The balance of the finished groans, fitted once to the third trial. */
class Balance
{
public:
    static constexpr std::array<double, 5> hz { 280, 560, 1130, 2260, 4500 };
    void prepare (double r, std::array<double, 5> dB = { -3.8, 0, -5, -0.6, 7 })
    { f[0].shelf (400, dB[0], false, r); f[1].peak (hz[1], dB[1], 1, r); f[2].peak (hz[2], dB[2], 1, r); f[3].peak (hz[3], dB[3], 1, r); f[4].shelf (3200, dB[4], true, r); for (auto& b : f) b.clear(); }
    double next (double x) { for (auto& b : f) x = b.next (x); return x * 1.7; }
private: std::array<Biquad, 5> f;
};
}
