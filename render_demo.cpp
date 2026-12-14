// Renderizador offline: genera una demo de BRUMA sin DAW.
// g++ -O2 -std=c++17 -I../Source render_demo.cpp -o render_demo && ./render_demo demo.wav
#include "BrumaEngine.h"
#include <chrono>
#include <cstdio>
#include <cstring>
#include <string>

using namespace bruma;

static const float SR = 48000.0f;
static const float BPM = 118.0f;
static uint32_t gSeed = 1;

struct Ev { double beat; int note; float vel; double lenBeats; };

static Params presetByName (const char* name)
{
    for (auto& p : factoryPresets()) if (std::string (p.name).find (name) != std::string::npos) return p.p;
    return Params{};
}

static void renderPart (std::vector<float>& L, std::vector<float>& R, Params prm,
                        const std::vector<Ev>& evs, float gain, double totalBeats)
{
    Engine e; e.setRunSeed (gSeed); e.prepare (SR); e.p = prm; e.setTempo (BPM);
    const double spb = 60.0 / BPM * SR;
    const int total = (int) (totalBeats * spb);
    struct M { int t; bool on; int n; float v; };
    std::vector<M> ms;
    for (auto& ev : evs) { ms.push_back ({ (int) (ev.beat * spb), true, ev.note, ev.vel });
                           ms.push_back ({ (int) ((ev.beat + ev.lenBeats) * spb), false, ev.note, 0 }); }
    std::sort (ms.begin(), ms.end(), [] (const M& a, const M& b) { return a.t < b.t || (a.t == b.t && ! a.on && b.on); });
    std::vector<float> bl (256), br (256);
    size_t mi = 0;
    for (int pos = 0; pos < total; )
    {
        while (mi < ms.size() && ms[mi].t <= pos) { if (ms[mi].on) e.noteOn (ms[mi].n, ms[mi].v); else e.noteOff (ms[mi].n); ++mi; }
        int n = std::min (256, total - pos);
        if (mi < ms.size()) n = std::min (n, std::max (1, ms[mi].t - pos));
        e.process (bl.data(), br.data(), n);
        for (int i = 0; i < n; ++i) { L[pos + i] += bl[i] * gain; R[pos + i] += br[i] * gain; }
        pos += n;
    }
}

static void writeWav (const char* path, const std::vector<float>& L, const std::vector<float>& R)
{
    FILE* f = fopen (path, "wb");
    const uint32_t n = (uint32_t) L.size(), dataBytes = n * 4, sr = (uint32_t) SR, br = sr * 4;
    const uint16_t ch = 2, bits = 16, ba = 4, fmt = 1; const uint32_t sixteen = 16, riff = 36 + dataBytes;
    fwrite ("RIFF", 1, 4, f); fwrite (&riff, 4, 1, f); fwrite ("WAVEfmt ", 1, 8, f);
    fwrite (&sixteen, 4, 1, f); fwrite (&fmt, 2, 1, f); fwrite (&ch, 2, 1, f); fwrite (&sr, 4, 1, f);
    fwrite (&br, 4, 1, f); fwrite (&ba, 2, 1, f); fwrite (&bits, 2, 1, f); fwrite ("data", 1, 4, f); fwrite (&dataBytes, 4, 1, f);
    for (uint32_t i = 0; i < n; ++i)
    {
        int16_t a = (int16_t) (clampf (L[i], -1, 1) * 32767), b = (int16_t) (clampf (R[i], -1, 1) * 32767);
        fwrite (&a, 2, 1, f); fwrite (&b, 2, 1, f);
    }
    fclose (f);
}

int main (int argc, char** argv)
{
    const char* out = argc > 1 ? argv[1] : "demo.wav";
    const bool solo = argc > 2 && std::string (argv[2]) == "solo";
    const bool bassDemo = argc > 2 && std::string (argv[2]) == "bass";
    const bool v2Demo = argc > 2 && std::string (argv[2]) == "v2";   // modo: renderizar cada preset suelto para medir
    const double bars = 24, beats = bars * 4;
    const int total = (int) (beats * 60.0 / BPM * SR);

    if (solo)
    {
        for (auto& pr : factoryPresets())
        {
            std::vector<float> L (total, 0), R (total, 0);
            std::vector<Ev> ev = { { 0, 45, 0.8f, 2 }, { 0, 52, 0.8f, 2 }, { 4, 38, 0.9f, 0.5 }, { 6, 57, 0.7f, 6 } };
            auto t0 = std::chrono::steady_clock::now();
            renderPart (L, R, pr.p, ev, 1.0f, 16);
            const double secs = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
            const int n16 = (int) (16 * 60.0 / BPM * SR);
            double peak = 0, sum = 0; bool bad = false;
            for (int i = 0; i < n16; ++i) { if (! std::isfinite (L[i])) bad = true; peak = std::max (peak, (double) std::fabs (L[i])); sum += L[i] * L[i]; }
            printf ("%-28s peak %.3f rms %.4f  cpu x%.0f realtime %s\n", pr.name, peak, std::sqrt (sum / n16),
                    (n16 / SR) / secs, bad ? "NaN!" : "");
        }
        return 0;
    }

    std::vector<float> L (total, 0), R (total, 0);
    const int chords[4][4] = { { 50, 57, 64, 65 }, { 46, 53, 57, 62 }, { 43, 50, 58, 62 }, { 45, 52, 55, 62 } };

    if (v2Demo)
    {
        std::vector<Ev> pad, bass, mar;
        const int roots[4] = { 38, 34, 31, 33 };
        for (int b = 0; b < (int) bars; b += 2)
            for (int k = 0; k < 4; ++k) pad.push_back ({ b * 4.0 + 0.03 * k, chords[(b / 2) % 4][k] + 12, 0.5f, 7.7 });
        for (int b = 6; b < (int) bars; b += 2)
            for (int k = 1; k < 4; ++k) mar.push_back ({ b * 4.0, chords[(b / 2) % 4][k], 0.5f, 7.5 });
        for (int b = 8; b < (int) bars; ++b)
        {
            const int r = roots[(b / 2) % 4];
            bass.push_back ({ b * 4.0, r, 0.9f, 2.2 });
            bass.push_back ({ b * 4.0 + 2.5, r + (b % 2 ? 7 : 12), 0.75f, 1.2 });
        }
        renderPart (L, R, presetByName ("Catedral"), pad, 0.45f, beats);
        renderPart (L, R, presetByName ("Marea"), mar, 0.45f, beats);
        renderPart (L, R, presetByName ("Bajo Ola"), bass, 1.0f, beats);
    }
    else if (bassDemo)
    {
        // Nube Grave: bajo largo con glide, notas ligadas, + pad bajito de fondo
        std::vector<Ev> bass;
        const int roots[4] = { 38, 34, 31, 33 };
        for (int b = 0; b < (int) bars; ++b)
        {
            const int r = roots[(b / 2) % 4];
            bass.push_back ({ b * 4.0 + 0.0, r, 0.9f, 1.4 });
            bass.push_back ({ b * 4.0 + 1.5, r + 12, 0.7f, 0.9 });       // se solapa: glide hacia arriba
            bass.push_back ({ b * 4.0 + 2.5, r + (b % 2 ? 7 : 10), 0.8f, 1.3 });
        }
        renderPart (L, R, presetByName ("Nube Grave"), bass, 1.0f, beats);
        std::vector<Ev> pad;
        for (int b = 4; b < (int) bars; b += 2)
            for (int k = 0; k < 4; ++k) pad.push_back ({ b * 4.0 + 0.02 * k, chords[(b / 2) % 4][k] + 12, 0.4f, 7.6 });
        if (! getenv ("NOPAD")) renderPart (L, R, presetByName ("Niebla"), pad, 0.25f, beats);
    }
    else {

    // 1) Niebla: acordes largos Dm9 -> Bbmaj7 -> Gm9 -> A7sus (2 compases cada uno), entra desde el compás 1
    std::vector<Ev> pad;
    for (int b = 0; b < (int) bars; b += 2)
        for (int k = 0; k < 4; ++k) pad.push_back ({ b * 4.0 + 0.02 * k, chords[(b / 2) % 4][k], 0.55f, 7.6 });
    renderPart (L, R, presetByName ("Niebla"), pad, 0.55f, beats);

    // 2) Polvo estelar: notas sueltas agudas, desde el compás 4
    std::vector<Ev> dust;
    for (int b = 4; b < (int) bars; b += 4) dust.push_back ({ b * 4.0, 74 + (b % 8 == 0 ? 0 : 3), 0.7f, 12 });
    renderPart (L, R, presetByName ("Polvo"), dust, 0.6f, beats);

    // 3) Acorde dub en contratiempo, desde el compás 8
    std::vector<Ev> stab;
    for (int b = 8; b < (int) bars; ++b)
    {
        const int* c = chords[(b / 2) % 4];
        for (int k = 0; k < 3; ++k) stab.push_back ({ b * 4.0 + 1.5, c[k + 1] + 12 - 12, 0.75f, 0.2 });
        if (b % 2 == 1) for (int k = 0; k < 3; ++k) stab.push_back ({ b * 4.0 + 3.75, c[k + 1], 0.55f, 0.15 });
    }
    renderPart (L, R, presetByName ("Acorde Dub"), stab, 0.7f, beats);

    // 4) Bajo sub mono, desde el compás 8
    std::vector<Ev> bass;
    const int roots[4] = { 38, 34, 31, 33 };
    for (int b = 8; b < (int) bars; ++b)
    {
        const int r = roots[(b / 2) % 4];
        bass.push_back ({ b * 4.0 + 0.0, r, 0.95f, 0.6 });
        bass.push_back ({ b * 4.0 + 1.75, r, 0.7f, 0.3 });
        bass.push_back ({ b * 4.0 + 2.5, r + (b % 2 ? 7 : 12), 0.8f, 0.8 });
    }
    renderPart (L, R, presetByName ("Sub Ritual"), bass, 0.9f, beats);
    }

    // Bombo de referencia (NO es parte de BRUMA, solo para dar contexto), compás 12-22
    const double spb = 60.0 / BPM * SR;
    for (int b = (bassDemo || v2Demo) ? 8 : 12; b < 22; ++b)
        for (int q = 0; q < 4; ++q)
        {
            const int st = (int) ((b * 4 + q) * spb);
            double ph = 0;
            for (int i = 0; i < (int) (0.6 * SR) && st + i < total; ++i)
            {
                const float t = i / SR;
                const float f = 45.0f + 110.0f * std::exp (-t * 38.0f);
                ph += f / SR;
                const float s = std::sin (kTwoPi * (float) ph) * std::exp (-t * 9.0f) * std::min (1.0f, t * 2000.0f) * 0.42f * (getenv ("NOKICK") ? 0.0f : 1.0f);
                L[st + i] += s; R[st + i] += s;
            }
        }

    // fade final + normalizar a -1 dBFS
    float peak = 0;
    for (int i = 0; i < total; ++i)
    {
        const float fade = std::min (1.0f, (total - i) / (SR * 3.0f));
        L[i] *= fade; R[i] *= fade;
        peak = std::max (peak, std::max (std::fabs (L[i]), std::fabs (R[i])));
    }
    const float g = 0.89f / std::max (peak, 1e-6f);
    for (int i = 0; i < total; ++i) { L[i] *= g; R[i] *= g; }
    printf ("peak antes de normalizar %.3f\n", peak);
    writeWav (out, L, R);
    return 0;
}
