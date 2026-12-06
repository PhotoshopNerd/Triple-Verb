#pragma once
#include <JuceHeader.h>
#include <array>
#include <vector>
#include <cmath>
#include <algorithm>

struct ReverbParams {
    int engine      = 0;
    int subMode     = 0;
    int era         = 2;
    float preDelay  = 12.0f;
    float decay     = 2.4f;
    float size      = 1.0f;
    float diffusion = 0.78f;
    float damping   = 6500.0f;
    float bassDamp  = 0.15f;
    float modRate   = 0.65f;
    float modDepth  = 0.35f;
};

class ModDelayLine {
public:
    void prepare(int maxSamples) {
        int sz = 1;
        while (sz < maxSamples + 64) sz <<= 1;
        buffer.assign(static_cast<size_t>(sz), 0.0f);
        bufSizeF = static_cast<float>(sz);
        mask = sz - 1;
        maxDelayF = static_cast<float>(sz - 3);
        writePos = 0;
    }

    void reset() {
        std::fill(buffer.begin(), buffer.end(), 0.0f);
        writePos = 0;
    }

    inline void push(float x) noexcept {
        buffer[static_cast<size_t>(writePos)] = x;
        writePos = (writePos + 1) & mask;
    }

    inline float read(float delaySamples) const noexcept {
        const float d = std::clamp(delaySamples, 1.0f, maxDelayF);
        float readPos = static_cast<float>(writePos) - d;
        if (readPos < 0.0f) readPos += bufSizeF;
        const int idx0 = static_cast<int>(readPos) & mask;
        const int idx1 = (idx0 + 1) & mask;
        const float frac = readPos - static_cast<float>(static_cast<int>(readPos));
        const float s0 = buffer[static_cast<size_t>(idx0)];
        return s0 + frac * (buffer[static_cast<size_t>(idx1)] - s0);
    }

private:
    std::vector<float> buffer;
    float bufSizeF = 1.0f;
    float maxDelayF = 1.0f;
    int mask = 0;
    int writePos = 0;
};

// =========================================================================
// Engine 0: 8x8 Hadamard FDN (Room, Chamber, Concert Hall, Cathedral)
// CPU-Optimized: All RT60 pow(), damping exp(), and LFO sin/cos precomputed
// at block rate; sample loop uses branchless quadrature rotation.
// =========================================================================
class FDN8Engine {
public:
    void prepare(double sr) {
        sampleRate = static_cast<float>(sr);
        for (int i = 0; i < 8; ++i) {
            delays[static_cast<size_t>(i)].prepare(static_cast<int>(sr * 0.30));
            const float ph = static_cast<float>(i) * (juce::MathConstants<float>::twoPi / 8.0f);
            lfoSin[static_cast<size_t>(i)] = std::sin(ph);
            lfoCos[static_cast<size_t>(i)] = std::cos(ph);
        }
        reset();
    }

    void reset() {
        for (int i = 0; i < 8; ++i) {
            delays[static_cast<size_t>(i)].reset();
            lpState[static_cast<size_t>(i)] = 0.0f;
            hpState[static_cast<size_t>(i)] = 0.0f;
        }
    }

    void updateBlock(const ReverbParams& p) noexcept {
        static constexpr float baseMs[8] = { 29.7f, 37.1f, 41.3f, 43.7f, 53.1f, 59.3f, 67.7f, 73.9f };
        static constexpr float modeScale[4] = { 0.62f, 0.85f, 1.15f, 1.55f };
        const float sc = modeScale[std::clamp(p.subMode, 0, 3)] * p.size;

        dampCoeff = std::exp(-juce::MathConstants<float>::twoPi * std::clamp(p.damping, 500.0f, 18000.0f) / sampleRate);
        oneMinusDamp = 1.0f - dampCoeff;
        bassCoeff = std::clamp(p.bassDamp * 0.015f, 0.0001f, 0.02f);
        bassAmt   = p.bassDamp;
        modSamp   = p.modDepth * 0.0028f * sampleRate;

        const float baseInc = juce::MathConstants<float>::twoPi * p.modRate / sampleRate;
        const float safeDecay = std::max(0.15f, p.decay);

        float avgFb = 0.0f;
        for (int i = 0; i < 8; ++i) {
            const float lineSec = baseMs[i] * sc * 0.001f;
            baseDelaySamp[static_cast<size_t>(i)] = lineSec * sampleRate;
            const float g = std::clamp(std::pow(10.0f, -3.0f * lineSec / safeDecay), 0.1f, 0.992f);
            fbGain[static_cast<size_t>(i)] = g;
            avgFb += g;

            const float inc = baseInc * (0.85f + 0.04f * static_cast<float>(i));
            lfoCosInc[static_cast<size_t>(i)] = std::cos(inc);
            lfoSinInc[static_cast<size_t>(i)] = std::sin(inc);

            // Periodic re-normalization of quadrature LFOs once per block prevents drift
            const float magSq = lfoSin[static_cast<size_t>(i)] * lfoSin[static_cast<size_t>(i)]
                              + lfoCos[static_cast<size_t>(i)] * lfoCos[static_cast<size_t>(i)];
            if (magSq > 0.0001f) {
                const float invMag = 1.0f / std::sqrt(magSq);
                lfoSin[static_cast<size_t>(i)] *= invMag;
                lfoCos[static_cast<size_t>(i)] *= invMag;
            }
        }

        // Decay-dependent input gain compensation prevents steady-state energy buildup
        avgFb *= 0.125f;
        const float decayComp = std::clamp(std::sqrt(std::max(0.01f, 1.0f - avgFb * avgFb)), 0.15f, 1.0f);
        inGain = (0.35f + 0.25f * p.diffusion) * decayComp;
    }

    inline void processSample(float inL, float inR, float& outL, float& outR) noexcept {
        float x[8];
        for (int i = 0; i < 8; ++i) {
            const auto ui = static_cast<size_t>(i);
            const float sVal = lfoSin[ui];
            const float cVal = lfoCos[ui];
            lfoSin[ui] = sVal * lfoCosInc[ui] + cVal * lfoSinInc[ui];
            lfoCos[ui] = cVal * lfoCosInc[ui] - sVal * lfoSinInc[ui];

            float s = delays[ui].read(baseDelaySamp[ui] + sVal * modSamp);

            lpState[ui] = s * oneMinusDamp + lpState[ui] * dampCoeff;
            s = lpState[ui];

            hpState[ui] += bassCoeff * (s - hpState[ui]);
            s -= hpState[ui] * bassAmt;

            x[i] = s * fbGain[ui];
        }

        // Fast 8x8 Hadamard orthogonal mixing matrix
        auto butterfly = [](float& a, float& b) noexcept {
            const float s = a + b;
            const float d = a - b;
            a = s; b = d;
        };
        for (int i = 0; i < 8; i += 2) butterfly(x[i], x[i + 1]);
        for (int i = 0; i < 8; i += 4) { butterfly(x[i], x[i + 2]); butterfly(x[i + 1], x[i + 3]); }
        for (int i = 0; i < 4; ++i)    butterfly(x[i], x[i + 4]);

        constexpr float invSqrt8 = 0.35355339f;
        const float injL = inL * inGain;
        const float injR = inR * inGain;
        for (int i = 0; i < 8; ++i) {
            x[i] *= invSqrt8;
            delays[static_cast<size_t>(i)].push(x[i] + ((i & 1) == 0 ? injL : injR));
        }

        outL = (x[0] + x[2] - x[4] + x[6]) * 0.5f;
        outR = (x[1] - x[3] + x[5] + x[7]) * 0.5f;
    }

private:
    float sampleRate = 48000.0f;
    std::array<ModDelayLine, 8> delays;
    std::array<float, 8> lpState{};
    std::array<float, 8> hpState{};
    std::array<float, 8> lfoSin{};
    std::array<float, 8> lfoCos{};
    std::array<float, 8> lfoCosInc{};
    std::array<float, 8> lfoSinInc{};
    std::array<float, 8> baseDelaySamp{};
    std::array<float, 8> fbGain{};
    float dampCoeff = 0.5f, oneMinusDamp = 0.5f;
    float bassCoeff = 0.002f, bassAmt = 0.15f;
    float modSamp = 0.0f, inGain = 0.5f;
};

// =========================================================================
// Engine 1: Dattorro Figure-8 Tank (Plate, Vintage 80s, Lush, Shimmer)
// Audited: Block-rate coeffs, stability-bounded shimmer feedback, zero
// trig calls in inner sample loop.
// =========================================================================
class DattorroEngine {
public:
    void prepare(double sr) {
        sampleRate = static_cast<float>(sr);
        for (auto& d : inDiff) d.prepare(static_cast<int>(sr * 0.05));
        for (auto& d : tankD)  d.prepare(static_cast<int>(sr * 0.35));
        shimmerDelay.prepare(static_cast<int>(sr * 0.15));
        reset();
    }

    void reset() {
        for (auto& d : inDiff) d.reset();
        for (auto& d : tankD)  d.reset();
        shimmerDelay.reset();
        lpL = lpR = tankL = tankR = 0.0f;
        lfoSin = 0.0f; lfoCos = 1.0f;
        shimPhase = 0.0f;
    }

    void updateBlock(const ReverbParams& p) noexcept {
        static constexpr float diffMs[4]   = { 4.77f, 3.59f, 12.73f, 9.31f };
        static constexpr float modeSize[4] = { 0.88f, 1.05f, 1.35f, 1.45f };

        for (int i = 0; i < 4; ++i)
            diffSamp[static_cast<size_t>(i)] = diffMs[i] * 0.001f * sampleRate;

        diffG = 0.45f + 0.30f * p.diffusion;
        isShimmer = (p.subMode == 3);

        const float sc = p.size * modeSize[std::clamp(p.subMode, 0, 3)];
        tankSamp[0] = 0.068f * sc * sampleRate;
        tankSamp[1] = 0.052f * sc * sampleRate;
        tankSamp[2] = 0.074f * sc * sampleRate;
        tankSamp[3] = 0.057f * sc * sampleRate;

        damp = std::exp(-juce::MathConstants<float>::twoPi * std::clamp(p.damping, 500.0f, 18000.0f) / sampleRate);
        oneMinusDamp = 1.0f - damp;

        const float rawDecay = std::pow(10.0f, -3.0f * (0.095f * sc) / std::max(0.2f, p.decay));
        // Keep shimmer feedback strictly bounded below runaway unity gain
        decayGain = isShimmer ? std::clamp(rawDecay, 0.15f, 0.86f) : std::clamp(rawDecay, 0.15f, 0.955f);
        shimGain  = isShimmer ? std::min(0.24f, 0.96f - decayGain) : 0.0f;

        const float inc = juce::MathConstants<float>::twoPi * p.modRate / sampleRate;
        lfoCosInc = std::cos(inc);
        lfoSinInc = std::sin(inc);
        const float mag = std::sqrt(lfoSin * lfoSin + lfoCos * lfoCos);
        if (mag > 0.0001f) { lfoSin /= mag; lfoCos /= mag; }

        modSamp = p.modDepth * 0.0025f * sampleRate;
        shimWinSamp = 0.045f * sampleRate;
        shimInc = 1.0f / std::max(16.0f, shimWinSamp);
    }

    inline void processSample(float inL, float inR, float& outL, float& outR) noexcept {
        float x = 0.5f * (inL + inR);

        for (int i = 0; i < 4; ++i) {
            const auto ui = static_cast<size_t>(i);
            const float d = inDiff[ui].read(diffSamp[ui]);
            const float v = x - diffG * d;
            inDiff[ui].push(v);
            x = d + diffG * v;
        }

        const float sVal = lfoSin;
        const float cVal = lfoCos;
        lfoSin = sVal * lfoCosInc + cVal * lfoSinInc;
        lfoCos = cVal * lfoCosInc - sVal * lfoSinInc;
        const float mod = sVal * modSamp;

        float leftIn  = x + tankR * decayGain;
        float rightIn = x + tankL * decayGain;

        if (isShimmer) {
            shimPhase += shimInc;
            if (shimPhase >= 1.0f) shimPhase -= 1.0f;
            float ph2 = shimPhase + 0.5f;
            if (ph2 >= 1.0f) ph2 -= 1.0f;

            // Smooth parabolic window (zero cos() calls per sample)
            const float w1 = 4.0f * shimPhase * (1.0f - shimPhase);
            const float w2 = 4.0f * ph2 * (1.0f - ph2);
            const float d1 = (1.0f - shimPhase) * shimWinSamp + 4.0f;
            const float d2 = (1.0f - ph2) * shimWinSamp + 4.0f;
            const float shimSig = shimmerDelay.read(d1) * w1 + shimmerDelay.read(d2) * w2;
            shimmerDelay.push(0.5f * (tankL + tankR));

            leftIn  += shimSig * shimGain;
            rightIn += shimSig * shimGain;
        }

        // Gentle soft saturation prevents runaway peaks at extreme settings
        leftIn  = std::tanh(leftIn * 0.9f) * 1.111f;
        rightIn = std::tanh(rightIn * 0.9f) * 1.111f;

        tankD[0].push(leftIn);
        const float tL = tankD[0].read(tankSamp[0] + mod);
        lpL = tL * oneMinusDamp + lpL * damp;
        tankD[1].push(lpL);
        tankL = tankD[1].read(tankSamp[1]);

        tankD[2].push(rightIn);
        const float tR = tankD[2].read(tankSamp[2] - mod);
        lpR = tR * oneMinusDamp + lpR * damp;
        tankD[3].push(lpR);
        tankR = tankD[3].read(tankSamp[3]);

        outL = 0.6f * tL + 0.4f * tankR;
        outR = 0.6f * tR + 0.4f * tankL;
    }

private:
    float sampleRate = 48000.0f;
    std::array<ModDelayLine, 4> inDiff;
    std::array<ModDelayLine, 4> tankD;
    ModDelayLine shimmerDelay;

    std::array<float, 4> diffSamp{};
    std::array<float, 4> tankSamp{};
    float diffG = 0.68f, damp = 0.5f, oneMinusDamp = 0.5f;
    float decayGain = 0.7f, shimGain = 0.0f;
    float lfoSin = 0.0f, lfoCos = 1.0f, lfoCosInc = 1.0f, lfoSinInc = 0.0f;
    float modSamp = 0.0f, shimPhase = 0.0f, shimWinSamp = 2048.0f, shimInc = 0.0005f;
    bool isShimmer = false;
    float lpL = 0.0f, lpR = 0.0f, tankL = 0.0f, tankR = 0.0f;
};

// =========================================================================
// Engine 2: Non-Linear 64-Tap Engine (Gated, Reverse, Bloom, Early ER)
// CPU-Optimized: All 64 tap positions, signs, and envelope weights
// precomputed at block rate — ZERO transcendental calls per sample!
// =========================================================================
class NonLinEngine {
public:
    static constexpr int kTaps = 32; // 32 stereo pairs = 64 taps total

    void prepare(double sr) {
        sampleRate = static_cast<float>(sr);
        delayL.prepare(static_cast<int>(sr * 1.65));
        delayR.prepare(static_cast<int>(sr * 1.65));

        for (int i = 0; i < kTaps; ++i) {
            const float u = (static_cast<float>(i) + 0.5f) / static_cast<float>(kTaps);
            const float jitter = 0.013f * std::sin(static_cast<float>(i) * 12.9898f);
            tapNormU[static_cast<size_t>(i)] = u;
            tapPosNorm[static_cast<size_t>(i)] = std::clamp(u + jitter, 0.01f, 0.99f);
            tapSign[static_cast<size_t>(i)] = (i & 1) ? -1.0f : 1.0f;
        }
        normScale = 1.0f / std::sqrt(static_cast<float>(kTaps));
        lastSubMode = -1;
        reset();
    }

    void reset() {
        delayL.reset();
        delayR.reset();
        lpL = lpR = 0.0f;
    }

    void updateBlock(const ReverbParams& p) noexcept {
        const float winSec = std::clamp((0.12f + p.decay * 0.14f) * p.size, 0.08f, 1.45f);
        const float winSamp = winSec * sampleRate;

        damp = std::exp(-juce::MathConstants<float>::twoPi * std::clamp(p.damping, 500.0f, 18000.0f) / sampleRate);
        oneMinusDamp = 1.0f - damp;

        const bool modeChanged = (p.subMode != lastSubMode);
        lastSubMode = p.subMode;

        for (int i = 0; i < kTaps; ++i) {
            const auto ui = static_cast<size_t>(i);
            const float tp = tapPosNorm[ui] * winSamp;
            tapSampL[ui] = tp;
            tapSampR[ui] = tp * 1.031f;

            if (modeChanged) {
                const float u = tapNormU[ui];
                float env = 1.0f;
                if (p.subMode == 0) {
                    env = (u < 0.88f) ? 1.0f : 0.5f * (1.0f + std::cos(juce::MathConstants<float>::pi * (u - 0.88f) / 0.12f));
                } else if (p.subMode == 1) {
                    env = (u < 0.96f) ? (0.08f + 0.92f * u * u * u) : 0.0f;
                } else if (p.subMode == 2) {
                    env = 0.5f * (1.0f - std::cos(juce::MathConstants<float>::twoPi * u));
                } else {
                    env = std::exp(-3.2f * u);
                }
                tapWeightL[ui] = env * tapSign[ui] * normScale;
                tapWeightR[ui] = -tapWeightL[ui];
            }
        }
    }

    inline void processSample(float inL, float inR, float& outL, float& outR) noexcept {
        delayL.push(inL);
        delayR.push(inR);

        float sumL = 0.0f, sumR = 0.0f;
        for (int i = 0; i < kTaps; ++i) {
            const auto ui = static_cast<size_t>(i);
            sumL += delayL.read(tapSampL[ui]) * tapWeightL[ui];
            sumR += delayR.read(tapSampR[ui]) * tapWeightR[ui];
        }

        lpL = sumL * oneMinusDamp + lpL * damp;
        lpR = sumR * oneMinusDamp + lpR * damp;
        outL = lpL;
        outR = lpR;
    }

private:
    float sampleRate = 48000.0f;
    ModDelayLine delayL, delayR;
    std::array<float, kTaps> tapNormU{};
    std::array<float, kTaps> tapPosNorm{};
    std::array<float, kTaps> tapSign{};
    std::array<float, kTaps> tapSampL{};
    std::array<float, kTaps> tapSampR{};
    std::array<float, kTaps> tapWeightL{};
    std::array<float, kTaps> tapWeightR{};
    float normScale = 0.1767767f;
    float damp = 0.5f, oneMinusDamp = 0.5f;
    int lastSubMode = -1;
    float lpL = 0.0f, lpR = 0.0f;
};

// =========================================================================
// Era Color Stage (1970s Analog Warmth, 1980s 12-Bit Digital, Modern Clean)
// CPU-Optimized: Filter coefficients precomputed once in prepare().
// =========================================================================
class EraColorStage {
public:
    void prepare(double sr) {
        const float srF = static_cast<float>(sr);
        coeff70s = std::exp(-juce::MathConstants<float>::twoPi * 11000.0f / srF);
        oneMinus70s = 1.0f - coeff70s;
        coeff80s = std::exp(-juce::MathConstants<float>::twoPi * 14000.0f / srF);
        oneMinus80s = 1.0f - coeff80s;
        reset();
    }

    void reset() { zL = zR = 0.0f; }

    inline void process(float& l, float& r, int era) noexcept {
        if (era == 0) {
            l = std::tanh(l * 1.35f) * 0.85f;
            r = std::tanh(r * 1.35f) * 0.85f;
            zL = l * oneMinus70s + zL * coeff70s;
            zR = r * oneMinus70s + zR * coeff70s;
            l = zL; r = zR;
        } else if (era == 1) {
            constexpr float steps = 2048.0f;
            constexpr float invSteps = 1.0f / steps;
            l = std::round(l * steps) * invSteps;
            r = std::round(r * steps) * invSteps;
            zL = l * oneMinus80s + zL * coeff80s;
            zR = r * oneMinus80s + zR * coeff80s;
            l = zL; r = zR;
        }
    }

private:
    float coeff70s = 0.3f, oneMinus70s = 0.7f;
    float coeff80s = 0.2f, oneMinus80s = 0.8f;
    float zL = 0.0f, zR = 0.0f;
};
