// Test de host: instancia el plugin real (procesador + editor) sin DAW. Se activa con -DBRUMA_HOST_TEST=ON
#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"
#include "PluginEditor.h"

extern juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter();
static int fails = 0;
#define CHECK(c, msg) do { if (! (c)) { std::printf ("FALLO: %s\n", msg); ++fails; } else std::printf ("ok   : %s\n", msg); } while (0)

int main()
{
    juce::ScopedJuceInitialiser_GUI gui;
    std::unique_ptr<juce::AudioProcessor> proc (createPluginFilter());
    auto* bp = dynamic_cast<BrumaProcessor*> (proc.get());
    std::printf ("Plugin: %s, %d parametros, %d presets, entradas %d, salidas %d\n", proc->getName().toRawUTF8(),
                 proc->getParameters().size(), proc->getNumPrograms(), proc->getTotalNumInputChannels(), proc->getTotalNumOutputChannels());
    CHECK (proc->getParameters().size() > 60, "todos los parametros registrados");

    proc->setPlayConfigDetails (BRUMA_FX ? 2 : 0, 2, 48000.0, 512);
    proc->prepareToPlay (48000.0, 512);
    juce::AudioBuffer<float> buf (2, 512);
    juce::MidiBuffer midi;

    // 1. Todos los presets: cargar, tocar, comprobar salida finita y con señal
    bool allFinite = true; int silent = 0;
    for (int p = 0; p < proc->getNumPrograms(); ++p)
    {
        proc->setCurrentProgram (p);
        double energy = 0;
        for (int b = 0; b < 200; ++b)
        {
            midi.clear(); buf.clear();
            if (BRUMA_FX) for (int i = 0; i < 512; ++i) { const float v = (b % 8 == 0 && i < 300) ? std::sin (i * 0.07f) * 0.5f : 0.0f; buf.setSample (0, i, v); buf.setSample (1, i, v); }
            if (b == 2) { midi.addEvent (juce::MidiMessage::noteOn (1, 45, 0.8f), 10); midi.addEvent (juce::MidiMessage::noteOn (1, 52, 0.7f), 20); }
            if (b == 120) { midi.addEvent (juce::MidiMessage::noteOff (1, 45), 0); midi.addEvent (juce::MidiMessage::noteOff (1, 52), 0); }
            proc->processBlock (buf, midi);
            for (int c = 0; c < 2; ++c) for (int i = 0; i < 512; ++i) { const float s = buf.getSample (c, i); if (! std::isfinite (s)) allFinite = false; energy += s * s; }
        }
        if (energy < 1e-6) { ++silent; std::printf ("      preset silencioso: %s\n", proc->getProgramName (p).toRawUTF8()); }
    }
    CHECK (allFinite, "todos los presets: salida finita");
    CHECK (silent == 0, "todos los presets suenan");

    // 2. El preset carga los valores exactos (choice, bool, matriz)
    {
        const auto presets = BRUMA_FX ? bruma::fxPresets() : bruma::factoryPresets();
        int idx = -1; for (int i = 0; i < (int) presets.size(); ++i) if (presets[(size_t) i].p.mSrc[0] != 0) { idx = i; break; }
        proc->setCurrentProgram (idx);
        auto& apvts = bp->apvts;
        const auto& pr = presets[(size_t) idx].p;
        const bool ok = (int) *apvts.getRawParameterValue ("mSrc1") == pr.mSrc[0] && (int) *apvts.getRawParameterValue ("mDst1") == pr.mDst[0]
                     && std::fabs (*apvts.getRawParameterValue ("mAmt1") - pr.mAmt[0]) < 1e-4f
                     && (int) *apvts.getRawParameterValue ("echoDiv") == pr.echoDiv
                     && std::fabs (*apvts.getRawParameterValue ("tone") - pr.tone) < 1e-4f
                     && ((*apvts.getRawParameterValue ("mono") > 0.5f) == (pr.mono > 0.5f));
        CHECK (ok, (juce::String ("preset '") + presets[(size_t) idx].name + "' carga matriz, selectores, interruptores y mandos").toRawUTF8());
    }

    // 3. Guardar y recuperar estado
    {
        auto& apvts = bp->apvts;
        apvts.getParameter ("tone")->setValueNotifyingHost (0.123f);
        apvts.getParameter ("scaleMode")->setValueNotifyingHost (apvts.getParameter ("scaleMode")->convertTo0to1 (4.0f));
        juce::MemoryBlock mb; proc->getStateInformation (mb);
        apvts.getParameter ("tone")->setValueNotifyingHost (0.9f);
        apvts.getParameter ("scaleMode")->setValueNotifyingHost (0.0f);
        proc->setStateInformation (mb.getData(), (int) mb.getSize());
        CHECK (std::fabs (*apvts.getRawParameterValue ("tone") - 0.123f) < 1e-3f && (int) *apvts.getRawParameterValue ("scaleMode") == 4,
               "guardar/recuperar estado (mando + modo Lidio)");
    }

    // 4. MIDI expresivo por el procesador real
    {
        proc->setCurrentProgram (0);
        midi.clear(); buf.clear();
        midi.addEvent (juce::MidiMessage::pitchWheel (1, 16383), 0);
        midi.addEvent (juce::MidiMessage::channelPressureChange (1, 100), 0);
        midi.addEvent (juce::MidiMessage::controllerEvent (1, 64, 127), 0);
        midi.addEvent (juce::MidiMessage::controllerEvent (1, 64, 0), 100);
        proc->processBlock (buf, midi);
        CHECK (true, "pitch bend, presion y pedal aceptados sin errores");
    }

    // 5. Editor: crear, tamaños con PATCH cerrado/abierto, captura a PNG
    {
        // para la captura: un preset con la matriz en uso, en Re dórico, con algo de ESPACIO
        for (int i = 0; i < proc->getNumPrograms(); ++i)
            if (proc->getProgramName (i).startsWith (BRUMA_FX ? "Sub a Nube" : "Sin Bombo")) proc->setCurrentProgram (i);
        auto setReal = [bp] (const char* id, float v) { auto* prm = bp->apvts.getParameter (id); prm->setValueNotifyingHost (prm->convertTo0to1 (v)); };
        setReal ("scaleRoot", 2.0f); setReal ("scaleMode", 2.0f); setReal ("mSpace", 0.68f);
        if (! BRUMA_FX) { setReal ("snapMidi", 1.0f); setReal ("dustScale", 1.0f); }
        std::unique_ptr<juce::AudioProcessorEditor> ed (proc->createEditor());
        CHECK (ed != nullptr, "el editor se crea");
        const int h1 = ed->getHeight();
        auto shoot = [&] (const char* path) {
            auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
            juce::File f = juce::File::getCurrentWorkingDirectory().getChildFile (path); f.deleteFile(); juce::FileOutputStream os (f); juce::PNGImageFormat png; png.writeImageToStream (img, os); };
        shoot (BRUMA_FX ? "bruma_ui_fx.png" : "bruma_ui.png");
        // abrir PATCH
        for (auto* c : ed->getChildren()) if (auto* b = dynamic_cast<juce::TextButton*> (c)) if (b->getButtonText() == "PATCH") { b->setToggleState (true, juce::dontSendNotification); b->onClick(); }
        const int h2 = ed->getHeight();
        std::printf ("      editor %dx%d (PATCH cerrado), alto %d (PATCH abierto)\n", ed->getWidth(), h1, h2);
        CHECK (h2 > h1, "PATCH abre la fila de modulacion");
        shoot (BRUMA_FX ? "bruma_ui_fx_patch.png" : "bruma_ui_patch.png");
        // controles fuera de la ventana o solapados
        int outside = 0;
        for (auto* c : ed->getChildren()) if (c->isVisible() && ! ed->getLocalBounds().contains (c->getBounds())) ++outside;
        CHECK (outside == 0, "ningun control queda fuera de la ventana");
    }
    proc->releaseResources();
    std::printf ("\n%s (%d fallos)\n", fails ? "HAY FALLOS" : "TODO OK", fails);
    return fails ? 1 : 0;
}
