#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_dsp/juce_dsp.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace fr1
{

inline constexpr double kPi = 3.14159265358979323846;

inline float dbToLin (float db) noexcept  { return std::pow (10.0f, db * 0.05f); }
inline float linToDb (float lin) noexcept { return 20.0f * std::log10 (std::max (lin, 1.0e-9f)); }
inline float clampf (float v, float lo, float hi) noexcept { return std::min (hi, std::max (lo, v)); }

//==============================================================================
/** Biquad (RBJ). Los coeficientes se calculan sin asignar memoria. */
struct Biquad
{
    double b0 = 1.0, b1 = 0.0, b2 = 0.0, a1 = 0.0, a2 = 0.0;
    double z1 = 0.0, z2 = 0.0;

    void reset() noexcept { z1 = z2 = 0.0; }

    void setPeak (double fs, double f, double q, double gainDb) noexcept
    {
        f = clampHz (fs, f);
        const double A  = std::pow (10.0, gainDb / 40.0);
        const double w0 = 2.0 * kPi * f / fs, cs = std::cos (w0), alpha = std::sin (w0) / (2.0 * q);
        norm (1.0 + alpha / A, 1.0 + alpha * A, -2.0 * cs, 1.0 - alpha * A, -2.0 * cs, 1.0 - alpha / A);
    }

    void setLowShelf (double fs, double f, double gainDb) noexcept
    {
        f = clampHz (fs, f);
        const double A  = std::pow (10.0, gainDb / 40.0);
        const double w0 = 2.0 * kPi * f / fs, cs = std::cos (w0);
        const double alpha = std::sin (w0) / 2.0 * std::sqrt (2.0);
        const double beta  = 2.0 * std::sqrt (A) * alpha;
        norm ((A + 1) + (A - 1) * cs + beta,
              A * ((A + 1) - (A - 1) * cs + beta),
              2.0 * A * ((A - 1) - (A + 1) * cs),
              A * ((A + 1) - (A - 1) * cs - beta),
              -2.0 * ((A - 1) + (A + 1) * cs),
              (A + 1) + (A - 1) * cs - beta);
    }

    void setHighShelf (double fs, double f, double gainDb) noexcept
    {
        f = clampHz (fs, f);
        const double A  = std::pow (10.0, gainDb / 40.0);
        const double w0 = 2.0 * kPi * f / fs, cs = std::cos (w0);
        const double alpha = std::sin (w0) / 2.0 * std::sqrt (2.0);
        const double beta  = 2.0 * std::sqrt (A) * alpha;
        norm ((A + 1) - (A - 1) * cs + beta,
              A * ((A + 1) + (A - 1) * cs + beta),
              -2.0 * A * ((A - 1) + (A + 1) * cs),
              A * ((A + 1) + (A - 1) * cs - beta),
              2.0 * ((A - 1) - (A + 1) * cs),
              (A + 1) - (A - 1) * cs - beta);
    }

    void setHighPass (double fs, double f, double q) noexcept
    {
        f = clampHz (fs, f);
        const double w0 = 2.0 * kPi * f / fs, cs = std::cos (w0), alpha = std::sin (w0) / (2.0 * q);
        norm (1.0 + alpha, (1.0 + cs) / 2.0, -(1.0 + cs), (1.0 + cs) / 2.0, -2.0 * cs, 1.0 - alpha);
    }

    /** Transposed direct form II. */
    float process (float x) noexcept
    {
        const double y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return (float) y;
    }

private:
    static double clampHz (double fs, double f) noexcept { return std::min (f, 0.45 * fs); }

    void norm (double a0, double nb0, double nb1, double nb2, double na1, double na2) noexcept
    {
        const double inv = 1.0 / a0;
        b0 = nb0 * inv; b1 = nb1 * inv; b2 = nb2 * inv;
        a1 = na1 * inv; a2 = na2 * inv;
    }
};

//==============================================================================
// Índices de módulo, en orden de la cadena
inline constexpr int kNumModules = 7;
inline constexpr int kPre = 0, kComp1 = 1, kGate = 2, kEq = 3, kComp2 = 4, kDmhb = 5, kFx = 6;

struct CompSettings
{
    float in, att, rel, out;
    int ratio; // 0=2:1, 1=3:1, 2=4:1
};

/** Foto de todos los parámetros tomada una vez por bloque. */
struct Snapshot
{
    bool  masterOn = true;
    float trimDb   = 0.0f;
    std::array<bool, kNumModules> modOn { true, true, true, true, true, true, true };

    // Pre-amp
    float preGainDb = 20.0f;
    bool  preMic = true;
    float preHF = 0.0f, preMF = 0.0f, preLF = 0.0f;
    int   preHpf = 0;
    bool  prePhase = false, preTone = true;

    // Compresores
    CompSettings c1 { 6.0f, 10.0f, 150.0f, 0.0f, 0 };
    CompSettings c2 { 6.0f, 10.0f, 150.0f, 0.0f, 0 };

    // Gate
    float gateThr = -30.0f, gateRange = -20.0f, gateAtt = 1.0f, gateRel = 100.0f;

    // EQ-10
    bool eqCurve = true;
    std::array<float, 10> eqGain {};

    // DMHB
    float deess = 0.0f, muddy = 0.0f, harsh = 0.0f, bright = 0.0f;

    // TIME FX
    bool  bpmSync = false;
    float hostBpm = 120.0f;
    float delTime = 0.3f, delFb = 30.0f, delMix = 20.0f, delDuck = 0.0f;
    int   revType = 0;
    float revDecay = 5.0f, revDamp = 5.0f, revMix = 20.0f, revDuckAmt = 0.0f;
};

//==============================================================================
/** NF-73: ganancia, tono de 3 bandas, HPF, fase y medidor VU. */
class PreAmp
{
public:
    void prepare (double fs) noexcept
    {
        sr = fs;
        for (auto* arr : { &hpf, &lf, &mf, &hf })
            for (auto& b : *arr) b.reset();
        vuDb = -60.0f;
    }

    void process (juce::AudioBuffer<float>& buf, const Snapshot& s) noexcept
    {
        const int n = buf.getNumSamples(), nch = std::min (buf.getNumChannels(), 2);
        if (n <= 0 || nch <= 0) return;

        const float gain = dbToLin (s.preGainDb + (s.preMic ? 10.0f : 0.0f)) * (s.prePhase ? -1.0f : 1.0f);
        static constexpr float hpfHz[] = { 0.0f, 50.0f, 80.0f, 160.0f, 300.0f };
        const bool hpfOn = s.preHpf > 0 && s.preHpf < 5;

        for (int ch = 0; ch < nch; ++ch)
        {
            if (hpfOn)        hpf[(size_t) ch].setHighPass (sr, hpfHz[s.preHpf], 0.707);
            if (s.preTone)
            {
                lf[(size_t) ch].setLowShelf  (sr, 100.0, s.preLF);
                mf[(size_t) ch].setPeak      (sr, 1000.0, 0.8, s.preMF);
                hf[(size_t) ch].setHighShelf (sr, 8000.0, s.preHF);
            }
        }

        double sumSq = 0.0;
        for (int ch = 0; ch < nch; ++ch)
        {
            float* x = buf.getWritePointer (ch);
            for (int i = 0; i < n; ++i)
            {
                float v = x[i] * gain;
                if (hpfOn)     v = hpf[(size_t) ch].process (v);
                if (s.preTone)
                {
                    v = lf[(size_t) ch].process (v);
                    v = mf[(size_t) ch].process (v);
                    v = hf[(size_t) ch].process (v);
                }
                x[i] = v;
                sumSq += (double) v * (double) v;
            }
        }

        const float rms = (float) std::sqrt (sumSq / (double) (n * nch));
        const float target = linToDb (rms) + 18.0f; // 0 VU = -18 dBFS
        vuDb = vuDb * 0.8f + target * 0.2f;
    }

    float getVuDb() const noexcept { return vuDb; }

private:
    double sr = 44100.0;
    std::array<Biquad, 2> hpf {}, lf {}, mf {}, hf {};
    float vuDb = -60.0f;
};

//==============================================================================
/** ZF7: gate con detector de pico, atenuación máxima (range) y ataque/liberación. */
class NoiseGate
{
public:
    void prepare (double fs) noexcept { sr = fs; gain = 1.0f; env = 0.0f; grDb = 0.0f; }

    void process (juce::AudioBuffer<float>& buf, const Snapshot& s) noexcept
    {
        const int n = buf.getNumSamples(), nch = std::min (buf.getNumChannels(), 2);
        if (n <= 0 || nch <= 0) return;

        const float thr    = dbToLin (s.gateThr);
        const float floorG = dbToLin (s.gateRange);
        const float attC   = std::exp (-1.0f / (float) (std::max (s.gateAtt, 0.01f) * 0.001 * sr));
        const float relC   = std::exp (-1.0f / (float) (std::max (s.gateRel, 1.0f) * 0.001 * sr));
        const float envDecay = std::exp (-1.0f / (float) (0.05 * sr));

        float* x[2] = { nullptr, nullptr };
        for (int ch = 0; ch < nch; ++ch) x[ch] = buf.getWritePointer (ch);

        float minGain = 1.0f;
        for (int i = 0; i < n; ++i)
        {
            float pk = 0.0f;
            for (int ch = 0; ch < nch; ++ch) pk = std::max (pk, std::abs (x[ch][i]));
            env = std::max (pk, env * envDecay);

            const float target = env > thr ? 1.0f : floorG;
            const float c = target > gain ? attC : relC;
            gain = target + (gain - target) * c;

            for (int ch = 0; ch < nch; ++ch) x[ch][i] *= gain;
            minGain = std::min (minGain, gain);
        }
        grDb = linToDb (minGain);
    }

    float getGrDb() const noexcept { return grDb; }

private:
    double sr = 44100.0;
    float gain = 1.0f, env = 0.0f, grDb = 0.0f;
};

//==============================================================================
/** Compresor feed-forward con detector de pico. Sirve para DISCOMP y FA-76. */
class Compressor
{
public:
    void prepare (double fs) noexcept { sr = fs; env = 0.0f; grDb = 0.0f; }

    void process (juce::AudioBuffer<float>& buf, const CompSettings& c) noexcept
    {
        const int n = buf.getNumSamples(), nch = std::min (buf.getNumChannels(), 2);
        if (n <= 0 || nch <= 0) return;

        const float inLin  = dbToLin (c.in);
        const float outLin = dbToLin (c.out);
        const float ratio  = c.ratio == 0 ? 2.0f : (c.ratio == 1 ? 3.0f : 4.0f);
        const float aC = std::exp (-1.0f / (float) (std::max (c.att, 0.1f) * 0.001 * sr));
        const float rC = std::exp (-1.0f / (float) (std::max (c.rel, 1.0f) * 0.001 * sr));
        constexpr float thrDb = -18.0f;

        float* x[2] = { nullptr, nullptr };
        for (int ch = 0; ch < nch; ++ch) x[ch] = buf.getWritePointer (ch);

        float maxGr = 0.0f;
        for (int i = 0; i < n; ++i)
        {
            float pk = 0.0f;
            for (int ch = 0; ch < nch; ++ch) pk = std::max (pk, std::abs (x[ch][i] * inLin));
            env = pk > env ? aC * env + (1.0f - aC) * pk : rC * env + (1.0f - rC) * pk;

            const float over = linToDb (env) - thrDb;
            const float gr = over > 0.0f ? over * (1.0f - 1.0f / ratio) : 0.0f;
            maxGr = std::max (maxGr, gr);

            const float g = dbToLin (-gr) * inLin * outLin;
            for (int ch = 0; ch < nch; ++ch) x[ch][i] *= g;
        }
        grDb = -maxGr;
    }

    float getGrDb() const noexcept { return grDb; }

private:
    double sr = 44100.0;
    float env = 0.0f, grDb = 0.0f;
};

//==============================================================================
/** EQ-10: diez bandas peaking, Q ≈ 1 octava. */
class GraphicEq
{
public:
    static constexpr std::array<double, 10> kFreq { 31.0, 63.0, 125.0, 250.0, 500.0,
                                                    1000.0, 2000.0, 4000.0, 8000.0, 16000.0 };
    void prepare (double fs) noexcept
    {
        sr = fs;
        for (auto& band : bands) for (auto& f : band) f.reset();
    }

    void process (juce::AudioBuffer<float>& buf, const Snapshot& s) noexcept
    {
        if (! s.eqCurve) return;
        const int n = buf.getNumSamples(), nch = std::min (buf.getNumChannels(), 2);

        for (int b = 0; b < 10; ++b)
            for (int ch = 0; ch < nch; ++ch)
                bands[(size_t) b][(size_t) ch].setPeak (sr, kFreq[(size_t) b], 1.41, s.eqGain[(size_t) b]);

        for (int ch = 0; ch < nch; ++ch)
        {
            float* x = buf.getWritePointer (ch);
            for (int b = 0; b < 10; ++b)
                for (int i = 0; i < n; ++i)
                    x[i] = bands[(size_t) b][(size_t) ch].process (x[i]);
        }
    }

private:
    double sr = 44100.0;
    std::array<std::array<Biquad, 2>, 10> bands {};
};

//==============================================================================
/** DMHB: de-esser simplificado (por bloque), muddy, harshness y brightness. */
class DmHb
{
public:
    void prepare (double fs) noexcept
    {
        sr = fs;
        for (auto* arr : { &muddy, &harsh, &bright, &deess, &sibHp })
            for (auto& b : *arr) b.reset();
        for (int ch = 0; ch < 2; ++ch) sibHp[(size_t) ch].setHighPass (sr, 5000.0, 0.707);
        sibEnv = { 0.0f, 0.0f };
    }

    void process (juce::AudioBuffer<float>& buf, const Snapshot& s) noexcept
    {
        const int n = buf.getNumSamples(), nch = std::min (buf.getNumChannels(), 2);
        if (n <= 0 || nch <= 0) return;

        float* x[2] = { nullptr, nullptr };
        for (int ch = 0; ch < nch; ++ch) x[ch] = buf.getWritePointer (ch);

        // 1) Detección de sibilancia (no modifica la señal)
        const float decay = std::exp (-1.0f / (float) (0.03 * sr));
        float blockPk = 0.0f;
        for (int ch = 0; ch < nch; ++ch)
            for (int i = 0; i < n; ++i)
            {
                const float hp = sibHp[(size_t) ch].process (x[ch][i]);
                sibEnv[(size_t) ch] = std::max (std::abs (hp), sibEnv[(size_t) ch] * decay);
                blockPk = std::max (blockPk, sibEnv[(size_t) ch]);
            }

        // Reducción de sibilancia: umbral -30 dBFS, máximo 12 dB * amount * 0.8
        const float overDb = linToDb (blockPk) + 30.0f;
        const float cutDb  = overDb > 0.0f ? std::min (overDb, 12.0f) * (s.deess / 10.0f) * 0.8f : 0.0f;

        // 2) Coeficientes del bloque
        for (int ch = 0; ch < nch; ++ch)
        {
            const auto c = (size_t) ch;
            muddy[c].setPeak (sr, 300.0, 1.0, -0.6 * (double) s.muddy);
            harsh[c].setPeak (sr, 3000.0, 1.2, -0.6 * (double) s.harsh);
            bright[c].setHighShelf (sr, 10000.0, 0.6 * (double) s.bright);
            deess[c].setPeak (sr, 6500.0, 1.2, -(double) cutDb);
        }

        // 3) Procesado en cadena
        for (int ch = 0; ch < nch; ++ch)
        {
            const auto c = (size_t) ch;
            for (int i = 0; i < n; ++i)
            {
                float v = x[ch][i];
                v = muddy[c].process (v);
                v = harsh[c].process (v);
                v = bright[c].process (v);
                v = deess[c].process (v);
                x[ch][i] = v;
            }
        }
    }

private:
    double sr = 44100.0;
    std::array<Biquad, 2> muddy {}, harsh {}, bright {}, deess {}, sibHp {};
    std::array<float, 2> sibEnv { 0.0f, 0.0f };
};

//==============================================================================
/** TIME FX: delay con feedback y ducking, seguido de reverb (PLATE/HALL/ROOM). */
class TimeFx
{
public:
    void prepare (double fs, int maxBlock)
    {
        sr = fs;
        delayLen = (int) (2.5 * fs) + 8;
        for (auto& line : delay) line.assign ((size_t) delayLen, 0.0f);
        writePos = 0;

        juce::dsp::ProcessSpec spec { fs, (juce::uint32) std::max (1, maxBlock), 2u };
        reverb.prepare (spec);
        reverb.reset();
    }

    void process (juce::AudioBuffer<float>& buf, const Snapshot& s) noexcept
    {
        const int n = buf.getNumSamples(), nch = std::min (buf.getNumChannels(), 2);
        if (n <= 0 || nch <= 0) return;

        float pk = 0.0f;
        for (int ch = 0; ch < nch; ++ch) pk = std::max (pk, buf.getMagnitude (ch, 0, n));
        const float duckAmt = clampf (pk * 4.0f, 0.0f, 1.0f);

        // ---- Delay ----
        const double tgtSec = s.bpmSync ? 0.5 * 60.0 / (double) s.hostBpm : (double) s.delTime; // corchea
        const double maxD   = (double) delayLen - 4.0;
        const float  dSamp  = (float) std::min (std::max (tgtSec * sr, 1.0), maxD);
        const float  fb     = clampf (s.delFb / 100.0f, 0.0f, 0.95f);
        const float  mix    = clampf (s.delMix / 100.0f, 0.0f, 1.0f);
        const float  dMul   = 1.0f - clampf (s.delDuck / 100.0f, 0.0f, 1.0f) * duckAmt;

        float* x[2] = { nullptr, nullptr };
        for (int ch = 0; ch < nch; ++ch) x[ch] = buf.getWritePointer (ch);

        for (int i = 0; i < n; ++i)
        {
            float rp = (float) writePos - dSamp;
            if (rp < 0.0f) rp += (float) delayLen;
            const int i0 = (int) rp;
            const float frac = rp - (float) i0;
            const int i1 = (i0 + 1) % delayLen;

            for (int ch = 0; ch < nch; ++ch)
            {
                auto& line = delay[(size_t) ch];
                const float d0 = line[(size_t) i0], d1 = line[(size_t) i1];
                const float wet = d0 + (d1 - d0) * frac;
                const float in = x[ch][i];
                line[(size_t) writePos] = in + wet * fb;
                x[ch][i] = in * (1.0f - mix) + wet * mix * dMul;
            }
            writePos = (writePos + 1) % delayLen;
        }

        // ---- Reverb ----
        const float base = s.revType == 0 ? 0.40f : (s.revType == 1 ? 0.75f : 0.22f);
        juce::dsp::Reverb::Parameters p;
        p.roomSize   = clampf (base * 0.6f + (s.revDecay / 10.0f) * 0.4f, 0.0f, 1.0f);
        p.damping    = clampf (s.revDamp / 10.0f, 0.0f, 1.0f);
        p.wetLevel   = clampf (s.revMix / 100.0f, 0.0f, 1.0f)
                       * (1.0f - clampf (s.revDuckAmt / 10.0f, 0.0f, 1.0f) * duckAmt);
        p.dryLevel   = 1.0f;
        p.width      = 1.0f;
        p.freezeMode = 0.0f;
        reverb.setParameters (p);

        auto block = juce::dsp::AudioBlock<float> (buf)
                        .getSubsetChannelBlock (0, (size_t) nch)
                        .getSubBlock (0, (size_t) n);
        juce::dsp::ProcessContextReplacing<float> ctx (block);
        reverb.process (ctx);
    }

private:
    double sr = 44100.0;
    int delayLen = 0, writePos = 0;
    std::array<std::vector<float>, 2> delay {};
    juce::dsp::Reverb reverb;
};

//==============================================================================
/**
    Cadena completa del rack: Pre → Comp1 → Gate → EQ → Comp2 → DMHB → FX.
    Cada módulo tiene un crossfade de 20 ms entre señal procesada y seca,
    y el rack entero tiene otro (BYPASS). Sin allocs ni locks en process().
*/
class RackChain
{
public:
    void prepare (double fs, int maxBlock)
    {
        maxBlockSize = std::max (1, maxBlock);
        pre.prepare (fs);
        comp1.prepare (fs);
        gate.prepare (fs);
        eq.prepare (fs);
        comp2.prepare (fs);
        dmhb.prepare (fs);
        fx.prepare (fs, maxBlockSize);

        dryAll.setSize (2, maxBlockSize);
        dryScratch.setSize (2, maxBlockSize);
        gainRamp.assign ((size_t) maxBlockSize, 0.0f);

        for (auto& r : ramps)
        {
            r.reset (fs, 0.02);
            r.setCurrentAndTargetValue (1.0f);
        }
    }

    void process (juce::AudioBuffer<float>& buf, const Snapshot& s) noexcept
    {
        const int nch = std::min (buf.getNumChannels(), 2);
        const int n   = std::min (buf.getNumSamples(), maxBlockSize);
        if (nch == 0 || n == 0) return;

        const float trimLin = dbToLin (s.trimDb);

        auto& global = ramps[(size_t) kNumModules];
        global.setTargetValue (s.masterOn ? 1.0f : 0.0f);
        if (! global.isSmoothing() && global.getCurrentValue() <= 0.0f)
        {
            buf.applyGain (trimLin);
            return;
        }

        copyInto (dryAll, buf, nch, n);

        runModule (kPre,   buf, s, nch, n, [&] { pre.process (buf, s); });
        runModule (kComp1, buf, s, nch, n, [&] { comp1.process (buf, s.c1); });
        runModule (kGate,  buf, s, nch, n, [&] { gate.process (buf, s); });
        runModule (kEq,    buf, s, nch, n, [&] { eq.process (buf, s); });
        runModule (kComp2, buf, s, nch, n, [&] { comp2.process (buf, s.c2); });
        runModule (kDmhb,  buf, s, nch, n, [&] { dmhb.process (buf, s); });
        runModule (kFx,    buf, s, nch, n, [&] { fx.process (buf, s); });

        crossfade (buf, dryAll, global, nch, n);
        buf.applyGain (trimLin);
    }

    float getVuDb()       const noexcept { return pre.getVuDb(); }
    float getGateGrDb()   const noexcept { return gate.getGrDb(); }
    float getComp1GrDb()  const noexcept { return comp1.getGrDb(); }
    float getComp2GrDb()  const noexcept { return comp2.getGrDb(); }

private:
    template <typename Fn>
    void runModule (int idx, juce::AudioBuffer<float>& buf, const Snapshot& s,
                    int nch, int n, Fn&& fn) noexcept
    {
        auto& r = ramps[(size_t) idx];
        r.setTargetValue (s.modOn[(size_t) idx] ? 1.0f : 0.0f);
        if (! r.isSmoothing() && r.getCurrentValue() <= 0.0f) return; // módulo apagado

        copyInto (dryScratch, buf, nch, n);
        fn();
        crossfade (buf, dryScratch, r, nch, n);
    }

    static void copyInto (juce::AudioBuffer<float>& dst, const juce::AudioBuffer<float>& src,
                          int nch, int n) noexcept
    {
        for (int ch = 0; ch < nch; ++ch)
            dst.copyFrom (ch, 0, src, ch, 0, n);
    }

    void crossfade (juce::AudioBuffer<float>& wet, const juce::AudioBuffer<float>& dry,
                    juce::SmoothedValue<float>& r, int nch, int n) noexcept
    {
        if (! r.isSmoothing() && r.getCurrentValue() >= 1.0f) return;

        float* g = gainRamp.data();
        for (int i = 0; i < n; ++i) g[i] = r.getNextValue();

        for (int ch = 0; ch < nch; ++ch)
        {
            float* w = wet.getWritePointer (ch);
            const float* d = dry.getReadPointer (ch);
            for (int i = 0; i < n; ++i)
                w[i] = d[i] + (w[i] - d[i]) * g[i];
        }
    }

    PreAmp      pre;
    Compressor  comp1, comp2;
    NoiseGate   gate;
    GraphicEq   eq;
    DmHb        dmhb;
    TimeFx      fx;

    juce::AudioBuffer<float> dryAll, dryScratch;
    std::vector<float> gainRamp;
    std::array<juce::SmoothedValue<float>, kNumModules + 1> ramps {};
    int maxBlockSize = 512;
};

} // namespace fr1
