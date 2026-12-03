#pragma once
#include <vector>
#include <cmath>
#include <algorithm>

// YIN pitch detector running on a 2x-decimated signal (cheap enough for real time).
class PitchDetector
{
public:
    void prepare (double sampleRate)
    {
        srD = (float) (sampleRate * 0.5);
        W = 512;
        maxTau = (int) (srD / 40.f) + 4;
        ring.assign (4096, 0.f); mask = 4095; wr = 0; filled = 0; phase = 0; acc = 0.f;
        lin.assign ((size_t) (W + maxTau + 8), 0.f);
        diff.assign ((size_t) maxTau + 8, 0.f);
        cmnd.assign ((size_t) maxTau + 8, 1.f);
    }

    void push (float x)
    {
        acc += x;
        if (++phase == 2)
        {
            ring[(size_t) (wr & mask)] = 0.5f * acc;
            ++wr; if (filled < 4096) ++filled;
            acc = 0.f; phase = 0;
        }
    }

    // returns true when a voiced pitch was found. f0 in Hz (of the original sample rate)
    bool detect (float fmin, float fmax, float threshold, float& f0, float& confidence)
    {
        const int tauMin = std::max (2, (int) (srD / fmax));
        const int tauMax = std::min (maxTau, (int) (srD / fmin));
        const int need = W + tauMax + 2;
        if (filled < need || tauMax <= tauMin + 2) return false;

        for (int i = 0; i < need; ++i)
            lin[(size_t) i] = ring[(size_t) ((wr - need + i) & mask)];

        float energy = 0.f;
        for (int j = 0; j < W; ++j) energy += lin[(size_t) j] * lin[(size_t) j];
        if (energy / (float) W < 1.0e-7f) return false;           // silence gate (~ -70 dBFS)

        for (int tau = 1; tau <= tauMax; ++tau)
        {
            float s = 0.f;
            for (int j = 0; j < W; ++j) { const float d = lin[(size_t) j] - lin[(size_t) (j + tau)]; s += d * d; }
            diff[(size_t) tau] = s;
        }
        cmnd[0] = 1.f;
        float run = 0.f;
        for (int tau = 1; tau <= tauMax; ++tau)
        {
            run += diff[(size_t) tau];
            cmnd[(size_t) tau] = run > 0.f ? diff[(size_t) tau] * (float) tau / run : 1.f;
        }

        int best = -1;
        for (int tau = tauMin; tau < tauMax; ++tau)
            if (cmnd[(size_t) tau] < threshold)
            {
                while (tau + 1 < tauMax && cmnd[(size_t) tau + 1] < cmnd[(size_t) tau]) ++tau;
                best = tau; break;
            }
        if (best < 0) return false;

        const float s0 = cmnd[(size_t) best - 1], s1 = cmnd[(size_t) best], s2 = cmnd[(size_t) best + 1];
        const float den = s0 + s2 - 2.f * s1;
        const float tauF = (float) best + (den != 0.f ? 0.5f * (s0 - s2) / den : 0.f);
        f0 = srD / tauF;
        confidence = 1.f - s1;
        return true;
    }

private:
    float srD = 24000.f, acc = 0.f;
    int W = 512, maxTau = 600, mask = 4095, filled = 0, phase = 0;
    long long wr = 0;
    std::vector<float> ring, lin, diff, cmnd;
};
