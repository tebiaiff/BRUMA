#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "BrumaEngine.h"

// BRUMA_FX = 1 compila la versión de efecto de audio (mismo rack, entrada de audio, sin MIDI)
#ifndef BRUMA_FX
 #define BRUMA_FX 0
#endif

struct BrumaParamDef
{
    const char* id;
    const char* name;
    float bruma::Params::* member;
};

// Parámetros continuos 0..1
inline const std::vector<BrumaParamDef>& brumaParamDefs()
{
    using P = bruma::Params;
    static const std::vector<BrumaParamDef> defs = {
        { "glide",     "Glide",      &P::glide },
        { "punch",     "Golpe",      &P::punch },
        { "fold",      "Pliegue",    &P::fold },
        { "sub",       "Sub",        &P::sub },
        { "thick",     "Grosor",     &P::thick },
        { "twist",     "Torsión",    &P::twist },
        { "fm",        "FM",         &P::fm },
        { "xmod",      "X-Mod",      &P::xmod },
        { "texture",   "Textura",    &P::texture },
        { "dust",      "Polvo",      &P::dust },
        { "ring",      "Resonancia", &P::ring },
        { "inharm",    "Metal",      &P::inharm },
        { "air",       "Aire",       &P::air },
        { "attack",    "Ataque",     &P::attack },
        { "decay",     "Caída",      &P::decay },
        { "sustain",   "Sostén",     &P::sustain },
        { "tone",      "Tono",       &P::tone },
        { "reso",      "Reso",       &P::reso },
        { "drift",     "Deriva",     &P::drift },
        { "width",     "Ancho",      &P::width },
        { "pulse",     "Pulso",      &P::pulse },
        { "grains",    "Granos",     &P::grains },
        { "grainSize", "Tamaño",     &P::grainSize },
        { "spray",     "Dispersión", &P::spray },
        { "echo",      "Eco",        &P::echo },
        { "dub",       "Dub",        &P::dub },
        { "murk",      "Turbio",     &P::murk },
        { "haze",      "Bruma",      &P::haze },
        { "space",     "Espacio",    &P::space },
        { "breath",    "Respiro",    &P::breath },
        { "drive",     "Drive",      &P::drive },
        { "output",    "Volumen",    &P::output },
        { "age",       "Edad",       &P::age },
        { "shSlew",    "Slew",       &P::shSlew },
        { "trigProb",  "Prob.",      &P::trigProb },
        { "fRise",     "Subida",     &P::fRise },
        { "fFall",     "Bajada",     &P::fFall },
        { "root",      "Raíz",       &P::root },
        { "dry",       "Seco",       &P::dry },
        { "mCharacter","Carácter",   &P::mCharacter },
        { "mMotion",   "Movimiento", &P::mMotion },
        { "mSpace",    "Espacio",    &P::mSpace },
        { "mTexture",  "Textura",    &P::mTexture },
    };
    return defs;
}

// Parámetros de elección (índice entero)
struct BrumaChoiceDef { const char* id; const char* name; int bruma::Params::* member; const char* const* names; int count; };
inline const std::vector<BrumaChoiceDef>& brumaChoiceDefs()
{
    using P = bruma::Params;
    static const std::vector<BrumaChoiceDef> defs = {
        { "echoDiv",   "Eco Tiempo",      &P::echoDiv,   bruma::kEchoDivNames,    bruma::kNumEchoDivs },
        { "pulseDiv",  "Pulso Tiempo",    &P::pulseDiv,  bruma::kPulseDivNames,   bruma::kNumPulseDivs },
        { "shDiv",     "S&H Reloj",       &P::shDiv,     bruma::kPulseDivNames,   bruma::kNumPulseDivs },
        { "trigDiv",   "Disparo Reloj",   &P::trigDiv,   bruma::kPulseDivNames,   bruma::kNumPulseDivs },
        { "trigLogic", "Disparo Lógica",  &P::trigLogic, bruma::kTrigLogicNames,  bruma::kNumTrigLogic },
        { "scaleRoot", "Escala Tónica",   &P::scaleRoot, bruma::kNoteNames,       12 },
        { "scaleMode", "Escala Modo",     &P::scaleMode, bruma::kScaleNames,      bruma::kNumScales },
    };
    return defs;
}

// Interruptores (0/1 guardados como float en Params)
struct BrumaBoolDef { const char* id; const char* name; float bruma::Params::* member; };
inline const std::vector<BrumaBoolDef>& brumaBoolDefs()
{
    using P = bruma::Params;
    static const std::vector<BrumaBoolDef> defs = {
        { "mono",      "Mono",            &P::mono },
        { "snapMidi",  "Ajustar MIDI",    &P::snapMidi },
        { "quantMod",  "Cuantizar mod",   &P::quantMod },
        { "dustScale", "Polvo en escala", &P::dustScale },
    };
    return defs;
}

inline juce::String slotId (const char* what, int i) { return juce::String (what) + juce::String (i + 1); }

class BrumaProcessor : public juce::AudioProcessor
{
public:
    BrumaProcessor();
    ~BrumaProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    using AudioProcessor::processBlock;     // la versión double usa la implementación por defecto de JUCE
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return BRUMA_FX ? "BRUMA FX" : "BRUMA"; }
    bool acceptsMidi() const override { return ! BRUMA_FX; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 20.0; }

    int getNumPrograms() override { return (int) presets.size(); }
    int getCurrentProgram() override { return currentProgram; }
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    juce::AudioProcessorValueTreeState apvts;

private:
    static BusesProperties makeBuses();
    void pullParams();
    void handleMidi (const juce::MidiMessage& m);

    bruma::Engine engine;
    std::vector<bruma::Preset> presets;
    int currentProgram = 0;
    std::vector<std::pair<std::atomic<float>*, float bruma::Params::*>> floatPtrs;
    std::vector<std::pair<std::atomic<float>*, int bruma::Params::*>> choicePtrs;
    std::atomic<float>* srcPtrs[bruma::kSlots] = {};
    std::atomic<float>* dstPtrs[bruma::kSlots] = {};
    std::atomic<float>* amtPtrs[bruma::kSlots] = {};
    std::vector<std::pair<std::atomic<float>*, float bruma::Params::*>> boolPtrs;
    std::atomic<float>* hqParam = nullptr;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BrumaProcessor)
};
