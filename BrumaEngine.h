// =============================================================================
//  BRUMA v3  -  motor "eurorack" para texturas y bajos de ambient / dub techno
//  Header-only, sin dependencias. Lo usan los plugins JUCE (sinte y FX) y las herramientas offline.
//
//   VOZ (x6, cada una con sus tolerancias de componente fijas)
//   [OSC seno + pliegue + sub  ──TZ-FM──> CAPAS PD]  (sobremuestreo x2, sat. op-amp asimétrica)
//        │                                                 │
//        ├── [POLVO: impulsos + aire -> 4 resonadores] ────┤
//        │                                                 v
//        └── TORSIÓN (formante paralelo) ──> [LADDER 4 polos + VCA vactrol] <── X-MOD (audio)
//
//   MOD: DERIVA · PULSO · S&H · DISPARO (prob + lógica) · FUNCIÓN · ENV · VEL · RUEDA · ENTRADA · ALEATORIO
//        -> MATRIZ de 8 slots
//
//   BUS: GRANOS (HP) -> ECO dub (HP) -> BRUMA FDN (HP) -> RESPIRO -> sub mono -> DRIVE -> EDAD -> OUT
// =============================================================================
#pragma once
#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <vector>

namespace bruma {

constexpr float kPi = 3.14159265358979f;
constexpr float kTwoPi = 6.28318530717959f;

inline float clampf (float x, float a, float b) { return std::min (std::max (x, a), b); }
inline float mtof (float n) { return 440.0f * std::pow (2.0f, (n - 69.0f) / 12.0f); }
inline float fastTanh (float x)
{
    x = clampf (x, -3.0f, 3.0f);
    const float x2 = x * x;
    return x * (27.0f + x2) / (27.0f + 9.0f * x2);
}
// floor sin llamada a libm (en x86-64 genérico std::floor es una función; aquí, dos instrucciones)
inline float fastFloor (float x) { const int i = (int) x; return (float) (x < (float) i ? i - 1 : i); }
inline double fastFloorD (double x) { const long long i = (long long) x; return (double) (x < (double) i ? i - 1 : i); }
// tan(x) para 0 <= x <= 1.35 (Padé 3/2): error < 0.1 % hasta 10 kHz, < 2 % cerca de 20 kHz (a 48 kHz)
inline float fastTan (float x) { const float x2 = x * x; return x * (15.0f - x2) / (15.0f - 6.0f * x2); }

// 2^x rápido (error < 0.01 %): parte entera por exponente IEEE + polinomio en la fracción
inline float fastExp2 (float x)
{
    x = clampf (x, -30.0f, 30.0f);
    const float fl = fastFloor (x), f = x - fl;
    const float poly = 1.0f + f * (0.6931472f + f * (0.2402265f + f * (0.0555041f + f * (0.0096181f + f * 0.0013334f))));
    union { float f; int32_t i; } u; u.i = ((int32_t) fl + 127) << 23;
    return poly * u.f;
}

// sin(2*pi*ph) para cualquier fase, polinomio de orden 9 (error < 2e-6): mucho más rápido que std::sin
inline float sin2pi01 (float ph)    // ph ya en [0,1)
{
    float x = ph < 0.5f ? ph : ph - 1.0f;
    if (x > 0.25f) x = 0.5f - x; else if (x < -0.25f) x = -0.5f - x;
    const float t = kTwoPi * x, t2 = t * t;
    return t * (1.0f + t2 * (-1.0f / 6.0f + t2 * (1.0f / 120.0f + t2 * (-1.0f / 5040.0f + t2 * (1.0f / 362880.0f)))));
}
inline float sin2pi (float ph)
{
    ph -= fastFloor (ph);
    float x = ph < 0.5f ? ph : ph - 1.0f;
    if (x > 0.25f) x = 0.5f - x; else if (x < -0.25f) x = -0.5f - x;
    const float t = kTwoPi * x, t2 = t * t;
    return t * (1.0f + t2 * (-1.0f / 6.0f + t2 * (1.0f / 120.0f + t2 * (-1.0f / 5040.0f + t2 * (1.0f / 362880.0f)))));
}
// Saturación tipo op-amp: asimétrica (armónicos pares), ganancia unidad en señal pequeña
inline float opamp (float x, float d) { return fastTanh (d * (x + 0.12f * x * x)) / d; }

// ---------------------------------------------------------------------------
struct Rng
{
    uint32_t s = 0x9E3779B9u;
    void seed (uint32_t v) { s = v ? v : 0x1234567u; }
    inline uint32_t next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
    inline float uni() { return (next() >> 8) * (1.0f / 16777216.0f); }
    inline float bi() { return uni() * 2.0f - 1.0f; }
};

struct OnePole
{
    float z = 0.0f, a = 1.0f;
    void setHz (float hz, float sr) { a = 1.0f - std::exp (-kTwoPi * hz / sr); }
    inline float lp (float x) { z += a * (x - z); return z; }
    inline float hp (float x) { return x - lp (x); }
    void reset() { z = 0.0f; }
};

// Paso alto de 2 polos (dos one-pole en cascada): limpia graves de envíos y del canal lateral
struct HP2
{
    OnePole a, b;
    void setHz (float hz, float sr) { a.setHz (hz, sr); b.setHz (hz, sr); }
    inline float process (float x) { return b.hp (a.hp (x)); }
    void reset() { a.reset(); b.reset(); }
};

// Filtro de estado variable TPT
struct SVF
{
    float a1 = 0, a2 = 0, a3 = 0, k = 1, ic1 = 0, ic2 = 0;
    void set (float hz, float q, float sr)
    {
        hz = clampf (hz, 8.0f, sr * 0.45f);
        const float g = std::tan (kPi * hz / sr);
        k = 1.0f / std::max (q, 0.05f);
        a1 = 1.0f / (1.0f + g * (g + k)); a2 = g * a1; a3 = g * a2;
    }
    inline void tick (float x, float& lp, float& bp)
    {
        const float v3 = x - ic2;
        const float v1 = a1 * ic1 + a2 * v3;
        const float v2 = ic2 + a2 * ic1 + a3 * v3;
        ic1 = 2.0f * v1 - ic1; ic2 = 2.0f * v2 - ic2;
        lp = v2; bp = v1;
    }
    inline float lowpass (float x) { float l, b; tick (x, l, b); return l; }
    inline float bandNorm (float x) { float l, b; tick (x, l, b); return b * k; }
    void reset() { ic1 = ic2 = 0.0f; }
};

// Ladder de 4 polos ZDF con saturación en la realimentación.
// Al subir la resonancia pierde graves (compensación parcial) y autooscila a partir de ~0.95.
struct Ladder
{
    float s[4] = { 0, 0, 0, 0 }, g = 0.1f, G = 0.09f, k = 0.0f;
    float b = 0.9f, G2 = 0, G3 = 0, den = 1;          // precalculados en setG
    inline void setG (float gg)
    {
        g = gg; b = 1.0f / (1.0f + g); G = g * b; G2 = G * G; G3 = G2 * G;
        den = 1.0f / (1.0f + k * G3 * G);
    }
    void set (float hz, float reso, float sr)
    {
        k = 4.25f * reso * std::sqrt (reso);
        setG (std::tan (kPi * clampf (hz, 10.0f, sr * 0.45f) / sr));
    }
    inline float process (float x)
    {
        const float S = b * (G3 * s[0] + G2 * s[1] + G * s[2] + s[3]);
        float u = (x * (1.0f + 0.45f * k) - k * S) * den;
        u = fastTanh (u * 0.5f) * 2.0f;          // headroom: satura solo con resonancia alta o señal fuerte
        for (int i = 0; i < 4; ++i)
        {
            const float v = (u - s[i]) * G;
            const float y = v + s[i];
            s[i] = y + v;
            u = y;
        }
        return u;
    }
    void reset() { s[0] = s[1] = s[2] = s[3] = 0.0f; }
};

// Diezmador halfband FIR de 31 coeficientes (-57 dB en banda eliminada): 2x -> 1x
struct HalfbandDecim
{
    static constexpr int N = 32;                       // buffer circular duplicado: lectura contigua sin copias
    float x[2 * N] = {}; int pos = 0;
    inline void push (float v) { pos = (pos + N - 1) & (N - 1); x[pos] = x[pos + N] = v; }
    inline float process (float a, float b)
    {
        push (a); push (b);
        const float* w = x + pos;                       // w[0] = más reciente
        static const float h[8] = { -0.002104278f, 0.004646578f, -0.009421939f, 0.017204932f,
                                    -0.029778452f, 0.051521795f, -0.098416379f, 0.315678757f };
        float y = 0.5f * w[15];
        for (int j = 0; j < 8; ++j) y += h[j] * (w[2 * j] + w[30 - 2 * j]);
        return y;
    }
    void reset() { std::memset (x, 0, sizeof (x)); pos = 0; }
};

// Random walk suavizado (tipo "Wogglebug")
struct SmoothRandom
{
    Rng rng; float cur = 0, target = 0, coef = 0.01f; int counter = 0, period = 100;
    void setRate (float hz, float tickRate)
    {
        period = std::max (1, (int) (tickRate / std::max (hz, 0.001f)));
        coef = 1.0f - std::exp (-kTwoPi * hz * 0.6f / tickRate);
    }
    inline float tick()
    {
        if (--counter <= 0) { counter = period; target = rng.bi(); }
        cur += coef * (target - cur);
        return cur;
    }
};

// ---------------------------------------------------------------------------
//  Parámetros
// ---------------------------------------------------------------------------
constexpr int kSlots = 8;

enum ModSrc { srcNone = 0, srcDrift, srcPulse, srcSH, srcFunc, srcTrig, srcEnv, srcVel, srcWheel, srcInput, srcRandom, srcPressure, kNumSrc };
enum ModDst { dstNone = 0, dstPitch, dstFold, dstThick, dstFM, dstXMod, dstTwist, dstTone, dstReso, dstTexture,
              dstDust, dstPan, dstVolume, dstGrains, dstEcho, kNumDst };

static const char* const kModSrcNames[] = { "-", "Deriva", "Pulso", "S&H", "Función", "Disparo", "Envolvente",
                                            "Velocidad", "Rueda", "Entrada", "Aleatorio", "Presión" };
static const char* const kModDstNames[] = { "-", "Afinación", "Pliegue", "Grosor", "FM", "X-Mod", "Torsión", "Tono",
                                            "Reso", "Textura", "Polvo", "Pan", "Volumen", "Granos", "Eco" };
static const bool kSrcBipolar[] = { false, true, true, true, false, false, false, false, false, false, true, false };
static const char* const kTrigLogicNames[] = { "Solo", "AND pulso", "OR pulso", "NOT pulso" };
constexpr int kNumTrigLogic = 4;

struct Params
{
    // OSC
    float mono = 0, glide = 0.25f, punch = 0.15f, fold = 0.2f, sub = 0.4f;
    float thick = 0.0f, twist = 0.0f, fm = 0.0f, xmod = 0.0f;
    // POLVO
    float texture = 0.35f, dust = 0.45f, ring = 0.6f, inharm = 0.25f, air = 0.15f;
    // LPG (vactrol + ladder)
    float attack = 0.08f, decay = 0.45f, sustain = 0.5f, tone = 0.45f, reso = 0.12f;
    // DERIVA / PULSO
    float drift = 0.3f, width = 0.6f, pulse = 0.0f; int pulseDiv = 3;
    // ECO dub
    float echo = 0.3f; int echoDiv = 2; float dub = 0.55f, murk = 0.45f;
    // BRUMA
    float haze = 0.35f, space = 0.6f, breath = 0.3f;
    // SALIDA
    float drive = 0.2f, output = 0.8333f, age = 0.08f;
    // GRANOS
    float grains = 0.0f, grainSize = 0.45f, spray = 0.4f;
    // MOD: S&H, DISPARO, FUNCIÓN
    int shDiv = 3; float shSlew = 0.25f;
    int trigDiv = 0; float trigProb = 0.0f; int trigLogic = 0;
    float fRise = 0.05f, fFall = 0.35f;
    // MATRIZ
    int mSrc[kSlots] = {}; int mDst[kSlots] = {}; float mAmt[kSlots] = {};
    // ENTRADA (BRUMA FX)
    float root = 0.389f, dry = 0.0f;
    // ESCALA (cuantizador)
    int scaleRoot = 0, scaleMode = 0;                    // tónica (0 = Do) y modo (0 = cromático)
    float snapMidi = 0.0f, quantMod = 1.0f, dustScale = 0.0f;   // interruptores 0/1
    // MACROS (0.5 = neutro: el preset suena tal cual)
    float mCharacter = 0.5f, mMotion = 0.5f, mSpace = 0.5f, mTexture = 0.5f;

    void slot (int i, int src, int dst, float amt) { mSrc[i] = src; mDst[i] = dst; mAmt[i] = amt; }
};

static const char* const kPulseDivNames[] = { "1/16", "1/8", "1/8 .", "1/4", "1/2", "1 comp", "2 comp", "4 comp" };
static const float kPulseDivBeats[] = { 0.25f, 0.5f, 0.75f, 1.0f, 2.0f, 4.0f, 8.0f, 16.0f };
constexpr int kNumPulseDivs = 8;
inline int rootNote (float r) { return 24 + (int) std::lround (clampf (r, 0.0f, 1.0f) * 36.0f); }

static const char* const kEchoDivNames[] = { "1/16", "1/8", "1/8 .", "1/4", "1/4 .", "1/2", "1/8 T" };
static const float kEchoDivBeats[] = { 0.25f, 0.5f, 0.75f, 1.0f, 1.5f, 2.0f, 1.0f / 3.0f };
constexpr int kNumEchoDivs = 7;

// ---- ESCALA: cuantizador ----
static const char* const kScaleNames[] = { "Cromático", "Jónico (mayor)", "Dórico", "Frigio", "Lidio", "Mixolidio",
                                           "Eólico (menor)", "Locrio", "Pentatónica menor", "Pentatónica mayor",
                                           "Menor armónica", "Frigio dominante" };
constexpr int kNumScales = 12;
static const int kScaleLen[kNumScales] = { 12, 7, 7, 7, 7, 7, 7, 7, 5, 5, 7, 7 };
static const int kScaleSteps[kNumScales][12] = {
    { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11 },
    { 0, 2, 4, 5, 7, 9, 11 }, { 0, 2, 3, 5, 7, 9, 10 }, { 0, 1, 3, 5, 7, 8, 10 }, { 0, 2, 4, 6, 7, 9, 11 },
    { 0, 2, 4, 5, 7, 9, 10 }, { 0, 2, 3, 5, 7, 8, 10 }, { 0, 1, 3, 5, 6, 8, 10 },
    { 0, 3, 5, 7, 10 }, { 0, 2, 4, 7, 9 }, { 0, 2, 3, 5, 7, 8, 11 }, { 0, 1, 4, 5, 7, 8, 10 } };
static const char* const kNoteNames[] = { "Do", "Do#", "Re", "Re#", "Mi", "Fa", "Fa#", "Sol", "Sol#", "La", "La#", "Si" };

// Nota (continua, en semitonos MIDI) -> nota de la escala más cercana. Empates hacia abajo.
inline float quantizeToScale (float n, int root, int mode)
{
    mode = std::max (0, std::min (kNumScales - 1, mode));
    const float rel = n - (float) root;
    const float oct = fastFloor (rel / 12.0f);
    const float pc = rel - oct * 12.0f;                  // 0..12
    float best = 0, bestD = 1e9f;
    const int len = kScaleLen[mode];
    for (int i = 0; i <= len; ++i)
    {
        const float st = i < len ? (float) kScaleSteps[mode][i] : 12.0f;
        const float d = std::fabs (pc - st);
        if (d < bestD - 1e-4f) { bestD = d; best = st; }
    }
    return (float) root + oct * 12.0f + best;
}
// Grado k (puede ser negativo o > len) de la escala, relativo a la nota de escala n0 -> nota MIDI
inline float scaleDegreeFrom (float n0, int k, int root, int mode)
{
    mode = std::max (0, std::min (kNumScales - 1, mode));
    const int len = kScaleLen[mode];
    const float q = quantizeToScale (n0, root, mode);
    const float rel = q - (float) root;
    const int oct = (int) fastFloor (rel / 12.0f);
    const int pc = (int) std::lround (rel - (float) oct * 12.0f) % 12;
    int idx = 0; for (int i = 0; i < len; ++i) if (kScaleSteps[mode][i] == pc) idx = i;
    int t = idx + k, o = oct;
    while (t >= len) { t -= len; ++o; }
    while (t < 0) { t += len; --o; }
    return (float) root + (float) o * 12.0f + (float) kScaleSteps[mode][t];
}

inline float divBeats (int i) { return kPulseDivBeats[std::max (0, std::min (kNumPulseDivs - 1, i))]; }

// ---------------------------------------------------------------------------
//  Presets de fábrica
// ---------------------------------------------------------------------------
struct Preset { const char* name; Params p; };

// Categoría de cada preset (para el menú). Lo que no está en la tabla va a "Varios".
inline const char* presetCategory (const char* name)
{
    struct E { const char* prefix; const char* cat; };
    static const E table[] = {
        { "Init", "Inicio" },
        { "Sub Ritual", "Bajos" }, { "Houston Haze", "Bajos" }, { "Nube Grave", "Bajos" }, { "Bajo Ola", "Bajos" },
        { "Ola Larga", "Bajos" }, { "Sub Vactrol", "Bajos" },
        { "Sin Bombo", "Ritmo y stabs" }, { "Acorde Dub", "Ritmo y stabs" }, { "Cinta Rota", "Ritmo y stabs" },
        { "Euforia Contenida", "Ritmo y stabs" },
        { "Niebla", "Pads" }, { "Marea", "Pads" }, { "Catedral de Granos", "Pads" }, { "Bruma de Houston", "Pads" },
        { "Polvo Estelar", "Texturas" }, { "Campana Hundida", "Texturas" }, { "Polvo de Club", "Texturas" },
        { "Lluvia S&H", "Texturas" }, { "Metal Lento", "Texturas" },
        { "Limpio", "Básicos" }, { "Camara Resonante", "Resonancia" }, { "Campanas en la Niebla", "Resonancia" },
        { "Nube Granular", "Nubes" }, { "Sub a Nube", "Nubes" },
        { "Dub Throw", "Dub" }, { "Disparo Dub", "Dub" }, { "Bajo Retorcido", "Dub" } };
    for (auto& e : table) if (std::strncmp (name, e.prefix, std::strlen (e.prefix)) == 0) return e.cat;
    return "Varios";
}

inline std::vector<Preset> factoryPresets()
{
    std::vector<Preset> v;
    auto mk = [] (auto fn) { Params p; fn (p); return p; };

    v.push_back ({ "Init", Params{} });

    v.push_back ({ "Sub Ritual (bajo)", mk ([] (Params& p) {
        p.mono = 1; p.glide = 0.3f; p.punch = 0.35f; p.fold = 0.12f; p.sub = 0.8f;
        p.texture = 0.08f; p.dust = 0.2f; p.ring = 0.5f; p.air = 0.0f;
        p.attack = 0.02f; p.decay = 0.38f; p.sustain = 0.55f; p.tone = 0.32f;
        p.drift = 0.2f; p.width = 0.15f; p.echo = 0.06f; p.echoDiv = 2; p.dub = 0.3f; p.murk = 0.8f;
        p.haze = 0.06f; p.space = 0.35f; p.breath = 0.0f; p.drive = 0.35f; }) });

    v.push_back ({ "Acorde Dub (stab)", mk ([] (Params& p) {
        p.punch = 0.0f; p.fold = 0.28f; p.sub = 0.1f; p.texture = 0.25f; p.dust = 0.55f;
        p.ring = 0.55f; p.inharm = 0.08f; p.air = 0.12f;
        p.attack = 0.0f; p.decay = 0.33f; p.sustain = 0.0f; p.tone = 0.52f;
        p.drift = 0.35f; p.width = 0.75f; p.echo = 0.55f; p.echoDiv = 2; p.dub = 0.72f; p.murk = 0.55f;
        p.haze = 0.4f; p.space = 0.62f; p.breath = 0.45f; p.drive = 0.2f; }) });

    v.push_back ({ "Niebla (pad)", mk ([] (Params& p) {
        p.fold = 0.15f; p.sub = 0.2f; p.texture = 0.65f; p.dust = 0.7f; p.ring = 0.78f;
        p.inharm = 0.15f; p.air = 0.35f; p.attack = 0.62f; p.decay = 0.7f; p.sustain = 0.85f;
        p.tone = 0.5f; p.drift = 0.6f; p.width = 0.95f; p.echo = 0.25f; p.echoDiv = 4;
        p.dub = 0.5f; p.murk = 0.6f; p.haze = 0.75f; p.space = 0.85f; p.breath = 0.2f; p.drive = 0.1f; }) });

    v.push_back ({ "Polvo Estelar (textura)", mk ([] (Params& p) {
        p.fold = 0.0f; p.sub = 0.0f; p.texture = 1.0f; p.dust = 0.38f; p.ring = 0.9f;
        p.inharm = 0.7f; p.air = 0.05f; p.attack = 0.3f; p.decay = 0.75f; p.sustain = 0.9f;
        p.tone = 0.8f; p.drift = 0.7f; p.width = 1.0f; p.echo = 0.45f; p.echoDiv = 6;
        p.dub = 0.6f; p.murk = 0.35f; p.haze = 0.6f; p.space = 0.8f; p.breath = 0.0f; p.drive = 0.05f; }) });

    v.push_back ({ "Cinta Rota (eco)", mk ([] (Params& p) {
        p.punch = 0.1f; p.fold = 0.45f; p.sub = 0.2f; p.texture = 0.3f; p.dust = 0.5f;
        p.attack = 0.0f; p.decay = 0.25f; p.sustain = 0.0f; p.tone = 0.6f; p.drift = 0.8f;
        p.echo = 0.7f; p.echoDiv = 4; p.dub = 0.9f; p.murk = 0.7f; p.haze = 0.3f; p.space = 0.5f;
        p.breath = 0.6f; p.drive = 0.45f; }) });

    v.push_back ({ "Houston Haze (bajo lento)", mk ([] (Params& p) {
        p.mono = 1; p.glide = 0.55f; p.punch = 0.05f; p.fold = 0.3f; p.sub = 0.9f;
        p.texture = 0.15f; p.dust = 0.3f; p.air = 0.08f; p.attack = 0.15f; p.decay = 0.55f;
        p.sustain = 0.8f; p.tone = 0.28f; p.drift = 0.45f; p.width = 0.3f; p.echo = 0.15f;
        p.echoDiv = 3; p.dub = 0.45f; p.murk = 0.85f; p.haze = 0.25f; p.space = 0.7f;
        p.breath = 0.2f; p.drive = 0.5f; }) });

    v.push_back ({ "Nube Grave (bajo gordo)", mk ([] (Params& p) {
        p.mono = 1; p.glide = 0.35f; p.punch = 0.1f; p.fold = 0.12f; p.sub = 0.92f;
        p.thick = 0.5f; p.twist = 0.45f;
        p.texture = 0.0f; p.dust = 0.0f; p.air = 0.0f;
        p.attack = 0.2f; p.decay = 0.5f; p.sustain = 0.8f; p.tone = 0.27f;
        p.drift = 0.45f; p.width = 0.55f; p.echo = 0.5f; p.echoDiv = 2; p.dub = 0.72f; p.murk = 0.85f;
        p.haze = 0.3f; p.space = 0.55f; p.breath = 0.55f; p.drive = 0.38f; }) });

    v.push_back ({ "Campana Hundida", mk ([] (Params& p) {
        p.fold = 0.05f; p.sub = 0.0f; p.texture = 0.85f; p.dust = 0.12f; p.ring = 0.85f;
        p.inharm = 0.95f; p.air = 0.0f; p.attack = 0.0f; p.decay = 0.6f; p.sustain = 0.2f;
        p.tone = 0.55f; p.drift = 0.25f; p.width = 0.8f; p.echo = 0.4f; p.echoDiv = 4;
        p.dub = 0.65f; p.murk = 0.5f; p.haze = 0.55f; p.space = 0.75f; p.breath = 0.15f; }) });

    v.push_back ({ "Marea (pad con pulso)", mk ([] (Params& p) {
        p.fold = 0.2f; p.sub = 0.3f; p.thick = 0.55f; p.twist = 0.5f; p.texture = 0.3f; p.dust = 0.35f;
        p.ring = 0.7f; p.air = 0.08f; p.attack = 0.5f; p.decay = 0.65f; p.sustain = 0.85f; p.tone = 0.38f;
        p.drift = 0.5f; p.width = 0.85f; p.pulse = 0.45f; p.pulseDiv = 2; p.echo = 0.35f; p.echoDiv = 2;
        p.dub = 0.6f; p.murk = 0.6f; p.haze = 0.5f; p.space = 0.75f; p.breath = 0.3f;
        p.grains = 0.35f; p.grainSize = 0.55f; p.spray = 0.45f; }) });

    v.push_back ({ "Bajo Ola (pulso 1/8.)", mk ([] (Params& p) {
        p.mono = 1; p.glide = 0.3f; p.punch = 0.1f; p.fold = 0.15f; p.sub = 0.9f; p.thick = 0.45f;
        p.twist = 0.55f; p.texture = 0.0f; p.dust = 0.0f; p.air = 0.0f; p.attack = 0.18f; p.decay = 0.5f;
        p.sustain = 0.8f; p.tone = 0.3f; p.drift = 0.35f; p.width = 0.5f; p.pulse = 0.55f; p.pulseDiv = 2;
        p.echo = 0.4f; p.echoDiv = 2; p.dub = 0.65f; p.murk = 0.85f; p.haze = 0.25f; p.space = 0.55f;
        p.breath = 0.55f; p.drive = 0.38f; }) });

    v.push_back ({ "Catedral de Granos", mk ([] (Params& p) {
        p.fold = 0.1f; p.sub = 0.15f; p.thick = 0.4f; p.twist = 0.25f; p.texture = 0.5f; p.dust = 0.3f;
        p.ring = 0.8f; p.inharm = 0.3f; p.attack = 0.55f; p.decay = 0.8f; p.sustain = 0.9f; p.tone = 0.5f;
        p.drift = 0.6f; p.width = 1.0f; p.echo = 0.2f; p.echoDiv = 4; p.haze = 0.8f; p.space = 0.92f;
        p.grains = 0.75f; p.grainSize = 0.7f; p.spray = 0.75f; p.breath = 0.0f; }) });

    // ===================== v3 =====================
    // Calibrado con el vídeo del live de K Wata: notas de sub casi puras de ~6 s que entran y se
    // apagan despacio (unos -10 dB en 5 s), mono total por debajo de 120 Hz, casi nada por encima de 500 Hz.
    v.push_back ({ "Ola Larga (ref. live)", mk ([] (Params& p) {
        p.mono = 1; p.glide = 0.2f; p.punch = 0.0f; p.fold = 0.22f; p.sub = 0.2f; p.thick = 0.9f; p.twist = 0.22f;
        p.texture = 0.0f; p.dust = 0.0f; p.air = 0.0f;
        p.attack = 0.55f; p.decay = 0.97f; p.sustain = 0.0f; p.tone = 0.34f; p.reso = 0.12f;
        p.drift = 0.25f; p.width = 0.0f; p.echo = 0.08f; p.echoDiv = 2; p.dub = 0.4f; p.murk = 0.85f;
        p.haze = 0.15f; p.space = 0.7f; p.breath = 0.3f; p.drive = 0.3f; p.age = 0.1f; }) });

    // Groove sin bombo: una sola nota sostenida; el ritmo lo crea DISPARO -> FUNCIÓN -> VCA y filtro
    v.push_back ({ "Sin Bombo (groove generativo)", mk ([] (Params& p) {
        p.mono = 1; p.glide = 0.2f; p.punch = 0.0f; p.fold = 0.2f; p.sub = 0.6f; p.thick = 0.35f; p.twist = 0.35f;
        p.texture = 0.0f; p.dust = 0.0f; p.air = 0.0f;
        p.attack = 0.1f; p.decay = 0.5f; p.sustain = 1.0f; p.tone = 0.3f; p.reso = 0.35f;
        p.drift = 0.3f; p.width = 0.4f; p.pulse = 0.15f; p.pulseDiv = 3;
        p.trigDiv = 0; p.trigProb = 0.72f; p.trigLogic = 0; p.fRise = 0.0f; p.fFall = 0.28f;
        p.shDiv = 1; p.shSlew = 0.12f;
        p.slot (0, srcFunc, dstVolume, 0.85f);
        p.slot (1, srcFunc, dstTone, 0.35f);
        p.slot (2, srcSH, dstTwist, 0.5f);
        p.slot (3, srcRandom, dstFold, 0.15f);
        p.echo = 0.35f; p.echoDiv = 2; p.dub = 0.55f; p.murk = 0.75f; p.haze = 0.2f; p.space = 0.6f;
        p.breath = 0.4f; p.drive = 0.3f; p.age = 0.08f; }) });

    v.push_back ({ "Sub Vactrol (pluck profundo)", mk ([] (Params& p) {
        p.mono = 1; p.glide = 0.1f; p.punch = 0.25f; p.fold = 0.15f; p.sub = 0.75f; p.thick = 0.3f; p.fm = 0.1f; p.xmod = 0.15f;
        p.texture = 0.0f; p.dust = 0.0f; p.air = 0.0f;
        p.attack = 0.0f; p.decay = 0.45f; p.sustain = 0.15f; p.tone = 0.35f; p.reso = 0.45f;
        p.drift = 0.25f; p.width = 0.2f; p.echo = 0.3f; p.echoDiv = 2; p.dub = 0.6f; p.murk = 0.8f;
        p.haze = 0.15f; p.space = 0.5f; p.breath = 0.5f; p.drive = 0.35f; }) });

    // Ticks dispersos en medios con cola de ~1 s (lo que se oye entre los graves en el vídeo)
    v.push_back ({ "Polvo de Club (ticks)", mk ([] (Params& p) {
        p.fold = 0.0f; p.sub = 0.0f; p.texture = 1.0f; p.dust = 0.18f; p.ring = 0.55f; p.inharm = 0.4f; p.air = 0.0f;
        p.attack = 0.2f; p.decay = 0.8f; p.sustain = 1.0f; p.tone = 0.75f; p.reso = 0.1f;
        p.drift = 0.5f; p.width = 1.0f; p.echo = 0.3f; p.echoDiv = 2; p.dub = 0.5f; p.murk = 0.5f;
        p.haze = 0.55f; p.space = 0.65f; p.breath = 0.0f; p.grains = 0.15f; p.spray = 0.5f; p.drive = 0.05f; }) });

    v.push_back ({ "Lluvia S&H (textura)", mk ([] (Params& p) {
        p.fold = 0.1f; p.sub = 0.0f; p.texture = 0.75f; p.dust = 0.35f; p.ring = 0.8f; p.inharm = 0.2f; p.air = 0.05f;
        p.attack = 0.3f; p.decay = 0.8f; p.sustain = 0.9f; p.tone = 0.55f; p.reso = 0.2f;
        p.drift = 0.4f; p.width = 1.0f; p.shDiv = 0; p.shSlew = 0.05f;
        p.slot (0, srcSH, dstPitch, 0.0834f);      // ±1 semitono en semicorcheas
        p.slot (1, srcSH, dstTone, 0.3f);
        p.slot (2, srcSH, dstPan, 0.6f);
        p.echo = 0.35f; p.echoDiv = 6; p.dub = 0.55f; p.murk = 0.5f; p.haze = 0.5f; p.space = 0.75f; }) });

    v.push_back ({ "Metal Lento (FM)", mk ([] (Params& p) {
        p.fold = 0.1f; p.sub = 0.1f; p.thick = 0.3f; p.fm = 0.45f; p.xmod = 0.2f; p.texture = 0.2f; p.dust = 0.2f;
        p.ring = 0.7f; p.inharm = 0.6f; p.attack = 0.6f; p.decay = 0.8f; p.sustain = 0.7f; p.tone = 0.5f; p.reso = 0.3f;
        p.drift = 0.5f; p.width = 0.8f; p.slot (0, srcDrift, dstFM, 0.3f); p.slot (1, srcEnv, dstTone, 0.2f);
        p.grains = 0.3f; p.grainSize = 0.6f; p.spray = 0.4f; p.echo = 0.25f; p.echoDiv = 4; p.haze = 0.5f; p.space = 0.8f; }) });

    v.push_back ({ "Bruma de Houston (pad)", mk ([] (Params& p) {
        p.fold = 0.15f; p.sub = 0.25f; p.thick = 0.6f; p.twist = 0.4f; p.texture = 0.2f; p.dust = 0.25f; p.air = 0.05f;
        p.attack = 0.65f; p.decay = 0.75f; p.sustain = 0.85f; p.tone = 0.35f; p.reso = 0.2f;
        p.drift = 0.6f; p.width = 0.9f; p.pulse = 0.2f; p.pulseDiv = 6;
        p.echo = 0.25f; p.echoDiv = 4; p.dub = 0.5f; p.murk = 0.65f; p.haze = 0.7f; p.space = 0.85f; p.breath = 0.25f;
        p.grains = 0.3f; p.grainSize = 0.65f; p.spray = 0.45f; p.age = 0.15f; }) });

    v.push_back ({ "Euforia Contenida (pad ritmico)", mk ([] (Params& p) {
        p.fold = 0.12f; p.sub = 0.15f; p.thick = 0.5f; p.fm = 0.15f; p.twist = 0.3f; p.texture = 0.15f; p.dust = 0.2f;
        p.attack = 0.4f; p.decay = 0.7f; p.sustain = 0.85f; p.tone = 0.55f; p.reso = 0.25f;
        p.drift = 0.4f; p.width = 0.9f; p.pulse = 0.2f; p.pulseDiv = 2;
        p.shDiv = 3; p.shSlew = 0.3f; p.trigDiv = 1; p.trigProb = 0.6f; p.fRise = 0.05f; p.fFall = 0.3f;
        p.slot (0, srcSH, dstTone, 0.2f); p.slot (1, srcFunc, dstVolume, 0.35f); p.slot (2, srcPulse, dstTwist, 0.3f);
        p.echo = 0.35f; p.echoDiv = 2; p.dub = 0.55f; p.murk = 0.5f; p.haze = 0.45f; p.space = 0.7f; p.breath = 0.3f; }) });

    return v;
}

// Presets de BRUMA FX (procesar audio)
inline std::vector<Preset> fxPresets()
{
    std::vector<Preset> v;
    auto mk = [] (auto fn) { Params p; p.texture = 0; p.twist = 0; p.echo = 0; p.haze = 0; p.dry = 0; p.tone = 1;
                             p.drift = 0.3f; p.drive = 0.1f; fn (p); return p; };
    v.push_back ({ "Limpio (todo a cero)", mk ([] (Params&) {}) });
    v.push_back ({ "Camara Resonante (Re)", mk ([] (Params& p) {
        p.root = 0.389f; p.texture = 0.65f; p.ring = 0.82f; p.inharm = 0.1f; p.tone = 0.7f; 
        p.echo = 0.3f; p.echoDiv = 2; p.dub = 0.55f; p.murk = 0.5f; p.haze = 0.45f; p.space = 0.7f; p.breath = 0.4f; }) });
    v.push_back ({ "Nube Granular", mk ([] (Params& p) {
        p.grains = 0.7f; p.grainSize = 0.6f; p.spray = 0.65f;  p.tone = 0.75f;
        p.haze = 0.6f; p.space = 0.85f; p.murk = 0.45f; p.breath = 0.2f; }) });
    v.push_back ({ "Dub Throw", mk ([] (Params& p) {
        p.echo = 0.75f; p.echoDiv = 2; p.dub = 0.85f; p.murk = 0.6f; p.haze = 0.25f; p.space = 0.6f;
        p.breath = 0.65f; p.pulse = 0.25f; p.pulseDiv = 3; p.tone = 0.85f; }) });
    v.push_back ({ "Bajo Retorcido", mk ([] (Params& p) {
        p.twist = 0.6f; p.tone = 0.5f; p.pulse = 0.45f; p.pulseDiv = 1; p.drive = 0.4f; p.dry = 0.3f;
        p.echo = 0.15f; p.murk = 0.8f; }) });
    v.push_back ({ "Campanas en la Niebla", mk ([] (Params& p) {
        p.root = 0.5f; p.texture = 0.8f; p.ring = 0.9f; p.inharm = 0.85f; p.tone = 0.6f; 
        p.grains = 0.4f; p.spray = 0.5f; p.haze = 0.7f; p.space = 0.88f; p.echo = 0.3f; p.echoDiv = 4; p.dub = 0.6f; }) });
    // v3
    v.push_back ({ "Sub a Nube (FX)", mk ([] (Params& p) {
        p.tone = 0.55f; p.reso = 0.2f; p.texture = 0.4f; p.ring = 0.7f; p.grains = 0.45f; p.grainSize = 0.6f; p.spray = 0.5f;
        p.haze = 0.55f; p.space = 0.8f; p.breath = 0.5f; p.shDiv = 3;
        p.slot (0, srcInput, dstTone, 0.3f); p.slot (1, srcSH, dstGrains, 0.3f); }) });
    v.push_back ({ "Disparo Dub (FX)", mk ([] (Params& p) {
        p.tone = 0.85f; p.echo = 0.1f; p.echoDiv = 2; p.dub = 0.75f; p.murk = 0.6f; p.pulse = 0.3f; p.pulseDiv = 3;
        p.trigDiv = 1; p.trigProb = 0.35f; p.fRise = 0.0f; p.fFall = 0.45f;
        p.slot (0, srcFunc, dstEcho, 0.8f); p.haze = 0.2f; p.space = 0.6f; p.breath = 0.5f; }) });
    return v;
}


// ---------------------------------------------------------------------------
//  Voz
// ---------------------------------------------------------------------------
struct Tolerance { float cents = 0, cut = 0, gain = 1, vac = 1, dc = 0, track = 0; };

struct Voice
{
    static constexpr int kRes = 4;
    bool active = false, gate = false;
    int note = -1; float vel = 0;
    float freq = 110, targetFreq = 110;
    double phase = 0, subPhase = 0, phA = 0, phB = 0;
    float env = 0; int stage = 0;
    float pitchEnv = 0;
    SVF res[kRes], twistL, twistR;
    Ladder ladL, ladR;
    HalfbandDecim decL, decR;
    OnePole airLp, twistSoftL, twistSoftR;
    float resOn[kRes] = { 1, 1, 1, 1 };
    float resGain[kRes] = { 1, 1, 1, 1 };    // normalización de energía por resonador
    float twistLfo = 0, twistRate = 0.2f;
    SmoothRandom drift;
    Rng rng;
    Tolerance tol;
    float pan = 0, rndNote = 0, lastS = 0;
    uint64_t age = 0;
    // valores de control (cada kCtrl muestras)
    float pitchMul = 1, foldNow = 0, dustProb = 0, detA = 1, detB = 1;
    float thickNow = 0, fmNow = 0, xmodNow = 0, texNow = 0, panNow = 0, vcaMul = 1, vcaSm = 1, cutHz = 1000, driftRaw = 0;
    float gTarget = 0.1f, gNow = 0.1f; bool xmodWasOn = false;      // coeficiente del ladder: objetivo (control) y valor con rampa (muestra)

    void reset()
    {
        active = gate = false; env = 0; stage = 2; pitchEnv = 0;
        ladL.reset(); ladR.reset(); twistL.reset(); twistR.reset(); decL.reset(); decR.reset();
        for (auto& r : res) r.reset();
    }
};

// ---------------------------------------------------------------------------
//  ECO dub
// ---------------------------------------------------------------------------
struct DubDelay
{
    std::vector<float> bL, bR; int size = 0, w = 0;
    float timeSm = 0, timeTarget = 0, sr = 48000;
    OnePole hpL, hpR, lpL, lpR; HP2 inHp;
    float wow = 0; SmoothRandom flutter;

    void prepare (float sampleRate)
    {
        sr = sampleRate;
        size = (int) (sr * 4.5f) + 4;
        bL.assign ((size_t) size, 0.0f); bR.assign ((size_t) size, 0.0f); w = 0;
        hpL.setHz (110, sr); hpR.setHz (110, sr); inHp.setHz (110, sr);
        flutter.rng.seed (777); flutter.setRate (3.0f, sr);
        timeSm = timeTarget = sr * 0.375f;
    }
    void clear() { std::fill (bL.begin(), bL.end(), 0.0f); std::fill (bR.begin(), bR.end(), 0.0f); }
    void setLp (float hz) { lpL.setHz (hz, sr); lpR.a = lpL.a; }   // a tasa de control (antes: exp por muestra)

    inline float read (const std::vector<float>& b, float d) const
    {
        float rp = (float) w - d;
        while (rp < 0) rp += (float) size;
        const int i0 = (int) rp; const float fr = rp - (float) i0;
        const int i1 = (i0 + 1) % size;
        return b[(size_t) i0] + fr * (b[(size_t) i1] - b[(size_t) i0]);
    }

    inline void process (float in, float& outL, float& outR, float fb, float lpHz, float drift)
    {
        in = inHp.process (in);                       // los ecos nunca llevan sub
        timeSm += 0.00025f * (timeTarget - timeSm);
        wow += kTwoPi * 0.42f / sr; if (wow > kTwoPi) wow -= kTwoPi;
        const float mod = 1.0f + (0.0018f * std::sin (wow) + 0.0009f * flutter.tick()) * (0.4f + drift);
        const float d = clampf (timeSm * mod, 2.0f, (float) size - 4.0f);

        const float rL = read (bL, d), rR = read (bR, d);
        (void) lpHz;
        const float pL = fastTanh (1.3f * lpL.lp (hpL.hp (rL))) / 1.3f * 1.15f;
        const float pR = fastTanh (1.3f * lpR.lp (hpR.hp (rR))) / 1.3f * 1.15f;

        bL[(size_t) w] = in + fb * pR;
        bR[(size_t) w] = 0.15f * in + fb * pL;
        if (++w >= size) w = 0;
        outL = rL; outR = rR;
    }
};

// ---------------------------------------------------------------------------
//  BRUMA: reverb FDN de 8 líneas
// ---------------------------------------------------------------------------
struct Haze
{
    static constexpr int N = 8;
    std::vector<float> line[N]; int len[N] = {}, w[N] = {}, cap = 0;
    float z[N] = {}, g[N] = {};
    static constexpr int NA = 4;
    std::vector<float> ap[NA]; int apLen[NA] = {}, apW[NA] = {};
    float sr = 48000, lastSize = -1, lastT60 = -1, dampA = 0.5f, modPh = 0;
    HP2 inHp;

    void prepare (float sampleRate)
    {
        sr = sampleRate;
        cap = (int) (sr * 0.5f) + 64;
        for (int i = 0; i < N; ++i) { line[i].assign ((size_t) cap, 0.0f); w[i] = 0; z[i] = 0; }
        const float apMs[NA] = { 4.77f, 3.59f, 12.73f, 9.31f };
        for (int i = 0; i < NA; ++i) { apLen[i] = (int) (apMs[i] * 0.001f * sr); ap[i].assign ((size_t) apLen[i] + 1, 0.0f); apW[i] = 0; }
        lastSize = lastT60 = -1;
        inHp.setHz (100, sr);
    }
    void clear()
    {
        for (int i = 0; i < N; ++i) { std::fill (line[i].begin(), line[i].end(), 0.0f); z[i] = 0; }
        for (int i = 0; i < NA; ++i) std::fill (ap[i].begin(), ap[i].end(), 0.0f);
    }
    void configure (float size, float t60, float dampHz)
    {
        if (std::fabs (size - lastSize) > 1e-3f || std::fabs (t60 - lastT60) > 1e-3f)
        {
            static const float base[N] = { 29.7f, 37.1f, 41.1f, 43.7f, 53.3f, 59.9f, 67.7f, 73.1f };
            for (int i = 0; i < N; ++i)
            {
                len[i] = std::min ((int) (base[i] * size * 0.001f * sr), cap - 40);
                g[i] = std::pow (10.0f, -3.0f * (float) len[i] / (t60 * sr));
            }
            lastSize = size; lastT60 = t60;
        }
        dampA = 1.0f - std::exp (-kTwoPi * dampHz / sr);
    }
    inline float allpass (int i, float x)
    {
        float& d = ap[i][(size_t) apW[i]];
        const float y = d - 0.6f * x;
        d = x + 0.6f * y;
        if (++apW[i] >= apLen[i]) apW[i] = 0;
        return y;
    }
    inline float readLine (int i, float extra)
    {
        float rp = (float) w[i] - (float) len[i] - extra;
        while (rp < 0) rp += (float) cap;
        const int i0 = (int) rp; const float fr = rp - (float) i0;
        const int i1 = (i0 + 1) % cap;
        return line[i][(size_t) i0] + fr * (line[i][(size_t) i1] - line[i][(size_t) i0]);
    }
    inline void process (float in, float& outL, float& outR)
    {
        float x = inHp.process (in);
        for (int i = 0; i < NA; ++i) x = allpass (i, x);
        modPh += kTwoPi * 0.31f / sr; if (modPh > kTwoPi) modPh -= kTwoPi;
        const float m1 = (1.0f + std::sin (modPh)) * 0.0011f * sr;
        const float m2 = (1.0f + std::cos (modPh * 1.37f)) * 0.0009f * sr;
        float o[N]; float sum = 0;
        for (int i = 0; i < N; ++i)
        {
            const float r = readLine (i, i == 1 ? m1 : (i == 6 ? m2 : 0.0f));
            z[i] += dampA * (r - z[i]);
            o[i] = z[i] * g[i];
            sum += o[i];
        }
        sum *= 2.0f / N;
        for (int i = 0; i < N; ++i)
        {
            line[i][(size_t) w[i]] = o[i] - sum + x * ((i & 1) ? -0.3f : 0.3f);
            if (++w[i] >= cap) w[i] = 0;
        }
        outL = (o[0] + o[2] + o[4] + o[6]) * 0.5f;
        outR = (o[1] + o[3] + o[5] + o[7]) * 0.5f;
    }
};

// ---------------------------------------------------------------------------
//  GRANOS
// ---------------------------------------------------------------------------
struct Grains
{
    static constexpr int kMax = 24;
    struct G { bool on = false; double pos = 0; float inc = 1, gl = 0, gr = 0; int len = 0, age = 0; };
    std::vector<float> buf; int size = 0, w = 0; float sr = 48000, acc = 0; Rng rng; G g[kMax]; HP2 inHp;

    void prepare (float sampleRate)
    {
        sr = sampleRate; size = (int) (sr * 3.2f); buf.assign ((size_t) size, 0.0f); w = 0; acc = 0;
        rng.seed (4242); for (auto& x : g) x.on = false;
        inHp.setHz (90, sr);
    }
    void clear() { std::fill (buf.begin(), buf.end(), 0.0f); for (auto& x : g) x.on = false; }

    inline float read (double pos) const
    {
        while (pos < 0) pos += size;
        while (pos >= size) pos -= size;
        const int i0 = (int) pos; const float fr = (float) (pos - i0);
        return buf[(size_t) i0] + fr * (buf[(size_t) ((i0 + 1) % size)] - buf[(size_t) i0]);
    }

    inline void process (float in, float& outL, float& outR, float amount, float sizeN, float spray)
    {
        buf[(size_t) w] = inHp.process (in);
        outL = outR = 0;
        if (amount > 0.001f)
        {
            const float sizeSec = 0.03f * std::pow (20.0f, sizeN);
            const float rate = 3.0f + 45.0f * amount * amount;
            acc += rate / sr;
            if (acc >= 1.0f)
            {
                acc -= 1.0f;
                for (auto& x : g) if (! x.on)
                {
                    x.on = true; x.age = 0;
                    x.len = std::max (64, (int) (sizeSec * sr * (0.7f + 0.6f * rng.uni())));
                    float ratio = std::pow (2.0f, rng.bi() * spray * 0.25f / 12.0f);
                    const float r = rng.uni();
                    if (r < spray * 0.22f) ratio *= 2.0f;
                    else if (r < spray * 0.34f) ratio *= 0.5f;
                    x.inc = ratio;
                    const float back = (0.01f + spray * 2.0f * rng.uni()) * sr + x.len * std::max (ratio, 1.0f) + 32.0f;
                    x.pos = (double) w - std::min (back, (float) size - 8.0f);
                    const float pan = 0.5f + 0.5f * rng.bi() * (0.3f + 0.7f * spray);
                    x.gl = std::sqrt (1.0f - pan); x.gr = std::sqrt (pan);
                    break;
                }
            }
            const float norm = 1.0f / std::sqrt (std::max (1.0f, rate * sizeSec));
            for (auto& x : g) if (x.on)
            {
                const float ph = (float) x.age / (float) x.len;
                const float win = 0.5f - 0.5f * sin2pi (ph + 0.25f);
                const float s = read (x.pos) * win * norm;
                outL += s * x.gl; outR += s * x.gr;
                x.pos += x.inc; if (++x.age >= x.len) x.on = false;
            }
        }
        if (++w >= size) w = 0;
    }
};

// ---------------------------------------------------------------------------
//  RACK DE ENTRADA (BRUMA FX)
// ---------------------------------------------------------------------------
struct InputRack
{
    SVF resL[4], resR[4], twL, twR; Ladder ladL, ladR; OnePole softL, softR;
    float env = 0, atk = 0.01f, rel = 0.001f, sr = 48000;
    void prepare (float sampleRate)
    {
        sr = sampleRate;
        for (int k = 0; k < 4; ++k) { resL[k].reset(); resR[k].reset(); }
        ladL.reset(); ladR.reset(); twL.reset(); twR.reset();
        softL.setHz (4200, sr); softR.setHz (4200, sr);
        atk = 1.0f - std::exp (-1.0f / (0.005f * sr)); rel = 1.0f - std::exp (-1.0f / (0.25f * sr));
        env = 0;
    }
};

// ---------------------------------------------------------------------------
//  Motor
// ---------------------------------------------------------------------------
class Engine
{
public:
    static constexpr int kMaxVoices = 6;
    static constexpr int kCtrl = 16;
    Params p;                         // parámetros del usuario (los escribe el plugin)
    bool oversample = true;           // HQ x2

    // Semilla de la "sesión": la deriva cambia en cada carga (como un rack real), las tolerancias no.
    void setRunSeed (uint32_t s) { runSeed = s; }

    void prepare (double sampleRate)
    {
        sr = (float) sampleRate;
        q = p; applyMacros (q);
        if (runSeed == 0)
        {
            static std::atomic<uint32_t> counter { 1 };
            runSeed = (uint32_t) std::chrono::steady_clock::now().time_since_epoch().count() ^ (counter++ * 2654435761u);
        }
        for (int i = 0; i < kMaxVoices; ++i)
        {
            auto& v = voices[i];
            v.reset();
            v.rng.seed (runSeed ^ (1234u + 7919u * (uint32_t) i));
            v.drift.rng.seed (runSeed ^ (99u + 31u * (uint32_t) i));
            v.drift.setRate (0.35f + 0.07f * (float) i, sr / kCtrl);
            v.airLp.setHz (3500, sr);
            v.twistSoftL.setHz (4200, sr); v.twistSoftR.setHz (4200, sr);
            v.twistRate = 0.13f + 0.05f * (float) i;
            v.twistLfo = 1.3f * (float) i;
            static const float pans[kMaxVoices] = { -0.2f, 0.25f, -0.55f, 0.6f, -0.85f, 0.9f };
            v.pan = pans[i];

            // tolerancias de componente: semilla fija por "tarjeta" de voz -> iguales en cada sesión
            Rng t; t.seed (0xB12Au + 977u * (uint32_t) i);
            v.tol.cents = t.bi() * 3.0f;      // calibración del VCO
            v.tol.cut   = t.bi() * 0.025f;    // corte del filtro
            v.tol.gain  = 1.0f + t.bi() * 0.06f;
            v.tol.vac   = 1.0f + t.bi() * 0.15f;
            v.tol.dc    = t.bi() * 0.004f;
            v.tol.track = t.bi() * 0.8f;      // error 1V/oct (cents por octava^2 desde La3)
        }
        delay.prepare (sr);
        haze.prepare (sr);
        grains.prepare (sr);
        inRack.prepare (sr);
        dcL.setHz (12, sr); dcR.setHz (12, sr); subsonicL.setHz (24, sr); subsonicR.setHz (24, sr);
        sideHp.setHz (130, sr); sideHp2.setHz (130, sr);   // 4 polos: sub en mono de verdad
        noiseLp.setHz (1800, sr);
        modRng.seed (runSeed ^ 0x5EEDu);
        duckEnv = 0; ctrlCount = 0; warm = 0; humPh = 0; actEnv = 0; lastMix = 0;
        pulsePhase = shPhase = trigPhase = 0; shVal = shTarget = 0; funcVal = 0; funcStage = 0; trigGate = 0;
        noteStack.clear();
        std::fill (std::begin (keyDown), std::end (keyDown), false);
        sustainPedal = false; bendSemis = 0; pressure = 0;
    }

    void setTempo (double b) { if (b > 20 && b < 400) bpm = (float) b; }
    void setModWheel (float v) { modWheel = clampf (v, 0, 1); }
    void setPitchBend (float norm) { bendSemis = clampf (norm, -1.0f, 1.0f) * 2.0f; }   // ±2 semitonos
    void setPressure (float v) { pressure = clampf (v, 0.0f, 1.0f); }
    void setSustain (bool down)
    {
        sustainPedal = down;
        if (down) return;
        // al soltar el pedal se sueltan las notas que ya no tienen la tecla pulsada
        if (p.mono > 0.5f)
        {
            bool any = false; for (bool k : keyDown) any = any || k;
            if (! any) { voices[0].gate = false; voices[0].stage = 2; noteStack.clear(); }
            return;
        }
        for (auto& v : voices) if (v.gate && ! isNoteHeld (v.note)) { v.gate = false; v.stage = 2; }
    }

    // ¿alguna tecla pulsada produce esta nota (teniendo en cuenta "Ajustar MIDI")?
    bool isNoteHeld (int note) const
    {
        const bool snap = p.snapMidi > 0.5f && p.scaleMode > 0;
        for (int k = 0; k < 128; ++k)
            if (keyDown[k] && (snap ? (int) quantizeToScale ((float) k, p.scaleRoot, p.scaleMode) : k) == note) return true;
        return false;
    }

    // posición del host en negras: alinea PULSO, S&H y DISPARO con el compás
    void syncPulse (double ppq)
    {
        auto ph = [ppq] (int div) { const double d = divBeats (div); return (float) (ppq / d - std::floor (ppq / d)); };
        pulsePhase = ph (q.pulseDiv);
        // S&H y DISPARO: solo se corrigen si se han desviado (para no perder el flanco del reloj)
        const float s = ph (q.shDiv), t = ph (q.trigDiv);
        if (std::fabs (s - shPhase) > 0.05f && std::fabs (s - shPhase) < 0.95f) shPhase = s;
        if (std::fabs (t - trigPhase) > 0.05f && std::fabs (t - trigPhase) < 0.95f) trigPhase = t;
    }

    void allNotesOff()
    {
        for (auto& v : voices) { v.gate = false; v.stage = 2; }
        noteStack.clear();
    }

    void reset()
    {
        for (auto& v : voices) v.reset();
        delay.clear(); haze.clear(); grains.clear(); noteStack.clear();
    }

    void noteOn (int note, float velocity)
    {
        velocity = clampf (velocity, 0.0f, 1.0f);
        if (note >= 0 && note < 128) keyDown[note] = true;
        if (p.snapMidi > 0.5f && p.scaleMode > 0)        // "Ajustar MIDI": cualquier tecla cae en el modo
            note = (int) quantizeToScale ((float) note, p.scaleRoot, p.scaleMode);
        funcStage = 1;     // la FUNCIÓN también se dispara con cada nota
        if (p.mono > 0.5f)
        {
            noteStack.erase (std::remove (noteStack.begin(), noteStack.end(), note), noteStack.end());
            noteStack.push_back (note);
            Voice& v = voices[0];
            for (int i = 1; i < kMaxVoices; ++i) if (voices[i].gate) { voices[i].gate = false; voices[i].stage = 2; }
            const bool legato = v.gate && v.active;
            v.note = note; v.targetFreq = mtof ((float) note);
            if (! legato)
            {
                if (! v.active) v.freq = v.targetFreq;
                trigger (v, velocity, ! v.active);
            }
            lastVoice = &v;
            return;
        }

        Voice* chosen = nullptr;
        for (auto& v : voices) if (v.active && v.note == note) { chosen = &v; break; }
        if (! chosen) for (auto& v : voices) if (! v.active) { chosen = &v; break; }
        if (! chosen)
        {
            for (auto& v : voices) if (! v.gate && (! chosen || v.env < chosen->env)) chosen = &v;
            if (! chosen) for (auto& v : voices) if (! chosen || v.age < chosen->age) chosen = &v;
        }
        chosen->note = note;
        chosen->targetFreq = chosen->freq = mtof ((float) note);
        trigger (*chosen, velocity, ! chosen->active);
        lastVoice = chosen;
    }

    void noteOff (int note)
    {
        if (note >= 0 && note < 128) keyDown[note] = false;
        if (p.snapMidi > 0.5f && p.scaleMode > 0)
            note = (int) quantizeToScale ((float) note, p.scaleRoot, p.scaleMode);
        // con varias teclas ajustadas a la misma nota, no la soltamos mientras quede alguna pulsada
        if (p.snapMidi > 0.5f && p.scaleMode > 0 && isNoteHeld (note)) return;
        if (sustainPedal) { if (p.mono > 0.5f) noteStack.erase (std::remove (noteStack.begin(), noteStack.end(), note), noteStack.end()); return; }
        if (p.mono > 0.5f)
        {
            noteStack.erase (std::remove (noteStack.begin(), noteStack.end(), note), noteStack.end());
            Voice& v = voices[0];
            if (! noteStack.empty()) { v.note = noteStack.back(); v.targetFreq = mtof ((float) v.note); }
            else { v.gate = false; v.stage = 2; }
            return;
        }
        for (auto& v : voices) if (v.gate && v.note == note) { v.gate = false; v.stage = 2; }
    }

    // inL/inR: audio de entrada (solo BRUMA FX). Pueden apuntar al mismo buffer que L/R.
    void process (float* L, float* R, int n, const float* inL = nullptr, const float* inR = nullptr)
    {
        for (int i = 0; i < n; ++i)
        {
            if (ctrlCount <= 0) { controlUpdate (inL != nullptr); ctrlCount = kCtrl; }
            --ctrlCount;

            float vl = 0, vr = 0;
            bool anyActive = false;
            for (auto& v : voices) if (v.active) { renderVoice (v, vl, vr); anyActive = true; }
            lastMix = 0.5f * (vl + vr);

            float cleanL = 0, cleanR = 0, inAbs = 0;
            if (inL != nullptr)
            {
                const float xl = inL[i], xr = inR != nullptr ? inR[i] : xl;
                cleanL = xl * q.dry; cleanR = xr * q.dry;
                inAbs = std::fabs (xl) + std::fabs (xr);
                float il = 0, ir = 0;
                renderInput (xl, xr, il, ir);
                inVolSm += vcaSmooth * (inVol - inVolSm);
                vl += il * inVolSm; vr += ir * inVolSm;
            }

            // ---- GRANOS ----
            float gL, gR;
            grains.process (0.5f * (vl + vr), gL, gR, grainsNow, q.grainSize, q.spray);
            vl += gL * grainsNow * 1.6f; vr += gR * grainsNow * 1.6f;

            // ---- ECO + BRUMA ----
            const float dryMono = 0.5f * (vl + vr);
            duckEnv += (std::fabs (dryMono) > duckEnv ? duckAtk : duckRel) * (std::fabs (dryMono) - duckEnv);
            const float duck = 1.0f - q.breath * 0.85f * clampf (duckEnv * 5.0f, 0.0f, 1.0f);

            float dL, dR; delay.process (dryMono, dL, dR, fb, murkHz, q.drift);
            float hL, hR; haze.process (dryMono + 0.45f * (dL + dR) * echoNow, hL, hR);

            const float wetE = echoNow * echoNow * 1.1f * duck;
            const float wetH = q.haze * 1.3f * duck;
            float outL = vl * dryGain + dL * wetE + hL * wetH;
            float outR = vr * dryGain + dR * wetE + hR * wetH;

            // ---- estéreo: ancho M/S con el sub siempre en mono ----
            const float mid = 0.5f * (outL + outR);
            const float side = sideHp2.process (sideHp.process (0.5f * (outL - outR))) * widthGain;
            outL = mid + side + cleanL; outR = mid - side + cleanR;

            // subsónico: lo que hay por debajo de ~24 Hz no suena en un club y se come el headroom
            outL = subsonicL.process (dcL.hp (outL)); outR = subsonicR.process (dcR.hp (outR));
            outL = fastTanh (outL * driveGain) * driveComp * outGain;
            outR = fastTanh (outR * driveGain) * driveComp * outGain;

            // ---- EDAD: ruido de fondo y hum, solo mientras hay actividad ----
            const float act = (anyActive || inAbs > 1e-4f || std::fabs (outL) > 1e-4f) ? 1.0f : 0.0f;
            actEnv += (act > actEnv ? 0.01f : actRel) * (act - actEnv);
            if (q.age > 0.001f && actEnv > 1e-4f)
            {
                humPh += kTwoPi * 50.0f / sr; if (humPh > kTwoPi) humPh -= kTwoPi;
                const float hum = (std::sin (humPh) + 0.4f * std::sin (3.0f * humPh)) * 1.2e-4f;
                const float nl = noiseLp.lp (modRng.bi()) * 6e-4f;
                const float a = q.age * actEnv;
                outL += (hum + nl) * a;
                outR += (hum + noiseLp.z * 0.7f * 6e-4f + 0.3f * modRng.bi() * 2e-4f) * a;
            }

            L[i] = outL; R[i] = outR;
        }
    }

private:
    Params q;                         // parámetros efectivos (usuario + macros), se recalculan cada 16 muestras
    Voice voices[kMaxVoices];
    Voice* lastVoice = nullptr;
    bool keyDown[128] = {}; bool sustainPedal = false;
    float bendSemis = 0, pressure = 0;
    std::vector<int> noteStack;
    DubDelay delay; Haze haze; Grains grains; InputRack inRack;
    OnePole dcL, dcR, noiseLp; HP2 sideHp, sideHp2, subsonicL, subsonicR;
    Rng modRng;
    uint32_t runSeed = 0;
    float sr = 48000, bpm = 120, modWheel = 0;
    uint64_t ageCounter = 0;
    int ctrlCount = 0;
    float glideCoef = 1, punchSemis = 0, punchDecay = 0.999f, atkCoef = 1, decCoef = 0.001f;
    float ringQ = 20, airVar = 0, airAmt = 0, fb = 0.5f, murkHz = 3000, dens = 1;
    float dryGain = 1, widthGain = 1, driveGain = 1, driveComp = 1, outGain = 1;
    float duckEnv = 0, duckAtk = 0.01f, duckRel = 0.0005f;
    float ratios[Voice::kRes] = { 1, 2, 3, 4 };
    float pulsePhase = 0, pulseVal = 0, pulseRaw = 0, inTexGain = 1, inTwistGain = 0;
    float shPhase = 0, shVal = 0, shTarget = 0, trigPhase = 0, trigGate = 0, funcVal = 0; int funcStage = 0;
    float vcaSmooth = 0.05f, inVol = 1.0f, inVolSm = 1.0f;
    float grainsNow = 0, echoNow = 0, warm = 0, humPh = 0, actEnv = 0, actRel = 0.0001f, lastMix = 0;

    void trigger (Voice& v, float vel, bool fresh)
    {
        v.vel = vel; v.gate = true; v.stage = 0; v.age = ++ageCounter;
        v.pitchEnv = 1.0f;
        v.rndNote = v.rng.bi();
        if (fresh)
        {
            v.phase = 0.25; v.subPhase = 0.25; v.phA = v.rng.uni(); v.phB = v.rng.uni();
            v.ladL.reset(); v.ladR.reset(); v.decL.reset(); v.decR.reset(); v.env = 0; v.gNow = v.gTarget;
        }
        v.active = true;
        for (int k = 0; k < Voice::kRes; ++k) v.res[k].ic1 += 0.15f * vel * v.rng.bi();
    }

    // ---- fuentes de modulación globales (reloj, S&H, disparo, función) ----
    void updateModClock()
    {
        const float tick = (float) kCtrl / sr;
        const float bps = bpm / 60.0f;

        pulsePhase += tick * bps / divBeats (q.pulseDiv); pulsePhase -= std::floor (pulsePhase);
        pulseRaw = std::sin (kTwoPi * pulsePhase);
        pulseVal = pulseRaw * q.pulse;

        shPhase += tick * bps / divBeats (q.shDiv);
        if (shPhase >= 1.0f) { shPhase -= std::floor (shPhase); shTarget = modRng.bi(); }
        const float slewSec = 0.002f + 1.2f * q.shSlew * q.shSlew;
        shVal += (1.0f - std::exp (-tick / slewSec)) * (shTarget - shVal);

        trigPhase += tick * bps / divBeats (q.trigDiv);
        trigGate = std::max (0.0f, trigGate - tick * bps / divBeats (q.trigDiv) * 2.0f);  // compuerta de medio paso
        if (trigPhase >= 1.0f)
        {
            trigPhase -= std::floor (trigPhase);
            const bool fire = q.trigProb > 0.0f && modRng.uni() < q.trigProb;
            const bool sq = pulsePhase < 0.5f;
            bool out = fire;
            if (q.trigLogic == 1) out = fire && sq;
            else if (q.trigLogic == 2) out = fire || (sq && q.trigProb > 0.0f);
            else if (q.trigLogic == 3) out = fire && ! sq;
            if (out) { trigGate = 1.0f; funcStage = 1; }
        }

        // FUNCIÓN: rampa de subida / caída tipo Maths
        const float rise = 0.001f * std::pow (2000.0f, q.fRise);
        const float fall = 0.005f * std::pow (800.0f, q.fFall);
        if (funcStage == 1) { funcVal += tick / rise; if (funcVal >= 1.0f) { funcVal = 1.0f; funcStage = 2; } }
        else if (funcStage == 2) { funcVal -= funcVal * (1.0f - std::exp (-tick / (fall * 0.35f))); if (funcVal < 1e-4f) { funcVal = 0; funcStage = 0; } }

        warm += (1.0f - warm) * (1.0f - std::exp (-tick / 4.0f));   // calentamiento ~4 s
    }

    inline float srcValue (int src, const Voice* v) const
    {
        switch (src)
        {
            case srcDrift:  return v ? v->driftRaw : 0.0f;
            case srcPulse:  return pulseRaw;
            case srcSH:     return shVal;
            case srcFunc:   return funcVal;
            case srcTrig:   return trigGate > 0.0f ? 1.0f : 0.0f;
            case srcEnv:    return v ? v->env : 0.0f;
            case srcVel:    return v ? v->vel : 0.0f;
            case srcWheel:  return modWheel;
            case srcInput:  return clampf (inRack.env * 4.0f, 0.0f, 1.0f);
            case srcRandom: return v ? v->rndNote : 0.0f;
            case srcPressure: return pressure;
            default:        return 0.0f;
        }
    }

    // Suma la matriz para una voz (o global con v = voz de referencia). vol: multiplicador de VCA
    void evalMatrix (const Voice* v, float md[kNumDst], float& vol) const
    {
        for (int d = 0; d < kNumDst; ++d) md[d] = 0;
        vol = 1.0f;
        for (int s = 0; s < kSlots; ++s)
        {
            const int src = q.mSrc[s], dst = q.mDst[s]; const float a = q.mAmt[s];
            if (src <= 0 || src >= kNumSrc || dst <= 0 || dst >= kNumDst || std::fabs (a) < 1e-4f) continue;
            const float x = srcValue (src, v);
            if (dst == dstVolume)
            {
                const float u = kSrcBipolar[src] ? 0.5f * (x + 1.0f) : x;
                vol *= (1.0f - std::fabs (a)) + std::fabs (a) * (a > 0 ? u : 1.0f - u);
            }
            else md[dst] += a * x;
        }
    }

    // MACROS: 0.5 = neutro. Cada una mueve varios parámetros a la vez, en la dirección musical
    static void applyMacros (Params& x)
    {
        auto add = [] (float& v, float amt) { v = clampf (v + amt, 0.0f, 1.0f); };
        const float c = (x.mCharacter - 0.5f) * 2.0f, m = (x.mMotion - 0.5f) * 2.0f;
        const float s = (x.mSpace - 0.5f) * 2.0f, t = (x.mTexture - 0.5f) * 2.0f;
        if (std::fabs (c) > 1e-6f) { add (x.fold, 0.3f * c); add (x.thick, 0.35f * c); add (x.drive, 0.3f * c); add (x.twist, 0.25f * c); add (x.tone, 0.12f * c); }
        if (std::fabs (m) > 1e-6f)
        {
            add (x.drift, 0.45f * m); add (x.pulse, 0.35f * m); add (x.spray, 0.25f * m);
            for (int i = 0; i < kSlots; ++i) x.mAmt[i] = clampf (x.mAmt[i] * (1.0f + 0.8f * m), -1.0f, 1.0f);
        }
        if (std::fabs (s) > 1e-6f) { add (x.haze, 0.4f * s); add (x.space, 0.25f * s); add (x.echo, 0.3f * s); add (x.dub, 0.15f * s); }
        if (std::fabs (t) > 1e-6f) { add (x.texture, 0.45f * t); add (x.dust, 0.25f * t); add (x.grains, 0.4f * t); add (x.air, 0.15f * t); }
    }

    void controlUpdate (bool hasInput)
    {
        q = p; applyMacros (q);
        updateModClock();

        // ---- globales ----
        const float glideSec = 0.8f * q.glide * q.glide;
        glideCoef = glideSec < 1e-4f ? 1.0f : 1.0f - std::exp (-1.0f / (glideSec * 0.3f * sr));
        punchSemis = 30.0f * q.punch * q.punch;
        punchDecay = std::exp (-1.0f / (0.028f * sr));
        const float atkSec = 0.002f * std::pow (2000.0f, q.attack);   // mínimo 2 ms: sin clic de ataque
        const float decSec = 0.015f * std::pow (2000.0f, q.decay);   // 15 ms .. 30 s
        atkCoef = 1.0f - std::exp (-1.0f / (atkSec * 0.35f * sr));
        decCoef = 1.0f - std::exp (-1.0f / (decSec * 0.3f * sr));
        ringQ = 3.0f * std::pow (160.0f, q.ring);
        dens = 0.5f * std::pow (6000.0f, q.dust);
        airAmt = q.air * q.air * 0.6f;
        airVar = airAmt * airAmt * (1.0f / 3.0f) * 0.15f;     // varianza del ruido de aire tras el paso bajo de 3.5 kHz
        for (int k = 0; k < Voice::kRes; ++k) ratios[k] = std::pow ((float) (k + 1), 1.0f + q.inharm * 0.62f);
        fb = q.dub * 1.04f;
        murkHz = 12000.0f * std::pow (0.07f, q.murk);
        delay.setLp (murkHz);
        dryGain = 1.0f - 0.45f * q.haze;
        widthGain = 1.6f * q.width;
        driveGain = 0.8f + 7.0f * q.drive * q.drive;
        driveComp = 1.0f / fastTanh (driveGain * 0.6f) * 0.6f;
        outGain = std::pow (10.0f, (-30.0f + 36.0f * q.output) / 20.0f);
        duckAtk = 1.0f - std::exp (-1.0f / (0.004f * sr));
        duckRel = 1.0f - std::exp (-1.0f / (0.28f * sr));
        actRel = 1.0f - std::exp (-1.0f / (3.0f * sr));
        vcaSmooth = 1.0f - std::exp (-1.0f / (0.0025f * sr));   // 2.5 ms

        const int div = std::max (0, std::min (kNumEchoDivs - 1, q.echoDiv));
        delay.timeTarget = clampf (kEchoDivBeats[div] * 60.0f / bpm * sr, 64.0f, delay.size - 8.0f);

        const float size = 0.55f + 1.7f * q.space;
        const float t60 = 0.9f * std::pow (45.0f, q.space);
        haze.configure (size, t60, 13000.0f * std::pow (0.1f, q.murk));

        // ---- matriz global (destinos de bus + rack de entrada) ----
        const Voice* ref = (lastVoice && lastVoice->active) ? lastVoice : nullptr;
        float gmd[kNumDst]; float gvol;
        evalMatrix (ref, gmd, gvol);
        inVol = gvol;                                   // en BRUMA FX, el destino Volumen actúa sobre la entrada
        grainsNow = clampf (q.grains + gmd[dstGrains], 0.0f, 1.0f);
        echoNow = clampf (q.echo + gmd[dstEcho], 0.0f, 1.0f);

        if (hasInput) updateInputRack (gmd);

        // ---- por voz ----
        for (auto& v : voices)
        {
            if (! v.active) continue;
            v.driftRaw = v.drift.tick();
            const float dr = v.driftRaw * q.drift;
            float md[kNumDst]; evalMatrix (&v, md, v.vcaMul);

            // afinación: deriva + tolerancia del VCO + error 1V/oct + calentamiento + matriz
            const float octs = ((float) v.note - 57.0f) / 12.0f;
            const float cents = v.tol.cents * (0.35f + 0.65f * q.drift) + v.tol.track * octs * octs * (octs < 0 ? -1.0f : 1.0f)
                              - (1.0f - warm) * 7.0f;
            // modulación de afinación: con ESCALA activa se cuantiza al modo (como un cuantizador de rack)
            float pm = md[dstPitch] * 12.0f;
            if (q.quantMod > 0.5f && std::fabs (pm) > 1e-3f)
                pm = (q.scaleMode > 0 ? quantizeToScale ((float) v.note + pm, q.scaleRoot, q.scaleMode)
                                      : std::round ((float) v.note + pm)) - (float) v.note;
            v.pitchMul = std::exp2 ((dr * 0.18f + cents * 0.01f + pm + bendSemis) / 12.0f);

            v.foldNow = clampf (q.fold + dr * 0.25f + modWheel * 0.3f + md[dstFold], 0.0f, 1.0f);
            v.thickNow = clampf (q.thick + md[dstThick], 0.0f, 1.0f);
            v.fmNow = clampf (q.fm + md[dstFM], 0.0f, 1.0f);
            v.xmodNow = clampf (q.xmod + md[dstXMod], 0.0f, 1.0f);
            v.texNow = clampf (q.texture + md[dstTexture], 0.0f, 1.0f);
            v.panNow = clampf (v.pan * q.width + md[dstPan], -1.0f, 1.0f);
            v.dustProb = dens * std::pow (2.0f, md[dstDust] * 4.0f) / sr * (0.6f + 0.4f * (1.0f + dr));

            const float cents2 = 16.0f * std::max (v.thickNow, v.fmNow * 0.5f) * (0.85f + 0.3f * dr);
            v.detA = std::pow (2.0f, -cents2 / 1200.0f);
            v.detB = std::pow (2.0f, (cents2 * 1.07f) / 1200.0f);

            v.twistLfo += kTwoPi * v.twistRate * (1.0f + 0.6f * q.drift) * (float) kCtrl / sr;
            if (v.twistLfo > kTwoPi) v.twistLfo -= kTwoPi;
            const float sweep = clampf (0.5f + 0.38f * std::sin (v.twistLfo) + 0.25f * dr + 0.2f * modWheel
                                        + 0.15f * (v.env - 0.5f) + 0.35f * pulseVal + 0.6f * md[dstTwist], 0.0f, 1.0f);
            if (q.twist > 0.001f)
            {
                const float tHz = 450.0f * std::exp2 (sweep * 2.5f);
                v.twistL.set (tHz, 2.2f, sr);
                v.twistR.set (tHz * 1.12f, 2.2f, sr);
            }

            // LPG: ladder. El corte sigue a la envolvente (vactrol) y a la tolerancia de la tarjeta
            const float c = clampf (q.tone * (0.22f + 0.78f * v.env) + v.vel * 0.08f + dr * 0.12f + modWheel * 0.3f
                                    + pulseVal * 0.3f + v.tol.cut - (1.0f - warm) * 0.03f + md[dstTone] * 0.5f, 0.0f, 1.0f);
            v.cutHz = 70.0f * std::exp2 (c * 9.0f);
            const float reso = clampf (q.reso + md[dstReso], 0.0f, 1.0f);
            const float newK = 4.25f * reso * std::sqrt (reso);
            if (std::fabs (newK - v.ladL.k) > 1e-6f) { v.ladL.k = v.ladR.k = newK; v.ladL.setG (v.ladL.g); v.ladR.setG (v.ladR.g); }  // 'den' depende de k
            v.gTarget = kPi * clampf (v.cutHz, 10.0f, sr * 0.43f) / sr;     // ángulo; g = tan(ángulo)


            if (v.texNow <= 0.001f) continue;
            // "Polvo en escala": los 4 resonadores forman el acorde del modo (1-3-5-7) sobre la nota tocada
            // (si la nota está fuera del modo, el acorde se construye sobre la nota del modo más cercana)
            float chord[Voice::kRes];
            const bool inScale = q.dustScale > 0.5f && q.scaleMode > 0;
            float base = v.freq * 2.0f;
            if (inScale) base *= std::exp2 ((quantizeToScale ((float) v.note, q.scaleRoot, q.scaleMode) - (float) v.note) / 12.0f);
            while (base < 140.0f) base *= 2.0f;
            for (int k = 0; k < Voice::kRes; ++k)
                chord[k] = inScale ? std::exp2 ((scaleDegreeFrom ((float) v.note, 2 * k, q.scaleRoot, q.scaleMode)
                                                 - quantizeToScale ((float) v.note, q.scaleRoot, q.scaleMode)) / 12.0f)
                                    * (1.0f + 0.01f * q.inharm * (float) k)
                                   : ratios[k];
            for (int k = 0; k < Voice::kRes; ++k)
            {
                const float f = base * chord[k] * std::exp2 (dr * 0.06f * (float) (k + 1));
                v.resOn[k] = f < sr * 0.42f ? 1.0f : 0.0f;
                const float Qk = ringQ * (1.0f - 0.12f * (float) k);
                v.res[k].set (std::min (f, sr * 0.42f), Qk, sr);
                // Energía: un resonador de pico unidad deja pasar sum(h^2) ~ pi*B/sr (B = f/Q). La excitación es
                // ruido de impulsos (prob. p por muestra, var. A2) + aire (var. s2). Ganancia para un RMS objetivo,
                // limitada para que un impulso aislado no pase de ~0.9 de pico (polvo muy disperso = clics nítidos).
                const float wb = kPi * std::min (f, sr * 0.42f) / Qk / sr;
                const float excVar = v.dustProb * 0.26f + airVar + 1e-9f;
                const float gRms = 0.22f / std::sqrt (excVar * wb);
                const float gPeak = 0.9f / (0.88f * 2.0f * wb);
                v.resGain[k] = std::min (gRms, gPeak);
            }
        }
    }

    void updateInputRack (const float gmd[kNumDst])
    {
        const int rn = rootNote (q.root);
        const float base = mtof ((float) rn) * 2.0f;
        static const float chordRatios[4] = { 1.0f, 1.5f, 2.0f, 2.99661f };
        const bool inScale = q.scaleMode > 0;
        for (int k = 0; k < 4; ++k)
        {
            // con ESCALA: acorde del modo (1-3-5-7) sobre la raíz ajustada a la escala; sin ella: quinta + octavas
            const float r = inScale
                ? std::exp2 ((scaleDegreeFrom ((float) rn, 2 * k, q.scaleRoot, q.scaleMode) - (float) rn) / 12.0f)
                : chordRatios[k] * std::pow (ratios[k] / (float) (k + 1), 0.7f);
            const float f = std::min (base * r, sr * 0.42f);
            inRack.resL[k].set (f, ringQ, sr);
            inRack.resR[k].set (f * 1.003f, ringQ, sr);
        }
        const float c = clampf (q.tone + pulseVal * 0.35f + inRack.env * 0.15f + gmd[dstTone] * 0.5f, 0.0f, 1.0f);
        const float hz = 70.0f * std::pow (2.0f, c * 9.0f);
        const float reso = clampf (q.reso + gmd[dstReso], 0.0f, 1.0f);
        inRack.ladL.set (hz, reso, sr); inRack.ladR.set (hz * 1.03f, reso, sr);
        const float sweep = clampf (0.5f + 0.4f * pulseVal + 0.3f * inRack.env + 0.6f * gmd[dstTwist], 0.0f, 1.0f);
        const float th = 450.0f * std::pow (2.0f, sweep * 2.5f);
        inRack.twL.set (th, 2.2f, sr); inRack.twR.set (th * 1.12f, 2.2f, sr);
        inTexGain = 1.2f * std::sqrt (ringQ / 20.0f) * 0.6f + 0.4f;
        inTwistGain = q.twist * (0.6f + 2.4f * q.twist) * 0.9f;
        inTexNow = clampf (q.texture + gmd[dstTexture], 0.0f, 1.0f);
    }
    float inTexNow = 0;

    inline void renderInput (float xl, float xr, float& outL, float& outR)
    {
        auto& r = inRack;
        const float a = 0.5f * (std::fabs (xl) + std::fabs (xr));
        r.env += (a > r.env ? r.atk : r.rel) * (a - r.env);

        // el ladder trabaja con la entrada; tono=1 y reso=0 -> casi transparente
        float yl = r.ladL.process (xl), yr = r.ladR.process (xr);
        yl *= (1.0f - 0.6f * inTexNow); yr *= (1.0f - 0.6f * inTexNow);

        if (inTexNow > 0.001f)
        {
            float rl = 0, rr = 0;
            for (int k = 0; k < 4; ++k)
            {
                const float w = k == 0 ? 1.0f : (k == 1 ? 0.8f : (k == 2 ? 0.6f : 0.45f));
                rl += r.resL[k].bandNorm (xl) * w;
                rr += r.resR[k].bandNorm (xr) * w;
            }
            yl += fastTanh (rl * inTexGain) * inTexNow;
            yr += fastTanh (rr * inTexGain) * inTexNow;
        }
        if (inTwistGain > 0.0001f)
        {
            yl += r.softL.lp (r.twL.bandNorm (fastTanh (xl * 3.0f))) * inTwistGain;
            yr += r.softR.lp (r.twR.bandNorm (fastTanh (xr * 3.0f))) * inTwistGain;
        }
        outL += yl; outR += yr;
    }

    // Una muestra de oscilador (a la tasa interna, normal o x2)
    inline void oscStep (Voice& v, float inc, float& bL, float& bR, float pl, float pr)
    {
        v.phase += inc; if (v.phase >= 1.0) v.phase -= 1.0;
        v.subPhase += 0.5 * inc; if (v.subPhase >= 1.0) v.subPhase -= 1.0;

        const float s = sin2pi01 ((float) v.phase);
        v.lastS = s;
        float osc = s;
        if (v.foldNow > 0.001f)
        {
            const float folded = sin2pi (0.25f * (1.0f + 6.5f * v.foldNow) * s);
            osc += std::min (1.0f, v.foldNow * 3.0f) * (folded - s);
        }
        const float subS = q.sub > 0.001f ? sin2pi01 ((float) v.subPhase) : 0.0f;
        const float body = osc * (1.0f - 0.45f * q.sub) + subS * q.sub;

        float layL = 0, layR = 0;
        const float layAmt = std::max (v.thickNow, v.fmNow);
        if (layAmt > 0.001f)
        {
            // FM lineal through-zero: el seno principal modula la frecuencia de las capas (puede invertirse)
            const float fmMul = 1.0f + v.fmNow * 3.0f * s;
            v.phA += inc * v.detA * fmMul; v.phA -= fastFloorD (v.phA);
            v.phB += inc * v.detB * fmMul; v.phB -= fastFloorD (v.phB);
            const float pdAmt = 0.55f + 0.35f * v.thickNow;
            const float a = (float) v.phA, b = (float) v.phB;
            constexpr float inv2pi = 1.0f / kTwoPi;
            layL = sin2pi (a + pdAmt * inv2pi * sin2pi01 (a)) * layAmt * 0.75f;
            layR = sin2pi (b + pdAmt * inv2pi * sin2pi01 (b)) * layAmt * 0.75f;
        }
        // saturación op-amp: más dura cuanto más fuerte se toca
        const float d = 0.45f + 0.65f * v.vel;   // 0.45 (suave) .. 1.1 (empuja el op-amp)
        bL = opamp ((body * pl * 2.0f + layL) * 0.5f, d) * 2.0f;
        bR = opamp ((body * pr * 2.0f + layR) * 0.5f, d) * 2.0f;
    }

    inline void renderVoice (Voice& v, float& outL, float& outR)
    {
        // ---- envolvente vactrol (velocidad propia de cada LDR) ----
        const float dc = decCoef * v.tol.vac;
        if (v.stage == 0)
        {
            v.env += atkCoef * (1.25f - v.env);
            if (v.env >= 1.0f) { v.env = 1.0f; v.stage = 1; }
        }
        else if (v.stage == 1) v.env += dc * (q.sustain - v.env);
        else v.env -= dc * v.env * (0.35f + v.env);

        if (! v.gate && v.stage == 2 && v.env < 2e-5f) { v.active = false; return; }

        v.freq += glideCoef * (v.targetFreq - v.freq);
        const float pe = v.pitchEnv; v.pitchEnv *= punchDecay;
        const float f = v.freq * v.pitchMul * ((punchSemis > 0 && pe > 1e-4f) ? fastExp2 (pe * pe * punchSemis / 12.0f) : 1.0f);

        const float pl = 0.5f * (1.0f - v.panNow), pr = 0.5f * (1.0f + v.panNow);
        float bodyL, bodyR;
        if (oversample)
        {
            float l0, r0, l1, r1;
            const float inc = f / (2.0f * sr);
            oscStep (v, inc, l0, r0, pl, pr);
            oscStep (v, inc, l1, r1, pl, pr);
            bodyL = v.decL.process (l0, l1);
            bodyR = v.decR.process (r0, r1);
        }
        else oscStep (v, f / sr, bodyL, bodyR, pl, pr);

        // ---- polvo / resonadores ----
        const float noiseAir = v.airLp.lp (v.rng.bi()) * airAmt;
        float imp = 0.0f;
        if (v.rng.uni() < v.dustProb) imp = v.rng.bi() * (0.4f + 0.6f * v.vel);
        float tL = 0, tR = 0;
        if (v.texNow > 0.001f)
        {
            const float exc = noiseAir + imp + (bodyL + bodyR) * 0.002f;
            tL += v.res[0].bandNorm (exc) * v.resOn[0] * v.resGain[0];
            tR += v.res[1].bandNorm (exc) * v.resOn[1] * v.resGain[1];
            tL += v.res[2].bandNorm (exc) * v.resOn[2] * v.resGain[2] * 0.8f;
            tR += v.res[3].bandNorm (exc) * v.resOn[3] * v.resGain[3] * 0.7f;
            tL = fastTanh (tL); tR = fastTanh (tR);      // techo suave para picos de impulsos
        }
        const float air = noiseAir * 0.5f + imp * 0.06f;

        // crosstalk + offset DC de la tarjeta (EDAD)
        const float bleed = lastMix * q.age * 0.004f + v.tol.dc * q.age;
        const float bodyAmt = 1.0f - 0.75f * v.texNow;
        const float inL = bodyL * bodyAmt + (tL + air) * v.texNow + bleed;
        const float inR = bodyR * bodyAmt + (tR + air) * v.texNow + bleed;

        // ---- LADDER: corte con rampa por muestra (sin escalones) + X-MOD a velocidad de audio ----
        // (gTarget/gNow son ángulos pi*fc/sr; el coeficiente del filtro es tan(ángulo))
        const bool ramp = std::fabs (v.gTarget - v.gNow) > 1e-4f * v.gTarget;
        if (ramp) v.gNow += (v.gTarget - v.gNow) * 0.12f;
        if (v.xmodNow > 0.001f)
        {
            const float x = std::min (v.gNow * fastExp2 (v.xmodNow * 3.0f * v.lastS), 1.35f);
            v.ladL.setG (fastTan (x));
            v.ladR.setG (fastTan (std::min (x * 1.03f, 1.35f)));
            v.xmodWasOn = true;
        }
        else if (ramp || v.xmodWasOn)
        {
            v.ladL.setG (fastTan (v.gNow));
            v.ladR.setG (fastTan (std::min (v.gNow * 1.03f, 1.35f)));
            v.xmodWasOn = false;
        }
        float oL = v.ladL.process (inL), oR = v.ladR.process (inR);

        // ---- TORSIÓN en paralelo (solo VCA) ----
        if (q.twist > 0.001f)
        {
            const float g = q.twist * (0.6f + 2.4f * q.twist) * 1.5f;
            oL += v.twistSoftL.lp (v.twistL.bandNorm (fastTanh (bodyL * 3.5f))) * g;
            oR += v.twistSoftR.lp (v.twistR.bandNorm (fastTanh (bodyR * 3.5f))) * g;
        }

        v.vcaSm += vcaSmooth * (v.vcaMul - v.vcaSm);     // VCA modulado sin escalones (sin clics)
        const float amp = v.env * std::sqrt (v.env) * (0.35f + 0.65f * v.vel) * 0.40f * v.tol.gain * v.vcaSm;
        outL += oL * amp;
        outR += oR * amp;
    }
};

} // namespace bruma
