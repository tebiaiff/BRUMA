// Prueba de BRUMA FX: genera un loop seco de percusión y lo pasa por los presets de efecto.
// g++ -O2 -std=c++17 -I../Source fx_demo.cpp -o fx_demo && ./fx_demo
#include "BrumaEngine.h"
#include <cstdio>
#include <string>
using namespace bruma;

static const float SR = 48000, BPM = 120;

static std::vector<float> dryLoop (int total)
{
    std::vector<float> x (total, 0.0f);
    Rng rng; rng.seed (5);
    const double spb = 60.0 / BPM * SR;
    for (int step = 0; step * spb / 4 < total; ++step)
    {
        const int st = (int) (step * spb / 4);
        if (step % 4 == 0)   // bombo
        { double ph = 0; for (int i = 0; i < (int) (0.4f * SR) && st + i < total; ++i) { float t = i / SR; ph += (45 + 100 * std::exp (-t * 35)) / SR; x[st + i] += std::sin (kTwoPi * (float) ph) * std::exp (-t * 8) * std::min (1.0f, t * 2000) * 0.7f; } }
        if (step % 4 == 2)   // hat
        { OnePole hp; hp.setHz (6000, SR); for (int i = 0; i < (int) (0.06f * SR) && st + i < total; ++i) x[st + i] += hp.hp (rng.bi()) * std::exp (-i / SR * 60) * 0.25f; }
        if (step % 16 == 7 || step % 16 == 10 || step % 16 == 14)   // rimshot / clave
        { for (int i = 0; i < (int) (0.05f * SR) && st + i < total; ++i) { float t = i / SR; x[st + i] += (std::sin (kTwoPi * 1700 * t) + 0.5f * rng.bi()) * std::exp (-t * 90) * 0.35f; } }
    }
    return x;
}

int main()
{
    const int total = (int) (SR * 16);
    auto x = dryLoop (total);
    const auto presets = fxPresets();
    for (size_t pi = 0; pi < presets.size(); ++pi)
    {
        const auto& pr = presets[pi];
        Engine e; e.prepare (SR); e.p = pr.p; e.setTempo (BPM);
        std::vector<float> L (total), R (total);
        for (int pos = 0; pos < total; pos += 256)
        {
            const int n = std::min (256, total - pos);
            e.process (&L[pos], &R[pos], n, &x[pos], &x[pos]);
        }
        float pk = 0; double sum = 0; bool bad = false;
        for (int i = 0; i < total; ++i) { if (! std::isfinite (L[i])) bad = true; pk = std::max (pk, std::fabs (L[i])); sum += L[i] * L[i]; }
        printf ("%-26s peak %.3f rms %.4f %s\n", pr.name, pk, std::sqrt (sum / total), bad ? "NaN!" : "");
        std::string fn = "fx_" + std::to_string (pi) + ".raw";
        FILE* f = fopen (fn.c_str(), "wb");
        for (int i = 0; i < total; ++i) { float a = L[i], b = R[i]; fwrite (&a, 4, 1, f); fwrite (&b, 4, 1, f); }
        fclose (f);
    }
    FILE* f = fopen ("fx_dry.raw", "wb");
    for (int i = 0; i < total; ++i) { fwrite (&x[i], 4, 1, f); fwrite (&x[i], 4, 1, f); }
    fclose (f);
    return 0;
}
