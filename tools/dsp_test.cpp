// Standalone sanity test for the DSP (no JUCE needed):  g++ -O2 -std=c++17 -I../Source dsp_test.cpp -o dsp_test
#include "PitchDetector.h"
#include "PitchShifter.h"
#include <cstdio>
int main()
{
    const double sr = 48000.0; const float f_in = 220.f, semis = 3.f;
    PitchDetector det; det.prepare (sr); PitchShifter sh; sh.prepare (sr);
    const float ratio = std::pow (2.f, semis / 12.f);
    float f0 = 0, conf = 0, W = sh.range() * 0.9f, lastDet = 0;
    std::vector<float> out;
    for (int n = 0; n < (int) sr * 3; ++n)
    {
        float x = 0.5f * std::sin (6.2831853f * f_in * (float) n / (float) sr);
        det.push (x);
        if (n % 256 == 0 && det.detect (70.f, 800.f, 0.2f, f0, conf))
        {
            lastDet = f0;
            const float T = (float) sr / f0; W = std::min (sh.range(), std::max (1.f, std::floor (sh.range() / T)) * T);
        }
        out.push_back (sh.process (x, ratio, W, 0.f));
    }
    int zc = 0, start = (int) sr, end = (int) sr * 3;
    for (int i = start + 1; i < end; ++i) if (out[(size_t) i - 1] < 0 && out[(size_t) i] >= 0) ++zc;
    std::printf ("detected %.2f Hz (expect %.1f)\n", lastDet, f_in);
    std::printf ("shifted  %.2f Hz (expect %.2f)\n", zc / 2.0, f_in * ratio);
}
