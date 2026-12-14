// Tests funcionales de BRUMA (escala, MIDI, macros, estado). Devuelve 1 si algo falla.
// g++ -O2 -std=c++17 -I../Source tests.cpp -o tests && ./tests
#include "BrumaEngine.h"
#include <cstdio>
#include <string>
#include <set>
using namespace bruma;
static int fails = 0;
#define CHECK(c, msg) do { if (! (c)) { printf ("FALLO: %s\n", msg); ++fails; } else printf ("ok   : %s\n", msg); } while (0)

static double rms (const std::vector<float>& x, size_t a, size_t b) { double s = 0; for (size_t i = a; i < b; ++i) s += x[i] * x[i]; return std::sqrt (s / (b - a)); }

int main()
{
    // ---- 1. cuantizador: todas las escalas, todas las notas ----
    {
        bool okAll = true;
        for (int mode = 0; mode < kNumScales; ++mode)
            for (int root = 0; root < 12; ++root)
            {
                std::set<int> pcs; for (int i = 0; i < kScaleLen[mode]; ++i) pcs.insert ((kScaleSteps[mode][i] + root) % 12);
                for (int n = 0; n < 128; ++n)
                {
                    const int qn = (int) quantizeToScale ((float) n, root, mode);
                    if (! pcs.count (((qn % 12) + 12) % 12)) okAll = false;               // cae en la escala
                    if (std::abs (qn - n) > 2) okAll = false;                             // nunca más de 2 semitonos
                    if (pcs.count (n % 12) && qn != n) okAll = false;                     // las notas de la escala no se mueven
                }
            }
        CHECK (okAll, "cuantizador: 12 escalas x 12 tónicas x 128 notas caen en la escala, sin saltos > 2 st");
        CHECK ((int) quantizeToScale (61, 0, 1) == 60, "Do jónico: Do# -> Do (empate hacia abajo)");
        CHECK ((int) quantizeToScale (66, 0, 4) == 66, "Do lidio: Fa# se queda (4.ª aumentada)");
        CHECK ((int) quantizeToScale (66, 0, 1) == 65, "Do jónico: Fa# -> Fa");
        CHECK ((int) quantizeToScale (71, 2, 2) == 71 && (int) quantizeToScale (70, 2, 2) == 69, "Re dórico: Si (6.ª mayor) se queda; La# -> La (empate hacia abajo)");
        CHECK ((int) quantizeToScale (63, 4, 3) == 64 || (int) quantizeToScale (63, 4, 3) == 62, "Mi frigio: Re# -> Mi o Re");
        CHECK ((int) quantizeToScale (65, 11, 7) == 65, "Si locrio: Fa (5.ª disminuida) se queda");
        // acordes por terceras del modo
        const int c1 = (int) scaleDegreeFrom (57, 2, 9, 6), c2 = (int) scaleDegreeFrom (57, 4, 9, 6), c3 = (int) scaleDegreeFrom (57, 6, 9, 6);
        CHECK (c1 == 60 && c2 == 64 && c3 == 67, "La eólico desde La: 3.ª menor, 5.ª, 7.ª menor (Do, Mi, Sol)");
        CHECK ((int) scaleDegreeFrom (62, 2, 0, 4) == 66, "Do lidio desde Re: la 3.ª es Fa# (4.ª aumentada del lidio)");
        CHECK ((int) scaleDegreeFrom (71, 1, 0, 1) == 72, "grado siguiente cruza de octava (Si -> Do)");
        CHECK ((int) scaleDegreeFrom (60, -1, 0, 1) == 59, "grado anterior cruza de octava (Do -> Si)");
    }

    const float SR = 48000;
    auto mkEngine = [&] (Params p) { Engine e; e.setRunSeed (7); e.prepare (SR); e.p = p; return e; };

    // ---- 2. Ajustar MIDI: Do# en Do jónico suena como Do ----
    {
        Params p; p.texture = 0; p.echo = p.haze = 0; p.drift = 0; p.sustain = 1; p.tone = 0.9f; p.fold = 0; p.sub = 0; p.width = 0;
        p.scaleMode = 1; p.scaleRoot = 0; p.snapMidi = 1;
        auto pitchOf = [&] (int note, Params pp) {
            Engine e = mkEngine (pp); std::vector<float> L (SR * 2), R (SR * 2);
            e.noteOn (note, 0.8f); e.process (L.data(), R.data(), (int) L.size());
            int zc = 0; for (size_t i = SR + 1; i < L.size(); ++i) if (L[i - 1] < 0 && L[i] >= 0) ++zc;
            return (double) zc; };
        const double a = pitchOf (61, p), b = pitchOf (60, p);
        CHECK (std::fabs (a - b) <= 1, "Ajustar MIDI: Do# suena igual que Do en Do jónico");
        Params p2 = p; p2.snapMidi = 0;
        CHECK (std::fabs (pitchOf (61, p2) - b) > 5, "sin Ajustar MIDI: Do# suena como Do#");
    }

    // ---- 3. Cuantizar la modulación: S&H -> Afinación produce solo notas de la escala ----
    {
        Params p; p.texture = 0; p.echo = p.haze = p.grains = 0; p.drift = 0; p.sustain = 1; p.mono = 1;
        p.scaleMode = 8; p.scaleRoot = 9; p.quantMod = 1;              // La pentatónica menor
        p.shDiv = 0; p.shSlew = 0; p.glide = 0; p.fold = 0; p.sub = 0; p.thick = 0; p.punch = 0; p.tone = 0.9f; p.width = 0; p.slot (0, srcSH, dstPitch, 0.5f);
        Engine e = mkEngine (p); e.setTempo (120);
        std::vector<float> L (256), R (256); e.noteOn (57, 0.8f);
        // espiamos la afinación a través de la frecuencia de la voz 0 no es público: medimos cruces por cero por ventanas
        std::vector<float> all;
        for (int b = 0; b < (int) (SR * 4 / 256); ++b) { e.process (L.data(), R.data(), 256); all.insert (all.end(), L.begin(), L.end()); }
        // ventanas de 1/16 a 120 bpm = 0.125 s; frecuencia por cruces por cero en la mitad central
        const std::set<int> pcs = { 9, 0, 2, 4, 7 };
        int bad = 0, total = 0; const int win = (int) (SR * 0.125);
        for (int w = 4; w < (int) (all.size() / win) - 1; ++w)
        {
            const int a = w * win + win / 4, b = w * win + 3 * win / 4; int zc = 0; double first = -1, last = 0;
            for (int i = a + 1; i < b; ++i) if (all[i - 1] < 0 && all[i] >= 0) { const double t = i - all[i] / (all[i] - all[i - 1]); if (first < 0) first = t; last = t; ++zc; }
            if (zc < 3) continue;
            const double f = (zc - 1) * SR / (last - first);
            const int n = (int) std::lround (69 + 12 * std::log2 (f / 440.0));
            ++total; if (! pcs.count (((n % 12) + 12) % 12)) ++bad;
        }
        char msg[128]; snprintf (msg, sizeof msg, "S&H -> Afinación cuantizado a La pentatónica menor (%d/%d pasos en escala)", total - bad, total);
        CHECK (bad == 0 && total > 10, msg);
    }

    // ---- 4. Macros en el centro = exactamente el preset ----
    {
        for (auto& pr : factoryPresets())
        {
            Params a = pr.p, b = pr.p; b.mCharacter = b.mMotion = b.mSpace = b.mTexture = 0.5f;
            Engine e1 = mkEngine (a), e2 = mkEngine (b);
            std::vector<float> L1 (SR), R1 (SR), L2 (SR), R2 (SR);
            e1.noteOn (45, 0.8f); e2.noteOn (45, 0.8f);
            e1.process (L1.data(), R1.data(), (int) SR); e2.process (L2.data(), R2.data(), (int) SR);
            bool same = true; for (int i = 0; i < SR; ++i) if (L1[i] != L2[i]) { same = false; break; }
            if (! same) { printf ("FALLO: macros neutras cambian %s\n", pr.name); ++fails; }
        }
        printf ("ok   : macros al 50 %% no cambian ningún preset (comprobados %zu)\n", factoryPresets().size());
        Params p = factoryPresets()[1].p; Params pm = p; pm.mSpace = 1.0f;   // Sub Ritual: casi seco
        Engine e1 = mkEngine (p), e2 = mkEngine (pm);
        std::vector<float> L1 (SR * 3), R1 (SR * 3), L2 (SR * 3), R2 (SR * 3);
        e1.noteOn (50, 0.8f); e2.noteOn (50, 0.8f);
        e1.process (L1.data(), R1.data(), 24000); e2.process (L2.data(), R2.data(), 24000);
        e1.noteOff (50); e2.noteOff (50);
        e1.process (L1.data() + 24000, R1.data() + 24000, (int) L1.size() - 24000); e2.process (L2.data() + 24000, R2.data() + 24000, (int) L2.size() - 24000);
        CHECK (rms (L2, SR * 2, SR * 3) > 1.5 * rms (L1, SR * 2, SR * 3), "macro ESPACIO al máximo alarga la cola");
    }

    // ---- 5. Pedal de sustain y pitch bend ----
    {
        Params p; p.texture = 0; p.echo = p.haze = p.grains = 0; p.sustain = 1; p.decay = 0.3f;
        Engine e = mkEngine (p); std::vector<float> L (SR), R (SR);
        e.setSustain (true); e.noteOn (50, 0.8f); e.process (L.data(), R.data(), 4800); e.noteOff (50);
        e.process (L.data(), R.data(), (int) SR);
        const double held = rms (L, SR / 2, SR);
        e.setSustain (false); e.process (L.data(), R.data(), (int) SR);
        const double released = rms (L, SR / 2, SR);
        CHECK (held > 0.01 && released < held * 0.05, "pedal de sustain: mantiene la nota y la suelta al levantarlo");

        Params pb = p; pb.drift = 0; pb.fold = 0; pb.sub = 0; pb.tone = 0.9f; pb.width = 0;
        auto zc = [&] (float bend) { Engine e2 = mkEngine (pb); e2.setPitchBend (bend); std::vector<float> l (SR), r (SR);
            e2.noteOn (57, 0.8f); e2.process (l.data(), r.data(), (int) SR); int z = 0; for (int i = SR / 2 + 1; i < SR; ++i) if (l[i - 1] < 0 && l[i] >= 0) ++z; return z; };
        const double ratio = (double) zc (1.0f) / zc (0.0f);
        CHECK (std::fabs (ratio - std::pow (2.0, 2.0 / 12.0)) < 0.02, "pitch bend al máximo = +2 semitonos");
    }

    // ---- 6. Polvo en escala: resonadores = acorde del modo ----
    {
        Params p; p.texture = 1; p.dust = 0.6f; p.ring = 0.95f; p.fold = 0; p.sub = 0; p.echo = p.haze = p.grains = 0;
        p.sustain = 1; p.tone = 1; p.drift = 0; p.inharm = 0; p.scaleMode = 6; p.scaleRoot = 9; p.dustScale = 1;   // La eólico
        Engine e = mkEngine (p); std::vector<float> L (SR * 3), R (SR * 3);
        e.noteOn (57, 0.8f); e.process (L.data(), R.data(), (int) L.size());
        std::vector<float> M (L.size()); for (size_t i = 0; i < L.size(); ++i) M[i] = L[i] + R[i];
        // energía en Do5 (3.ª menor sobre La4 doble) frente a Do#5 (3.ª mayor)
        auto band = [&] (float f) { SVF s; s.set (f, 60, SR); double acc = 0; for (size_t i = SR; i < M.size(); ++i) { const float y = s.bandNorm (M[i]); acc += y * y; } return acc; };
        const float base = 220.0f * 2.0f;   // La3 (nota 57) * 2 = base de los resonadores
        CHECK (band (base * std::pow (2.0f, 3 / 12.0f)) > 4 * band (base * std::pow (2.0f, 4 / 12.0f)), "Polvo en escala (La eólico): suena la 3.ª menor, no la mayor");
    }

    printf ("\n%s (%d fallos)\n", fails ? "HAY FALLOS" : "TODO OK", fails);
    return fails ? 1 : 0;
}
