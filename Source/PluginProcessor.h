#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <array>
#include <atomic>
#include "Parameters.h"
#include "dsp/RackModules.h"

class FR1VocalRackProcessor : public juce::AudioProcessor
{
public:
    FR1VocalRackProcessor();
    ~FR1VocalRackProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "FR1-VOCAL RACK"; }
    bool acceptsMidi() const override  { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 3.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    // Acceso público para la UI (APVTS y medidores lock-free)
    juce::AudioProcessorValueTreeState apvts;

    float getVuDb()       const noexcept { return vuDbOut.load (std::memory_order_relaxed); }
    float getGateGrDb()   const noexcept { return gateGrOut.load (std::memory_order_relaxed); }
    float getComp1GrDb()  const noexcept { return c1GrOut.load (std::memory_order_relaxed); }
    float getComp2GrDb()  const noexcept { return c2GrOut.load (std::memory_order_relaxed); }

private:
    float param (fr1::P p) const noexcept
    {
        return rawParams[static_cast<size_t> (p)]->load (std::memory_order_relaxed);
    }
    fr1::Snapshot makeSnapshot();

    std::array<std::atomic<float>*, fr1::kNumParams> rawParams {};
    fr1::RackChain chain;

    std::atomic<float> vuDbOut { -60.0f }, gateGrOut { 0.0f }, c1GrOut { 0.0f }, c2GrOut { 0.0f };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (FR1VocalRackProcessor)
};
