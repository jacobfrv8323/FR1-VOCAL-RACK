#include "PluginProcessor.h"
#include "PluginEditor.h"

FR1VocalRackProcessor::FR1VocalRackProcessor()
    : AudioProcessor (BusesProperties()
                        .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                        .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMETERS", fr1::createParameterLayout())
{
    // Cachear punteros: nada de búsquedas por string en el hilo de audio
    for (int i = 0; i < fr1::kNumParams; ++i)
        rawParams[static_cast<size_t> (i)] = apvts.getRawParameterValue (fr1::kParamIds[i]);
}

void FR1VocalRackProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    chain.prepare (sampleRate, samplesPerBlock);
}

bool FR1VocalRackProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    return layouts.getMainInputChannelSet()  == juce::AudioChannelSet::stereo()
        && layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

fr1::Snapshot FR1VocalRackProcessor::makeSnapshot()
{
    using P = fr1::P;
    fr1::Snapshot s;

    s.masterOn = param (P::in) > 0.5f && param (P::bypass) < 0.5f;
    s.trimDb   = param (P::trim);

    s.modOn[fr1::kPre]   = param (P::preOn)  > 0.5f;
    s.modOn[fr1::kComp1] = param (P::c1On)   > 0.5f;
    s.modOn[fr1::kGate]  = param (P::gateOn) > 0.5f;
    s.modOn[fr1::kEq]    = param (P::eqOn)   > 0.5f;
    s.modOn[fr1::kComp2] = param (P::c2On)   > 0.5f;
    s.modOn[fr1::kDmhb]  = param (P::dmOn)   > 0.5f;
    s.modOn[fr1::kFx]    = param (P::fxOn)   > 0.5f;

    s.preGainDb = param (P::preGain);
    s.preMic    = param (P::preMic)  > 0.5f;
    s.preHF     = param (P::preHF);
    s.preMF     = param (P::preMF);
    s.preLF     = param (P::preLF);
    s.preHpf    = static_cast<int> (param (P::preHpf));
    s.prePhase  = param (P::prePhase) > 0.5f;
    s.preTone   = param (P::preEql)   > 0.5f;

    s.gateThr   = param (P::gateThr);
    s.gateRange = param (P::gateRange);
    s.gateAtt   = param (P::gateAtt);
    s.gateRel   = param (P::gateRel);

    s.c1 = fr1::CompSettings { param (P::c1In), param (P::c1Att), param (P::c1Rel),
                               param (P::c1Out), static_cast<int> (param (P::c1Ratio)) };
    s.c2 = fr1::CompSettings { param (P::c2In), param (P::c2Att), param (P::c2Rel),
                               param (P::c2Out), static_cast<int> (param (P::c2Ratio)) };

    s.eqCurve = param (P::eqIn) > 0.5f;
    for (int b = 0; b < 10; ++b)
        s.eqGain[static_cast<size_t> (b)] = param (static_cast<P> (static_cast<int> (P::eqB0) + b));

    s.deess  = param (P::dmDeess);
    s.muddy  = param (P::dmMuddy);
    s.harsh  = param (P::dmHarsh);
    s.bright = param (P::dmBright);

    s.bpmSync  = param (P::fxBpm) > 0.5f;
    s.delTime  = param (P::fxDelTime);
    s.delFb    = param (P::fxDelFb);
    s.delMix   = param (P::fxDelMix);
    s.delDuck  = param (P::fxDelDuck);
    s.revType  = static_cast<int> (param (P::fxRevType));
    s.revDecay = param (P::fxRevDecay);
    s.revDamp  = param (P::fxRevDamp);
    s.revMix   = param (P::fxRevMix);
    s.revDuckAmt = param (P::fxRevDuck);

    // Tempo del host (opcional, solo lectura)
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
            if (auto bpm = pos->getBpm())
                if (*bpm > 20.0 && *bpm < 300.0)
                    s.hostBpm = static_cast<float> (*bpm);

    return s;
}

void FR1VocalRackProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    for (int ch = getTotalNumInputChannels(); ch < getTotalNumOutputChannels(); ++ch)
        buffer.clear (ch, 0, buffer.getNumSamples());

    const auto snap = makeSnapshot();
    chain.process (buffer, snap);

    vuDbOut.store   (chain.getVuDb(),        std::memory_order_relaxed);
    gateGrOut.store (chain.getGateGrDb(),    std::memory_order_relaxed);
    c1GrOut.store   (chain.getComp1GrDb(),   std::memory_order_relaxed);
    c2GrOut.store   (chain.getComp2GrDb(),   std::memory_order_relaxed);
}

juce::AudioProcessorEditor* FR1VocalRackProcessor::createEditor()
{
    return new FR1VocalRackEditor (*this);
}

void FR1VocalRackProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml (state.createXml());
    copyXmlToBinary (*xml, destData);
}

void FR1VocalRackProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xml (getXmlFromBinary (data, sizeInBytes));
    if (xml != nullptr && xml->hasTagName (apvts.state.getType()))
        apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

//==============================================================================
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new FR1VocalRackProcessor();
}
