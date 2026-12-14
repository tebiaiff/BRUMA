// Demos de BRUMA v3.1: escalas (misma melodía generativa en 4 modos) y barrido de macros.
// g++ -O3 -std=c++17 -I../Source demos_v31.cpp -o demos_v31 && ./demos_v31
#include "BrumaEngine.h"
#include <cstdio>
#include <string>
#include <xmmintrin.h>
#include <pmmintrin.h>
using namespace bruma;
static const float SR = 48000.0f;

static void save (const char* path, std::vector<float>& L, std::vector<float>& R)
{
    float pk = 1e-9f; const size_t n = L.size();
    for (size_t i = 0; i < n; ++i) { const float f = std::min (1.0f, (float) (n - i) / (SR * 2)); L[i] *= f; R[i] *= f; pk = std::max (pk, std::max (std::fabs (L[i]), std::fabs (R[i]))); }
    FILE* fp = fopen (path, "wb");
    for (size_t i = 0; i < n; ++i) { float a = L[i] * 0.89f / pk, b = R[i] * 0.89f / pk; fwrite (&a, 4, 1, fp); fwrite (&b, 4, 1, fp); }
    fclose (fp);
}

int main()
{
    _MM_SET_FLUSH_ZERO_MODE (_MM_FLUSH_ZERO_ON); _MM_SET_DENORMALS_ZERO_MODE (_MM_DENORMALS_ZERO_ON);

    // 1) ESCALAS: un S&H cuantizado crea la melodía; cambia el modo cada 8 s (Re dórico, frigio, lidio, locrio)
    {
        Params p; p.mono = 1; p.glide = 0.12f; p.fold = 0.15f; p.sub = 0.25f; p.thick = 0.4f; p.twist = 0.3f;
        p.texture = 0.35f; p.dust = 0.3f; p.ring = 0.8f; p.dustScale = 1;
        p.attack = 0.1f; p.decay = 0.5f; p.sustain = 1; p.tone = 0.45f; p.reso = 0.3f;
        p.scaleRoot = 2; p.quantMod = 1; p.shDiv = 1; p.shSlew = 0.0f; p.trigDiv = 1; p.trigProb = 0.8f; p.fRise = 0; p.fFall = 0.3f;
        p.slot (0, srcSH, dstPitch, 0.6f); p.slot (1, srcFunc, dstVolume, 0.7f); p.slot (2, srcFunc, dstTone, 0.3f);
        p.echo = 0.4f; p.echoDiv = 2; p.dub = 0.6f; p.murk = 0.6f; p.haze = 0.35f; p.space = 0.7f; p.breath = 0.4f; p.drive = 0.25f;
        Engine e; e.setRunSeed (5); e.prepare (SR); e.setTempo (120);
        const int modes[4] = { 2, 3, 4, 7 };   // dórico, frigio, lidio, locrio
        const int seg = (int) (SR * 8); std::vector<float> L (seg * 4 + (int) SR * 3), R (L.size());
        for (int m = 0; m < 4; ++m)
        {
            p.scaleMode = modes[m]; e.p = p;
            if (m == 0) e.noteOn (50, 0.9f);   // Re3 sostenido; el S&H hace la melodía
            for (int i = 0; i < seg; i += 256) e.process (&L[(size_t) (m * seg + i)], &R[(size_t) (m * seg + i)], std::min (256, seg - i));
        }
        e.noteOff (50);
        for (size_t i = (size_t) seg * 4; i < L.size(); i += 256) e.process (&L[i], &R[i], (int) std::min<size_t> (256, L.size() - i));
        save ("v31_escalas.raw", L, R);
    }

    // 2) MACROS: un pad sostenido; cada macro va de 0 a 1 y vuelve al centro (6 s cada una)
    {
        Params base; for (auto& pr : factoryPresets()) if (std::string (pr.name).find ("Bruma de Houston") == 0) base = pr.p;
        Engine e; e.setRunSeed (6); e.prepare (SR); e.setTempo (120); e.p = base;
        for (int n : { 50, 57, 60, 64 }) e.noteOn (n, 0.6f);
        const int seg = (int) (SR * 6); std::vector<float> L (seg * 5), R (L.size());
        float Params::* macros[4] = { &Params::mCharacter, &Params::mMotion, &Params::mSpace, &Params::mTexture };
        for (int i = 0; i < seg; i += 256) e.process (&L[(size_t) i], &R[(size_t) i], 256);           // 6 s neutro
        for (int m = 0; m < 4; ++m)
            for (int i = 0; i < seg; i += 256)
            {
                const float t = (float) i / seg;                                     // 0 -> 1 -> 0.5
                Params p = base; p.*macros[m] = t < 0.5f ? t * 2.0f : 1.0f - (t - 0.5f);
                e.p = p;
                e.process (&L[(size_t) ((m + 1) * seg + i)], &R[(size_t) ((m + 1) * seg + i)], 256);
            }
        save ("v31_macros.raw", L, R);
    }
    return 0;
}
