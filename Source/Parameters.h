#pragma once
#include <juce_audio_processors/juce_audio_processors.h>

namespace fr1
{
// Lista maestra: (nombre de enum, ID estable de APVTS).
// No cambies los IDs una vez publicado: rompen las sesiones guardadas.
#define FR1_PARAM_LIST(X) \
    X (in,        "in")        X (bypass,    "bypass")     X (trim,      "trim") \
    X (preOn,     "pre_on")    X (preMic,    "pre_mic")    X (preGain,   "pre_gain") \
    X (preHF,     "pre_hf")    X (preMF,     "pre_mf")     X (preLF,     "pre_lf") \
    X (preHpf,    "pre_hpf")   X (prePhase,  "pre_phase")  X (preEql,    "pre_eql") \
    X (gateOn,    "gate_on")   X (gateThr,   "gate_thr")   X (gateRange, "gate_range") \
    X (gateAtt,   "gate_att")  X (gateRel,   "gate_rel") \
    X (c1On,      "c1_on")     X (c1In,      "c1_in")      X (c1Att,     "c1_att") \
    X (c1Rel,     "c1_rel")    X (c1Out,     "c1_out")     X (c1Ratio,   "c1_ratio") \
    X (eqOn,      "eq_on")     X (eqIn,      "eq_in") \
    X (eqB0, "eq_b0") X (eqB1, "eq_b1") X (eqB2, "eq_b2") X (eqB3, "eq_b3") X (eqB4, "eq_b4") \
    X (eqB5, "eq_b5") X (eqB6, "eq_b6") X (eqB7, "eq_b7") X (eqB8, "eq_b8") X (eqB9, "eq_b9") \
    X (c2On,      "c2_on")     X (c2In,      "c2_in")      X (c2Att,     "c2_att") \
    X (c2Rel,     "c2_rel")    X (c2Out,     "c2_out")     X (c2Ratio,   "c2_ratio") \
    X (dmOn,      "dm_on")     X (dmDeess,   "dm_deess")   X (dmMuddy,   "dm_muddy") \
    X (dmHarsh,   "dm_harsh")  X (dmBright,  "dm_bright") \
    X (fxOn,      "fx_on")     X (fxBpm,     "fx_bpm")     X (fxDelTime, "fx_del_time") \
    X (fxDelFb,   "fx_del_fb") X (fxDelMix,  "fx_del_mix") X (fxDelDuck, "fx_del_duck") \
    X (fxRevType, "fx_rev_type") X (fxRevDecay, "fx_rev_decay") \
    X (fxRevDamp, "fx_rev_damp") X (fxRevMix, "fx_rev_mix") X (fxRevDuck, "fx_rev_duck")

enum class P : int
{
#define FR1_ENUM_ITEM(name, id) name,
    FR1_PARAM_LIST (FR1_ENUM_ITEM)
#undef FR1_ENUM_ITEM
    count
};

constexpr int kNumParams = static_cast<int> (P::count);

inline constexpr const char* kParamIds[] = {
#define FR1_ID_ITEM(name, id) id,
    FR1_PARAM_LIST (FR1_ID_ITEM)
#undef FR1_ID_ITEM
};

inline const char* pid (P p) noexcept { return kParamIds[static_cast<int> (p)]; }

// Opciones de los selectores (ComboBox)
inline const juce::StringArray kHpfChoices   { "OFF", "50 Hz", "80 Hz", "160 Hz", "300 Hz" };
inline const juce::StringArray kRatioChoices { "2:1", "3:1", "4:1" };
inline const juce::StringArray kRevChoices   { "PLATE", "HALL", "ROOM" };

inline juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout layout;

    auto idOf = [] (P p) { return ParameterID { kParamIds[static_cast<int> (p)], 1 }; };

    auto addF = [&] (P p, const char* name, float lo, float hi, float def, float skew = 1.0f)
    {
        layout.add (std::make_unique<AudioParameterFloat> (idOf (p), name,
                    NormalisableRange<float> (lo, hi, 0.0f, skew), def));
    };
    auto addB = [&] (P p, const char* name, bool def)
    {
        layout.add (std::make_unique<AudioParameterBool> (idOf (p), name, def));
    };
    auto addC = [&] (P p, const char* name, const StringArray& choices, int def)
    {
        layout.add (std::make_unique<AudioParameterChoice> (idOf (p), name, choices, def));
    };

    // Header
    addB (P::in,     "IN", true);
    addB (P::bypass, "Bypass", false);
    addF (P::trim,   "Trim", -12.0f, 12.0f, 0.0f);

    // PRE-AMP NF-73 (ganancia 20..60 como en el panel)
    addB (P::preOn,    "Pre-Amp On", true);
    addB (P::preMic,   "Pre Mic (on=MIC, off=LINE)", true);
    addF (P::preGain,  "Pre Gain", 20.0f, 60.0f, 30.0f);
    addF (P::preHF,    "Pre HF", -15.0f, 15.0f, 0.0f);
    addF (P::preMF,    "Pre MF", -15.0f, 15.0f, 0.0f);
    addF (P::preLF,    "Pre LF", -15.0f, 15.0f, 0.0f);
    addC (P::preHpf,   "Pre HPF", kHpfChoices, 0);
    addB (P::prePhase, "Pre Phase", false);
    addB (P::preEql,   "Pre EQ Enable", true);

    // GATE ZF7
    addB (P::gateOn,    "Gate On", true);
    addF (P::gateThr,   "Gate Threshold", -60.0f, 0.0f, -30.0f);
    addF (P::gateRange, "Gate Range", -40.0f, 0.0f, -20.0f);
    addF (P::gateAtt,   "Gate Attack", 0.1f, 10.0f, 1.0f, 0.5f);
    addF (P::gateRel,   "Gate Release", 1.0f, 500.0f, 100.0f, 0.4f);

    // COMP 1 DISCOMP
    addB (P::c1On,    "Comp 1 On", true);
    addF (P::c1In,    "Comp 1 Input", 0.0f, 24.0f, 6.0f);
    addF (P::c1Att,   "Comp 1 Attack", 0.1f, 100.0f, 10.0f, 0.4f);
    addF (P::c1Rel,   "Comp 1 Release", 10.0f, 1000.0f, 150.0f, 0.4f);
    addF (P::c1Out,   "Comp 1 Output", -12.0f, 12.0f, 0.0f);
    addC (P::c1Ratio, "Comp 1 Ratio", kRatioChoices, 0);

    // EQ-10
    addB (P::eqOn, "EQ On", true);
    addB (P::eqIn, "EQ Curve In", true);
    static const char* const eqNames[10] = { "EQ 31 Hz", "EQ 63 Hz", "EQ 125 Hz", "EQ 250 Hz",
                                             "EQ 500 Hz", "EQ 1 kHz", "EQ 2 kHz", "EQ 4 kHz",
                                             "EQ 8 kHz", "EQ 16 kHz" };
    for (int b = 0; b < 10; ++b)
        addF (static_cast<P> (static_cast<int> (P::eqB0) + b), eqNames[b], -12.0f, 12.0f, 0.0f);

    // COMP 2 FA-76
    addB (P::c2On,    "Comp 2 On", true);
    addF (P::c2In,    "Comp 2 Input", 0.0f, 24.0f, 6.0f);
    addF (P::c2Att,   "Comp 2 Attack", 0.1f, 100.0f, 10.0f, 0.4f);
    addF (P::c2Rel,   "Comp 2 Release", 10.0f, 1000.0f, 150.0f, 0.4f);
    addF (P::c2Out,   "Comp 2 Output", -12.0f, 12.0f, 0.0f);
    addC (P::c2Ratio, "Comp 2 Ratio", kRatioChoices, 0);

    // DMHB
    addB (P::dmOn,     "DMHB On", true);
    addF (P::dmDeess,  "De-Ess", 0.0f, 10.0f, 3.0f);
    addF (P::dmMuddy,  "Muddy", 0.0f, 10.0f, 0.0f);
    addF (P::dmHarsh,  "Harshness", 0.0f, 10.0f, 0.0f);
    addF (P::dmBright, "Brightness", 0.0f, 10.0f, 0.0f);

    // TIME FX
    addB (P::fxOn,        "Time FX On", true);
    addB (P::fxBpm,       "BPM Sync", false);
    addF (P::fxDelTime,   "Delay Time", 0.03f, 2.0f, 0.3f, 0.4f);
    addF (P::fxDelFb,     "Delay Feedback", 0.0f, 100.0f, 30.0f);
    addF (P::fxDelMix,    "Delay Mix", 0.0f, 100.0f, 20.0f);
    addF (P::fxDelDuck,   "Delay Duck", 0.0f, 100.0f, 0.0f);
    addC (P::fxRevType,   "Reverb Type", kRevChoices, 0);
    addF (P::fxRevDecay,  "Reverb Decay", 0.0f, 10.0f, 5.0f);
    addF (P::fxRevDamp,   "Reverb Damp", 0.0f, 10.0f, 5.0f);
    addF (P::fxRevMix,    "Reverb Mix", 0.0f, 100.0f, 20.0f);
    addF (P::fxRevDuck,   "Reverb Duck", 0.0f, 10.0f, 0.0f);

    return layout;
}
} // namespace fr1
