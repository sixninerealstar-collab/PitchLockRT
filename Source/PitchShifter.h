#pragma once
#include <vector>
#include <cmath>
#include <algorithm>

// Two-tap delay-line pitch shifter with period-aligned jumps (PSOLA-like).
// Jumps are multiples of the detected pitch period, so the splice points stay in phase.
class PitchShifter
{
public:
    void prepare (double sr)
    {
        R    = (float) std::round (0.0213 * sr);
        dMin = (float) std::round (0.0013 * sr) + 2.f;
        dMax = dMin + R;
        buf.assign (16384, 0.f); mask = 16383; wr = 0;
        d0 = dMin + R * 0.25f; d1 = dMin + R * 0.75f;
    }
    float latency() const { return dMin + R * 0.5f; }
    float range() const   { return R; }

    // ratio > 1 raises pitch. W = jump length (<= range, ideally n * period). dry 0..1
    float process (float x, float ratio, float W, float dry)
    {
        buf[(size_t) (wr & mask)] = x;
        const float step = 1.f - ratio;
        d0 += step; d1 += step;
        wrap (d0, W); wrap (d1, W);

        const float w0 = weight (d0), w1 = weight (d1);
        const float wet = (w0 * read (d0) + w1 * read (d1)) / (w0 + w1 + 1.0e-6f);
        const float dryTap = read (dMin + R * 0.5f);
        ++wr;
        return dryTap * dry + wet * (1.f - dry);
    }

private:
    void wrap (float& d, float W) const
    {
        if (W < 8.f) W = R;
        int guard = 0;
        while (d > dMax && guard++ < 8) d -= W;
        while (d < dMin && guard++ < 8) d += W;
        d = std::min (std::max (d, dMin), dMax);
    }
    float weight (float d) const
    {
        const float u = std::min (1.f, std::max (0.f, (d - dMin) / R));
        const float s = std::sin (3.14159265f * u);
        return s * s;
    }
    float read (float delay) const
    {
        const float pos = (float) wr - delay;
        const long long i = (long long) std::floor (pos);
        const float f = pos - (float) i;
        const float a = buf[(size_t) (i & mask)], b = buf[(size_t) ((i + 1) & mask)];
        return a + (b - a) * f;
    }

    std::vector<float> buf;
    long long wr = 0; int mask = 16383;
    float R = 1024.f, dMin = 64.f, dMax = 1088.f, d0 = 0.f, d1 = 0.f;
};
