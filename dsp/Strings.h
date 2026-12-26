#pragma once
#include "Common.h"
#include <xmmintrin.h>

namespace scrape
{
/** One note of the piano: a pair of strings, a little apart, and the ringing along their length that does not depend on where they are touched. */
class Note
{
public:
    void make (int index)
    {
        Random r; r.s = 7919u * (uint32_t) (index + 1); hz.clear(); loud.clear(); order.clear(); wide.clear();
        const double f0 = hertz (index), L = metres (index);
        for (int pair = 0; pair < 2; ++pair)
            for (int k = 1; k < 200; ++k)
            {
                const double f = k * f0 * (pair == 0 ? 1 - 0.4 / 60 : 1 + 0.5 / 60) * std::sqrt (1 + 1.2e-4 * k * k) * (1 + 0.008 * r.bell());
                if (f > 5000) break;
                hz.push_back (f); order.push_back (k); wide.push_back (0); loud.push_back (0.22 * std::exp (0.3 * r.bell()) / (1 + f / 1500) * 2 * pi * f / 200);
            }
        struct Band { double f, g, width; };
        for (auto b : { Band { 745, 1, 60 }, { 1720, 0.8, 220 }, { 2650, 0.5, 420 }, { 3700, 0.3, 600 }, { 4770, 0.2, 800 } })
        { hz.push_back (b.f * std::sqrt (1.6 / L)); order.push_back (0); wide.push_back (b.width); loud.push_back (b.g * 13.2 * std::sqrt (b.width / 60)); }
        while (hz.size() % lanes) { hz.push_back (0); order.push_back (0); wide.push_back (1); loud.push_back (0); }
        const auto n = hz.size(); for (auto* v : { &c, &s, &x, &y, &g, &place }) v->assign (n, 0.0f);
        reset(); tunedSize = -1;
    }
    void reset() { std::fill (x.begin(), x.end(), 0.0f); std::fill (y.begin(), y.end(), 0.0f); alive = false; }

    /** size: 1 as it is, 0.5 an octave lower, as if taped and slowed. damp: 1 as in the third trial, more is softer. */
    void tune (double size, double damp, double rate)
    {
        if (size == tunedSize && damp == tunedDamp && rate == tunedRate) return;
        tunedSize = size; tunedDamp = damp; tunedRate = rate;
        for (size_t i = 0; i < hz.size(); ++i)
        {
            const double f = hz[i], w = 2 * pi * f * size / rate; if (loud[i] == 0 || w > 2.8) { c[i] = s[i] = g[i] = 0; continue; }
            const double life = wide[i] > 0 ? 1 / (pi * wide[i] * (0.5 + 0.5 * damp)) : 1 / (3 + f / 130 * (1 + 2.2 * damp));        // seconds to fall by e
            const double q = std::exp (-size / (life * rate)), level = wide[i] > 0 ? 1.0 : std::sqrt (1 / (life * (3 + f / 130)));
            c[i] = (float) (q * std::cos (w)); s[i] = (float) (q * std::sin (w)); g[i] = (float) (loud[i] * level * size * (1 - q) / std::sin (w));
        }
    }
    /** Which of the string's notes can be started from here: none has any effect at a point where it stands still. */
    void touch (double along)
    {
        const double a = std::clamp (along, 0.0, 1.0) * pi, turn = 2 * std::cos (a); double was = 0, now = std::sin (a); int k = 1;
        for (size_t i = 0; i < order.size(); ++i)
        {
            if (order[i] == 0) { place[i] = g[i]; continue; }
            if (order[i] < k) { k = 1; was = 0; now = std::sin (a); }
            while (k < order[i]) { const double next = turn * now - was; was = now; now = next; ++k; }
            place[i] = (float) now * g[i];
        }
    }
    float next (float e)
    {
        const __m128 in = _mm_set1_ps (e); __m128 all = _mm_setzero_ps(); const size_t n = x.size();
        for (size_t i = 0; i < n; i += lanes)
        {
            const __m128 u = _mm_loadu_ps (&x[i]), v = _mm_loadu_ps (&y[i]), C = _mm_loadu_ps (&c[i]), S = _mm_loadu_ps (&s[i]);
            const __m128 now = _mm_add_ps (_mm_mul_ps (S, u), _mm_mul_ps (C, v));
            _mm_storeu_ps (&x[i], _mm_add_ps (_mm_sub_ps (_mm_mul_ps (C, u), _mm_mul_ps (S, v)), _mm_mul_ps (_mm_loadu_ps (&place[i]), in))); _mm_storeu_ps (&y[i], now); all = _mm_add_ps (all, now);
        }
        alignas (16) float t[4]; _mm_store_ps (t, all); return t[0] + t[1] + t[2] + t[3];
    }
    /** How much is still ringing. Below hearing, the string is left out until it is touched. */
    bool settle() { float m = 0; for (float v : x) m = std::max (m, std::abs (v)); for (float v : y) m = std::max (m, std::abs (v)); if (m < 1e-4f) reset(); return alive; }

    bool alive = false; float swing = 0;
private:
    static constexpr size_t lanes = 4;
    std::vector<double> hz, loud, wide; std::vector<int> order;
    std::vector<float> c, s, x, y, g, place;
    double tunedSize = -1, tunedDamp = -1, tunedRate = 0;
};
}
