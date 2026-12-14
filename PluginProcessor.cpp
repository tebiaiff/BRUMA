#include "PluginProcessor.h"
#include "PluginEditor.h"

juce::AudioProcessor::BusesProperties BrumaProcessor::makeBuses()
{
   #if BRUMA_FX
    return BusesProperties()
        .withInput ("Input", juce::AudioChannelSet::stereo(), true)
        .withOutput ("Output", juce::AudioChannelSet::stereo(), true);
   #else
    return BusesProperties()
        .withOutput ("Output", juce::AudioChannelSet::stereo(), true);
   #endif
}

static bruma::Params defaultParams() { return BRUMA_FX ? bruma::fxPresets().front().p : bruma::Params{}; }

BrumaProcessor::BrumaProcessor()
    : AudioProcessor (makeBuses()),
      apvts (*this, nullptr, "BRUMA", createLayout()),
      presets (BRUMA_FX ? bruma::fxPresets() : bruma::factoryPresets())
{
    for (auto& d : brumaParamDefs()) floatPtrs.push_back ({ apvts.getRawParameterValue (d.id), d.member });
    for (auto& d : brumaChoiceDefs()) choicePtrs.push_back ({ apvts.getRawParameterValue (d.id), d.member });
    for (int i = 0; i < bruma::kSlots; ++i)
    {
        srcPtrs[i] = apvts.getRawParameterValue (slotId ("mSrc", i));
        dstPtrs[i] = apvts.getRawParameterValue (slotId ("mDst", i));
        amtPtrs[i] = apvts.getRawParameterValue (slotId ("mAmt", i));
    }
    for (auto& d : brumaBoolDefs()) boolPtrs.push_back ({ apvts.getRawParameterValue (d.id), d.member });
    hqParam = apvts.getRawParameterValue ("hq");
}

juce::AudioProcessorValueTreeState::ParameterLayout BrumaProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    const bruma::Params defaults = defaultParams();

    for (auto& d : brumaBoolDefs())
        layout.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { d.id, 1 }, juce::String::fromUTF8 (d.name), defaults.*(d.member) > 0.5f));
    layout.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "hq", 1 }, "Calidad x2", true));

    for (auto& d : brumaParamDefs())
    {
        std::function<juce::String (float, int)> toText = [] (float v, int) { return juce::String (juce::roundToInt (v * 100.0f)) + "%"; };
        if (juce::String (d.id) == "root")
            toText = [] (float v, int) { return juce::MidiMessage::getMidiNoteName (bruma::rootNote (v), true, true, 3); };
        layout.add (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { d.id, 1 }, juce::String::fromUTF8 (d.name),
            juce::NormalisableRange<float> (0.0f, 1.0f), defaults.*(d.member),
            juce::AudioParameterFloatAttributes().withStringFromValueFunction (toText)));
    }

    for (auto& d : brumaChoiceDefs())
    {
        juce::StringArray names;
        for (int i = 0; i < d.count; ++i) names.add (juce::String::fromUTF8 (d.names[i]));
        layout.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { d.id, 1 }, juce::String::fromUTF8 (d.name), names, defaults.*(d.member)));
    }

    juce::StringArray srcNames, dstNames;
    for (int i = 0; i < bruma::kNumSrc; ++i) srcNames.add (juce::String::fromUTF8 (bruma::kModSrcNames[i]));
    for (int i = 0; i < bruma::kNumDst; ++i) dstNames.add (juce::String::fromUTF8 (bruma::kModDstNames[i]));
    for (int i = 0; i < bruma::kSlots; ++i)
    {
        const juce::String n = "Mod " + juce::String (i + 1) + " ";
        layout.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { slotId ("mSrc", i), 1 }, n + "Fuente", srcNames, defaults.mSrc[i]));
        layout.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { slotId ("mDst", i), 1 }, n + "Destino", dstNames, defaults.mDst[i]));
        layout.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { slotId ("mAmt", i), 1 }, n + "Cantidad",
            juce::NormalisableRange<float> (-1.0f, 1.0f), defaults.mAmt[i],
            juce::AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return juce::String (juce::roundToInt (v * 100.0f)) + "%"; })));
    }
    return layout;
}

bool BrumaProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::stereo() && out != juce::AudioChannelSet::mono()) return false;
   #if BRUMA_FX
    const auto& in = layouts.getMainInputChannelSet();
    if (in != juce::AudioChannelSet::stereo() && in != juce::AudioChannelSet::mono()) return false;
   #endif
    return true;
}

void BrumaProcessor::prepareToPlay (double sampleRate, int)
{
    pullParams();
    engine.prepare (sampleRate);
}

void BrumaProcessor::pullParams()
{
    auto& p = engine.p;
    for (auto& [ptr, member] : floatPtrs) p.*member = ptr->load();
    for (auto& [ptr, member] : choicePtrs) p.*member = (int) ptr->load();
    for (int i = 0; i < bruma::kSlots; ++i)
    {
        p.mSrc[i] = (int) srcPtrs[i]->load();
        p.mDst[i] = (int) dstPtrs[i]->load();
        p.mAmt[i] = amtPtrs[i]->load();
    }
    for (auto& [ptr, member] : boolPtrs) p.*member = ptr->load() > 0.5f ? 1.0f : 0.0f;
    engine.oversample = hqParam->load() > 0.5f;
}

void BrumaProcessor::handleMidi (const juce::MidiMessage& m)
{
    if (m.isNoteOn()) engine.noteOn (m.getNoteNumber(), m.getFloatVelocity());
    else if (m.isNoteOff()) engine.noteOff (m.getNoteNumber());
    else if (m.isAllNotesOff() || m.isAllSoundOff()) engine.allNotesOff();
    else if (m.isPitchWheel()) engine.setPitchBend ((float) (m.getPitchWheelValue() - 8192) / 8192.0f);
    else if (m.isChannelPressure()) engine.setPressure ((float) m.getChannelPressureValue() / 127.0f);
    else if (m.isAftertouch()) engine.setPressure ((float) m.getAfterTouchValue() / 127.0f);
    else if (m.isController() && m.getControllerNumber() == 1) engine.setModWheel ((float) m.getControllerValue() / 127.0f);
    else if (m.isSustainPedalOn()) engine.setSustain (true);
    else if (m.isSustainPedalOff()) engine.setSustain (false);
}

void BrumaProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    pullParams();

    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            if (auto bpm = pos->getBpm()) engine.setTempo (*bpm);
            if (pos->getIsPlaying())
                if (auto ppq = pos->getPpqPosition()) engine.syncPulse (*ppq);
        }

    const int numSamples = buffer.getNumSamples();
    const int numIn = getTotalNumInputChannels();
    for (int ch = numIn; ch < buffer.getNumChannels(); ++ch) buffer.clear (ch, 0, numSamples);

    float* L = buffer.getWritePointer (0);
    float* R = buffer.getNumChannels() > 1 ? buffer.getWritePointer (1) : nullptr;
    juce::HeapBlock<float> tmpR;
    if (R == nullptr) { tmpR.allocate ((size_t) numSamples, true); R = tmpR.get(); }

   #if BRUMA_FX
    // El motor lee la entrada de la muestra i antes de escribir la salida i: puede ser in-place.
    const float* inL = L;
    const float* inR = (numIn > 1 && buffer.getNumChannels() > 1) ? R : L;
    engine.process (L, R, numSamples, inL, inR);
    midi.clear();
   #else
    buffer.clear();
    int pos = 0;
    for (const auto meta : midi)
    {
        const int t = juce::jlimit (0, numSamples, meta.samplePosition);
        if (t > pos) { engine.process (L + pos, R + pos, t - pos); pos = t; }
        handleMidi (meta.getMessage());
    }
    if (pos < numSamples) engine.process (L + pos, R + pos, numSamples - pos);
   #endif

    if (buffer.getNumChannels() == 1)
        for (int i = 0; i < numSamples; ++i) L[i] = 0.5f * (L[i] + R[i]);
}

void BrumaProcessor::setCurrentProgram (int index)
{
    if (index < 0 || index >= (int) presets.size()) return;
    currentProgram = index;
    const auto& pr = presets[(size_t) index].p;
    auto setNorm = [this] (const juce::String& id, float v) { if (auto* prm = apvts.getParameter (id)) prm->setValueNotifyingHost (v); };
    auto setReal = [this] (const juce::String& id, float v) { if (auto* prm = apvts.getParameter (id)) prm->setValueNotifyingHost (prm->convertTo0to1 (v)); };

    for (auto& d : brumaParamDefs()) setNorm (d.id, pr.*(d.member));
    for (auto& d : brumaChoiceDefs()) setReal (d.id, (float) (pr.*(d.member)));
    for (int i = 0; i < bruma::kSlots; ++i)
    {
        setReal (slotId ("mSrc", i), (float) pr.mSrc[i]);
        setReal (slotId ("mDst", i), (float) pr.mDst[i]);
        setReal (slotId ("mAmt", i), pr.mAmt[i]);
    }
    for (auto& d : brumaBoolDefs()) setNorm (d.id, pr.*(d.member) > 0.5f ? 1.0f : 0.0f);
}

const juce::String BrumaProcessor::getProgramName (int index)
{
    if (index < 0 || index >= (int) presets.size()) return {};
    return juce::String::fromUTF8 (presets[(size_t) index].name);
}

void BrumaProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("program", currentProgram, nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, destData);
}

void BrumaProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto vt = juce::ValueTree::fromXml (*xml);
            currentProgram = vt.getProperty ("program", 0);
            apvts.replaceState (vt);
        }
}

juce::AudioProcessorEditor* BrumaProcessor::createEditor() { return new BrumaEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new BrumaProcessor(); }
