// Demos de BRUMA v3: bajo solo, nota sostenida con cola, loop sin bombo de 32 compases, antes/después del FX.
// g++ -O3 -std=c++17 -I../Source demos_v3.cpp -o demos_v3 && ./demos_v3
#include "BrumaEngine.h"
#include <cstdio>
#include <string>
#include <xmmintrin.h>
#include <pmmintrin.h>
using namespace bruma;

static const float SR = 48000.0f;
struct Ev { double beat; int note; float vel; double len; };

static Params preset (const char* name, bool fx = false)
{
    for (auto& p : fx ? fxPresets() : factoryPresets()) if (std::string (p.name).find (name) == 0) return p.p;
    fprintf (stderr, "preset no encontrado: %s\n", name); return Params{};
}

static void render (std::vector<float>& L, std::vector<float>& R, const Params& prm, const std::vector<Ev>& evs,
                    float bpm, float gain, uint32_t seed, const float* in = nullptr)
{
    Engine e; e.setRunSeed (seed); e.prepare (SR); e.p = prm; e.setTempo (bpm);
    const double spb = 60.0 / bpm * SR;
    struct M { int t; bool on; int n; float v; };
    std::vector<M> ms;
    for (auto& ev : evs) { ms.push_back ({ (int) (ev.beat * spb), true, ev.note, ev.vel }); ms.push_back ({ (int) ((ev.beat + ev.len) * spb), false, ev.note, 0 }); }
    std::sort (ms.begin(), ms.end(), [] (const M& a, const M& b) { return a.t < b.t || (a.t == b.t && ! a.on && b.on); });
    const int total = (int) L.size(); std::vector<float> bl (256), br (256); size_t mi = 0;
    for (int pos = 0; pos < total; )
    {
        while (mi < ms.size() && ms[mi].t <= pos) { if (ms[mi].on) e.noteOn (ms[mi].n, ms[mi].v); else e.noteOff (ms[mi].n); ++mi; }
        int n = std::min (256, total - pos);
        if (mi < ms.size()) n = std::min (n, std::max (1, ms[mi].t - pos));
        e.process (bl.data(), br.data(), n, in ? in + pos : nullptr, in ? in + pos : nullptr);
        for (int i = 0; i < n; ++i) { L[pos + i] += bl[i] * gain; R[pos + i] += br[i] * gain; }
        pos += n;
    }
}

static void save (const char* path, std::vector<float> L, std::vector<float> R, float fadeSec = 2.0f)
{
    const size_t n = L.size(); float pk = 1e-9f;
    for (size_t i = 0; i < n; ++i)
    {
        const float f = std::min (1.0f, (float) (n - i) / (SR * fadeSec));
        L[i] *= f; R[i] *= f; pk = std::max (pk, std::max (std::fabs (L[i]), std::fabs (R[i])));
    }
    FILE* fp = fopen (path, "wb");
    for (size_t i = 0; i < n; ++i) { float a = L[i] * 0.89f / pk, b = R[i] * 0.89f / pk; fwrite (&a, 4, 1, fp); fwrite (&b, 4, 1, fp); }
    fclose (fp);
}

int main()
{
    _MM_SET_FLUSH_ZERO_MODE (_MM_FLUSH_ZERO_ON); _MM_SET_DENORMALS_ZERO_MODE (_MM_DENORMALS_ZERO_ON);

    // 1) BAJO SOLO: "Ola Larga" con la progresión del live (Fa#1 - Do#2 - Fa#1 - Do#3/Fa#2), luego "Sub Vactrol"
    {
        const float bpm = 120; const int total = (int) (SR * 44);
        std::vector<float> L (total), R (total);
        // 6 s por nota = 12 negras a 120
        render (L, R, preset ("Ola Larga"), { { 0, 30, 0.9f, 11.5 }, { 12, 37, 0.9f, 11.5 }, { 24, 30, 0.9f, 11.5 }, { 36, 42, 0.85f, 11.5 } }, bpm, 1.0f, 21);
        std::vector<Ev> pl; const int notes[8] = { 30, 30, 37, 30, 33, 30, 37, 42 };
        for (int k = 0; k < 32; ++k) if (k % 4 != 3) pl.push_back ({ 50.0 + k * 0.75, notes[k % 8], 0.7f + 0.3f * (k % 2), 0.3 });
        render (L, R, preset ("Sub Vactrol"), pl, bpm, 0.9f, 22);
        save ("v3_bajo_solo.raw", L, R);
    }

    // 2) NOTA SOSTENIDA CON COLA: "Nube Grave" (voz v3) 6 s y suelta
    {
        const int total = (int) (SR * 16); std::vector<float> L (total), R (total);
        render (L, R, preset ("Nube Grave"), { { 0, 38, 0.9f, 11.8 } }, 118, 1.0f, 23);
        save ("v3_nota_cola.raw", L, R, 1.0f);
    }

    // 3) LOOP SIN BOMBO, 32 compases a 122 BPM
    {
        const float bpm = 122; const double beats = 32 * 4; const int total = (int) (beats * 60.0 / bpm * SR + SR * 4);
        std::vector<float> L (total), R (total);
        const int roots[4] = { 30, 30, 26, 28 };                        // Fa#1 Fa#1 Re1 Mi1
        const int chords[4][4] = { { 54, 57, 61, 64 }, { 54, 57, 61, 66 }, { 50, 54, 57, 61 }, { 52, 56, 59, 63 } };
        std::vector<Ev> bass, pad, eup, dust, rain;
        for (int b = 0; b < 32; b += 2)
        {
            const int s = (b / 2) % 4;
            if (b >= 4) bass.push_back ({ b * 4.0, roots[s], 0.9f, 7.9 });
            for (int k = 0; k < 4; ++k) pad.push_back ({ b * 4.0 + 0.04 * k, chords[s][k], 0.5f, 7.8 });
            if (b >= 12 && b < 28) for (int k = 1; k < 4; ++k) eup.push_back ({ b * 4.0, chords[s][k] + 12, 0.55f, 7.8 });
        }
        dust.push_back ({ 0, 78, 0.7f, 120 });
        rain.push_back ({ 64, 73, 0.6f, 48 });
        render (L, R, preset ("Bruma de Houston"), pad, bpm, 0.35f, 31);
        render (L, R, preset ("Sin Bombo"), bass, bpm, 1.0f, 32);
        render (L, R, preset ("Polvo de Club"), dust, bpm, 0.5f, 33);
        render (L, R, preset ("Euforia Contenida"), eup, bpm, 0.4f, 34);
        render (L, R, preset ("Lluvia S&H"), rain, bpm, 0.3f, 35);
        save ("v3_loop_sin_bombo.raw", L, R, 4.0f);
    }

    // 4) FX ANTES / DESPUÉS: loop seco de percusión + bajo, luego por "Sub a Nube" y "Disparo Dub"
    {
        const float bpm = 120; const int seg = (int) (SR * 12); std::vector<float> dry (seg, 0.0f);
        Rng rng; rng.seed (5); const double spb = 60.0 / bpm * SR;
        for (int step = 0; step * spb / 4 < seg; ++step)
        {
            const int st = (int) (step * spb / 4);
            if (step % 8 == 0) { double ph = 0; for (int i = 0; i < (int) (0.5f * SR) && st + i < seg; ++i) { float t = i / SR; ph += 55.0 / SR; dry[st + i] += std::sin (kTwoPi * (float) ph) * std::exp (-t * 4) * std::min (1.0f, t * 800) * 0.5f; } }
            if (step % 4 == 2) { OnePole hp; hp.setHz (6000, SR); for (int i = 0; i < (int) (0.05f * SR) && st + i < seg; ++i) dry[st + i] += hp.hp (rng.bi()) * std::exp (-i / SR * 70) * 0.2f; }
            if (step % 16 == 7 || step % 16 == 13) { for (int i = 0; i < (int) (0.05f * SR) && st + i < seg; ++i) { float t = i / SR; dry[st + i] += (std::sin (kTwoPi * 1500 * t) + 0.4f * rng.bi()) * std::exp (-t * 80) * 0.3f; } }
        }
        std::vector<float> L, R;
        auto add = [&] (const std::vector<float>& a, const std::vector<float>& b) { L.insert (L.end(), a.begin(), a.end()); R.insert (R.end(), b.begin(), b.end()); };
        add (dry, dry);
        for (const char* name : { "Sub a Nube", "Disparo Dub" })
        {
            std::vector<float> l (seg), r (seg);
            render (l, r, preset (name, true), {}, bpm, 1.0f, 41, dry.data());
            float pk = 1e-9f; for (int i = 0; i < seg; ++i) pk = std::max (pk, std::max (std::fabs (l[i]), std::fabs (r[i])));
            for (int i = 0; i < seg; ++i) { l[i] *= 0.6f / pk; r[i] *= 0.6f / pk; }
            add (l, r);
        }
        save ("v3_fx_antes_despues.raw", L, R, 1.0f);
    }
    return 0;
}
