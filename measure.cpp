// Mediciones de calidad de BRUMA v3 (criterios del BRIEF_PRO.md)
// g++ -O3 -std=c++17 -I../Source measure.cpp -o measure && ./measure
#include "BrumaEngine.h"
#include <cstdio>
#include <complex>
#include <xmmintrin.h>
#include <pmmintrin.h>
using namespace bruma;

static std::vector<float> renderNote (Params p, int note, float secs, float sr, bool os, uint32_t seed, std::vector<float>* Rout = nullptr)
{
    Engine e; e.setRunSeed (seed); e.oversample = os; e.prepare (sr); e.p = p;
    e.noteOn (note, 0.9f);
    const int n = (int) (secs * sr); std::vector<float> L (n), R (n);
    for (int i = 0; i < n; i += 256) e.process (&L[i], &R[i], std::min (256, n - i));
    if (Rout) *Rout = R;
    return L;
}

// DFT de Goertzel-like: energía en bins armónicos vs resto (para aliasing)
static void harmonicSplit (const std::vector<float>& x, int start, int len, float f0, float sr, double& harm, double& other)
{
    harm = other = 0;
    const int N = len; std::vector<float> w (N);
    for (int i = 0; i < N; ++i) w[i] = x[start + i] * (0.5f - 0.5f * std::cos (kTwoPi * i / N));
    const int bins = N / 2;
    for (int k = 1; k < bins; k += 1)
    {
        const double f = (double) k * sr / N;
        if (f > 20000) break;
        std::complex<double> acc = 0; const double om = -2.0 * M_PI * k / N;
        // DFT directo submuestreado (cada 4 bins) para ahorrar
        if (k % 4) continue;
        for (int i = 0; i < N; ++i) acc += (double) w[i] * std::polar (1.0, om * i);
        const double e = std::norm (acc);
        const double h = f / f0; const double dist = std::fabs (h - std::round (h)) * f0;
        if (dist < 6.0) harm += e; else other += e;
    }
}

int main()
{
    _MM_SET_FLUSH_ZERO_MODE (_MM_FLUSH_ZERO_ON); _MM_SET_DENORMALS_ZERO_MODE (_MM_DENORMALS_ZERO_ON);
    const float SR = 48000;

    // 1) ALIASING: pliegue al máximo, nota aguda, filtro abierto
    {
        Params p; p.fold = 1; p.sub = 0; p.texture = 0; p.tone = 1; p.sustain = 1; p.attack = 0; p.drift = 0;
        p.echo = p.haze = p.grains = 0; p.width = 0; p.drive = 0; p.thick = 0; p.fm = 0; p.age = 0;
        for (int note : { 72, 84, 96 })
        {
            const float f0 = mtof ((float) note);
            for (int os = 0; os < 2; ++os)
            {
                auto x = renderNote (p, note, 1.6f, SR, os, 7);
                char fn[64]; snprintf (fn, sizeof fn, "alias_%d_%d.raw", note, os);
                FILE* f = fopen (fn, "wb"); fwrite (x.data() + 48000, 4, 16384 * 2, f); fclose (f);
            }
        }
    }

    // 2) SUB EN MONO y nada por encima de 6 kHz (bajo Nube Grave)
    {
        Params p; for (auto& pr : factoryPresets()) if (std::string (pr.name).find ("Nube Grave") == 0) p = pr.p;
        std::vector<float> R; auto L = renderNote (p, 33, 6.0f, SR, true, 3, &R);
        double sideLow = 0, midLow = 0, hi = 0, tot = 0;
        OnePole a, b, c, d, hp1, hp2; a.setHz (80, SR); b.setHz (80, SR); c.setHz (80, SR); d.setHz (80, SR); hp1.setHz (6000, SR); hp2.setHz (6000, SR);
        for (size_t i = 24000; i < L.size(); ++i)
        {
            const float m = 0.5f * (L[i] + R[i]), s = 0.5f * (L[i] - R[i]);
            const float ml = b.lp (a.lp (m)), sl = d.lp (c.lp (s));
            const float h = hp2.hp (hp1.hp (m));
            midLow += ml * ml; sideLow += sl * sl; hi += h * h; tot += m * m;
        }
        printf ("sub <80 Hz: lateral/central = %.1f dB (mono si < -40)\n", 10 * std::log10 (sideLow / midLow + 1e-30));
        printf ("energia >6 kHz en el bajo: %.1f dB respecto al total\n", 10 * std::log10 (hi / tot + 1e-30));
    }

    // 3) DOS RENDERS DE LA MISMA NOTA (sesiones distintas)
    {
        Params p; for (auto& pr : factoryPresets()) if (std::string (pr.name).find ("Niebla") == 0) p = pr.p;
        p.echo = p.haze = p.grains = 0;
        auto a = renderNote (p, 50, 3.0f, SR, true, 11), b = renderNote (p, 50, 3.0f, SR, true, 99);
        auto c = renderNote (p, 50, 3.0f, SR, true, 11);
        double ab = 0, aa = 0, bb = 0, ac = 0;
        for (size_t i = 0; i < a.size(); ++i) { ab += a[i] * b[i]; aa += a[i] * a[i]; bb += b[i] * b[i]; ac += std::fabs (a[i] - c[i]); }
        double diff = 0; for (size_t i = 0; i < a.size(); ++i) diff += (a[i] - b[i]) * (a[i] - b[i]);
        // parecido perceptivo: energía por bandas de tercio de octava (no la forma de onda, que se desfasa)
        auto bands = [SR] (const std::vector<float>& x) {
            std::vector<double> e;
            for (double fc = 40; fc < 12000; fc *= 1.26)
            {
                SVF f; f.set ((float) fc, 4.3f, SR); double acc = 0;
                for (size_t i = 0; i < x.size(); ++i) { const float y = f.bandNorm (x[i]); acc += y * y; }
                e.push_back (10 * std::log10 (acc + 1e-20));
            }
            return e; };
        auto ea = bands (a), eb = bands (b); double md = 0, mx = 0, ref = *std::max_element (ea.begin(), ea.end());
        int cnt = 0;
        for (size_t i = 0; i < ea.size(); ++i) if (ea[i] > ref - 40) { md += std::fabs (ea[i] - eb[i]); mx = std::max (mx, std::fabs (ea[i] - eb[i])); ++cnt; }
        printf ("dos sesiones de la misma nota: forma de onda distinta (correlacion %.2f), timbre por bandas: diferencia media %.2f dB, max %.2f dB | misma semilla identica: %s\n",
                ab / std::sqrt (aa * bb), md / cnt, mx, ac == 0 ? "si" : "no");
        (void) diff;
    }

    // 4) ESTRES a 3 frecuencias de muestreo: todo al máximo, notas rápidas, matriz llena
    for (float sr : { 44100.0f, 48000.0f, 96000.0f })
    {
        Engine e; e.setRunSeed (5); e.prepare (sr); Params p;
        for (float* f : { &p.dub, &p.echo, &p.haze, &p.space, &p.drive, &p.texture, &p.dust, &p.ring, &p.fold, &p.punch, &p.output,
                          &p.air, &p.thick, &p.twist, &p.grains, &p.spray, &p.pulse, &p.dry, &p.inharm, &p.fm, &p.xmod, &p.reso, &p.age, &p.trigProb })
            *f = 1;
        for (int s = 0; s < kSlots; ++s) p.slot (s, 1 + s % (kNumSrc - 1), 1 + (s * 3) % (kNumDst - 1), (s % 2) ? 1.0f : -1.0f);
        e.p = p; Rng r; std::vector<float> L (512), R (512), I (512); float pk = 0; bool bad = false; double maxJump = 0;
        float prev = 0;
        for (int k = 0; k < (int) (sr * 30 / 512); ++k)
        {
            if (k % 23 == 0) e.noteOn (20 + (k * 7) % 90, r.uni());
            if (k % 23 == 11) e.noteOff (20 + ((k - 11) * 7) % 90);
            if (k % 300 == 0) { e.p.mono = (k / 300) % 2; e.p.reso = (k / 300) % 3 * 0.5f; }
            for (int i = 0; i < 512; ++i) I[i] = (k % 9 == 0) ? r.bi() : 0.8f * std::sin (i * 0.05f);
            e.process (L.data(), R.data(), 512, I.data(), I.data());
            for (int i = 0; i < 512; ++i)
            {
                if (! std::isfinite (L[i]) || ! std::isfinite (R[i])) bad = true;
                pk = std::max (pk, std::fabs (L[i]));
                maxJump = std::max (maxJump, (double) std::fabs (L[i] - prev)); prev = L[i];
            }
        }
        printf ("estres %.0f Hz (todo al maximo, 30 s): pico %.3f, salto max entre muestras %.3f, %s\n", sr, pk, maxJump, bad ? "NaN!" : "sin NaN");
    }

    // 5) CLICS en uso normal: preset de bajo, notas cortas legato/stacatto, salto máximo relativo
    {
        Params p; for (auto& pr : factoryPresets()) if (std::string (pr.name).find ("Sub Ritual") == 0) p = pr.p;
        Engine e; e.setRunSeed (2); e.prepare (SR); e.p = p; std::vector<float> L (256), R (256);
        double maxD2 = 0, peak = 0; float p1 = 0, p2 = 0;
        for (int k = 0; k < (int) (SR * 10 / 256); ++k)
        {
            if (k % 20 == 0) e.noteOn (33 + (k / 20) % 5 * 2, 0.9f);
            if (k % 20 == 12) e.noteOff (33 + (k / 20) % 5 * 2);
            e.process (L.data(), R.data(), 256);
            for (int i = 0; i < 256; ++i) { maxD2 = std::max (maxD2, (double) std::fabs (L[i] - 2 * p1 + p2)); peak = std::max (peak, (double) std::fabs (L[i])); p2 = p1; p1 = L[i]; }
        }
        printf ("clics (bajo, 10 s de notas): 2a derivada max = %.1f%% del pico (umbral 5%%)\n", 100 * maxD2 / peak);
    }
    return 0;
}
