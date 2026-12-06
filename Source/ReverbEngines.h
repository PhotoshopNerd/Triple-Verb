#pragma once
#include <JuceHeader.h>
#include <array>
#include <vector>
#include <cmath>
#include <algorithm>
#include <cstdint>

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

// =========================================================================
// Modulated Delay Line with 4-Point, 3rd-Order Hermite Interpolation
// Preserves high-frequency sheen and eliminates aliasing/damping noise
// during heavy delay modulation across all engines.
// =========================================================================
class ModDelayLine {
public:
    void prepare(int maxSamples) {
        int sz = 1;
        while (sz < maxSamples + 64) sz <<= 1;
        buffer.assign(static_cast<size_t>(sz), 0.0f);
        bufSizeF = static_cast<float>(sz);
        mask = sz - 1;
        maxDelayF = static_cast<float>(sz - 4);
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
        const float d = std::clamp(delaySamples, 2.0f, maxDelayF);
        float readPos = static_cast<float>(writePos) - d;
        if (readPos < 0.0f) readPos += bufSizeF;

        const int i1 = static_cast<int>(readPos) & mask;
        const float frac = readPos - static_cast<float>(static_cast<int>(readPos));

        const int i0 = (i1 - 1) & mask;
        const int i2 = (i1 + 1) & mask;
        const int i3 = (i1 + 2) & mask;

        const float y0 = buffer[static_cast<size_t>(i0)];
        const float y1 = buffer[static_cast<size_t>(i1)];
        const float y2 = buffer[static_cast<size_t>(i2)];
        const float y3 = buffer[static_cast<size_t>(i3)];

        // 4-point Hermite (Catmull-Rom) cubic interpolation
        const float c0 = y1;
        const float c1 = 0.5f * (y2 - y0);
        const float c2 = y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3;
        const float c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);

        return ((c3 * frac + c2) * frac + c1) * frac + c0;
    }

    inline float readInt(int delaySamples) const noexcept {
        const int d = std::clamp(delaySamples, 1, mask - 1);
        return buffer[static_cast<size_t>((writePos - d) & mask)];
    }

private:
    std::vector<float> buffer;
    float bufSizeF = 1.0f;
    float maxDelayF = 1.0f;
    int mask = 0;
    int writePos = 0;
};

// =========================================================================
// True Stereo 4-Stage Cascaded All-Pass Input Diffuser
// Runs independent prime-offset L/R all-pass chains to preserve stereo
// localization and early-reflection width across all three reverb engines.
// =========================================================================
class StereoInputDiffuser {
public:
    void prepare(double sr) {
        sampleRate = static_cast<float>(sr);
        static constexpr float baseMsL[4] = { 4.77f, 3.59f, 12.73f, 9.31f };
        static constexpr float baseMsR[4] = { 5.13f, 3.89f, 13.21f, 9.77f };

        for (int i = 0; i < 4; ++i) {
            const auto ui = static_cast<size_t>(i);
            diffL[ui].prepare(static_cast<int>(sr * 0.03));
            diffR[ui].prepare(static_cast<int>(sr * 0.03));
            sampL[ui] = baseMsL[i] * 0.001f * sampleRate;
            sampR[ui] = baseMsR[i] * 0.001f * sampleRate;
        }
        reset();
    }

    void reset() {
        for (int i = 0; i < 4; ++i) {
            diffL[static_cast<size_t>(i)].reset();
            diffR[static_cast<size_t>(i)].reset();
        }
    }

    void setDiffusion(float diffusionParam, float minG = 0.15f, float maxG1 = 0.75f, float maxG2 = 0.625f) noexcept {
        const float d = std::clamp(diffusionParam, 0.0f, 1.0f);
        g1 = minG + (maxG1 - minG) * d;
        g2 = (minG * 0.85f) + (maxG2 - minG * 0.85f) * d;
    }

    inline void process(float inL, float inR, float& outL, float& outR) noexcept {
        float xL = inL;
        float xR = inR;

        for (int i = 0; i < 4; ++i) {
            const auto ui = static_cast<size_t>(i);
            const float g = (i < 2) ? g1 : g2;

            const float dL = diffL[ui].read(sampL[ui]);
            const float vL = xL - g * dL;
            diffL[ui].push(vL);
            xL = dL + g * vL;

            const float dR = diffR[ui].read(sampR[ui]);
            const float vR = xR - g * dR;
            diffR[ui].push(vR);
            xR = dR + g * vR;
        }

        outL = xL;
        outR = xR;
    }

private:
    float sampleRate = 48000.0f;
    std::array<ModDelayLine, 4> diffL;
    std::array<ModDelayLine, 4> diffR;
    std::array<float, 4> sampL{};
    std::array<float, 4> sampR{};
    float g1 = 0.68f;
    float g2 = 0.56f;
};

// =========================================================================
// Engine 0: Modernized Colorless 8x8 Paraunitary FDN
// (Room, Chamber, Concert Hall, Cathedral)
// Features:
// - True stereo 4-stage L/R input diffusion + 8-tap Velvet-Noise early scatterer
// - Colorless FDN orthogonal I/O gain vectors (unit-norm, L/R decorrelated)
// - Length-proportional 2-band attenuation filters (per-line HF & LF shelving
//   matched to exact delay-line lengths for uniform T60(f) across all 8 lines)
// - 2-stage Paraunitary Filter Feedback Matrix (Hadamard -> prime scattering
//   delays -> strictly orthogonal time-varying Cayley-Givens rotations)
// - Smooth 30 ms slewed Size/SubMode scaling for zipper-free morphing
// - Identical normalized ReverbParams interface (100% preset-compatible)
// =========================================================================
class FDN8Engine {
public:
    static constexpr int kVelvetTaps = 8;

    void prepare(double sr) {
        sampleRate = static_cast<float>(sr);
        inDiff.prepare(sr);
        vnDelayL.prepare(static_cast<int>(sr * 0.03));
        vnDelayR.prepare(static_cast<int>(sr * 0.03));

        // 8-tap stratified Velvet-Noise pre-scatterer (0.8 ms to 15.6 ms)
        static constexpr float vnMsL[kVelvetTaps] = { 0.83f, 2.71f, 4.63f, 6.89f, 8.93f, 11.17f, 13.29f, 15.11f };
        static constexpr float vnMsR[kVelvetTaps] = { 1.19f, 3.13f, 5.09f, 7.27f, 9.41f, 11.63f, 13.73f, 15.59f };
        static constexpr float vnSignL[kVelvetTaps] = {  1.0f, -1.0f, -1.0f,  1.0f,  1.0f, -1.0f,  1.0f, -1.0f };
        static constexpr float vnSignR[kVelvetTaps] = {  1.0f,  1.0f, -1.0f, -1.0f, -1.0f, -1.0f,  1.0f,  1.0f };
        constexpr float invSqrt8 = 0.35355339f;

        for (int t = 0; t < kVelvetTaps; ++t) {
            const auto ut = static_cast<size_t>(t);
            vnSampL[ut]   = vnMsL[t] * 0.001f * sampleRate;
            vnSampR[ut]   = vnMsR[t] * 0.001f * sampleRate;
            vnWeightL[ut] = vnSignL[t] * invSqrt8;
            vnWeightR[ut] = vnSignR[t] * invSqrt8;
        }

        // Short prime scattering delays for the paraunitary Filter Feedback Matrix (FFM)
        static constexpr float scatMs[8] = { 0.53f, 0.89f, 1.27f, 1.63f, 2.11f, 2.57f, 3.07f, 3.53f };

        for (int i = 0; i < 8; ++i) {
            const auto ui = static_cast<size_t>(i);
            delays[ui].prepare(static_cast<int>(sr * 0.30));
            scatDelays[ui].prepare(static_cast<int>(sr * 0.01));
            scatDelaySamp[ui] = scatMs[i] * 0.001f * sampleRate;

            const float ph = static_cast<float>(i) * (juce::MathConstants<float>::twoPi / 8.0f);
            lfoSin[ui] = std::sin(ph);
            lfoCos[ui] = std::cos(ph);
        }

        for (int k = 0; k < 4; ++k) {
            const auto uk = static_cast<size_t>(k);
            const float ph = static_cast<float>(k) * (juce::MathConstants<float>::twoPi * 0.25f) + 0.37f;
            rotLfoSin[uk] = std::sin(ph);
            rotLfoCos[uk] = std::cos(ph);
        }

        // Fixed 250 Hz low-shelf crossover for length-proportional bass damping
        bassLpCoeff = 1.0f - std::exp(-juce::MathConstants<float>::twoPi * 250.0f / sampleRate);
        sizeSlewCoeff = 1.0f - std::exp(-1.0f / (0.030f * sampleRate)); // 30 ms smooth morph
        reset();
    }

    void reset() {
        inDiff.reset();
        vnDelayL.reset();
        vnDelayR.reset();
        for (int i = 0; i < 8; ++i) {
            const auto ui = static_cast<size_t>(i);
            delays[ui].reset();
            scatDelays[ui].reset();
            lpState[ui] = 0.0f;
            bassState[ui] = 0.0f;
        }
        smoothedScale = targetScale;
    }

    void updateBlock(const ReverbParams& p) noexcept {
        static constexpr float baseMs[8]    = { 29.7f, 37.1f, 41.3f, 43.7f, 53.1f, 59.3f, 67.7f, 73.9f };
        static constexpr float scatMs[8]    = {  0.53f, 0.89f, 1.27f, 1.63f, 2.11f, 2.57f, 3.07f, 3.53f };
        static constexpr float modeScale[4] = { 0.62f, 0.85f, 1.15f, 1.55f };

        const float diff = std::clamp(p.diffusion, 0.0f, 1.0f);
        targetScale = modeScale[std::clamp(p.subMode, 0, 3)] * std::clamp(p.size, 0.4f, 2.0f);
        if (smoothedScale <= 0.01f)
            smoothedScale = targetScale;

        inDiff.setDiffusion(diff, 0.12f, 0.68f, 0.56f);

        // Equal-power Velvet-Noise pre-scatterer blend driven by existing Diffusion parameter
        const float vnAngle = diff * (juce::MathConstants<float>::halfPi * 0.65f);
        vnDryGain = std::cos(vnAngle);
        vnWetGain = std::sin(vnAngle);

        // Length-proportional 2-band attenuation filter setup:
        // Translates existing damping (500..18000 Hz) and bassDamp (0..1) into exact per-line T60(f)
        const float safeDecay = std::max(0.15f, p.decay);
        const float clampedDamp = std::clamp(p.damping, 500.0f, 18000.0f);
        const float normDamp = std::clamp((std::log(clampedDamp) - std::log(500.0f))
                                        / (std::log(18000.0f) - std::log(500.0f)), 0.0f, 1.0f);
        const float tHiRatio = 0.12f + 0.80f * std::pow(normDamp, 1.35f);
        const float tHi = std::max(0.08f, safeDecay * tHiRatio);
        const float tLo = std::max(0.08f, safeDecay / (1.0f + 4.5f * std::clamp(p.bassDamp, 0.0f, 1.0f)));

        dampCoeff = std::exp(-juce::MathConstants<float>::twoPi * clampedDamp / sampleRate);
        oneMinusDamp = 1.0f - dampCoeff;
        const float lNyq = (1.0f - dampCoeff) / (1.0f + dampCoeff);
        const float invOneMinusLnyq = 1.0f / std::max(1e-5f, 1.0f - lNyq);

        // Split existing modDepth smoothly between gentle delay-line chorus and
        // pitch-warble-free time-varying orthogonal Givens matrix rotations
        modSamp = p.modDepth * 0.0018f * sampleRate;
        rotModDepth = p.modDepth * 0.35f;
        rotDiffScale = 0.30f + 0.70f * diff;

        const float baseInc = juce::MathConstants<float>::twoPi * p.modRate / sampleRate;

        float avgFb = 0.0f;
        for (int i = 0; i < 8; ++i) {
            const auto ui = static_cast<size_t>(i);
            baseDelaySamp[ui] = baseMs[i] * 0.001f * sampleRate;

            // Total round-trip time includes main delay + paraunitary scattering delay
            const float totalSec = (baseMs[i] * targetScale + scatMs[i]) * 0.001f;
            const float gMid = std::clamp(std::pow(10.0f, -3.0f * totalSec / safeDecay), 0.1f, 0.992f);
            const float gHi  = std::clamp(std::pow(10.0f, -3.0f * totalSec / tHi), 0.02f, gMid);
            const float gLo  = std::clamp(std::pow(10.0f, -3.0f * totalSec / tLo), 0.02f, gMid);

            fbGain[ui]    = gMid;
            hiAlpha[ui]   = std::clamp((1.0f - (gHi / gMid)) * invOneMinusLnyq, 0.0f, 1.0f);
            bassBeta[ui]  = std::clamp(1.0f - (gLo / gMid), 0.0f, 0.92f);
            avgFb += gMid;

            const float inc = baseInc * (0.85f + 0.04f * static_cast<float>(i));
            lfoCosInc[ui] = std::cos(inc);
            lfoSinInc[ui] = std::sin(inc);

            const float magSq = lfoSin[ui] * lfoSin[ui] + lfoCos[ui] * lfoCos[ui];
            if (magSq > 0.0001f) {
                const float invMag = 1.0f / std::sqrt(magSq);
                lfoSin[ui] *= invMag;
                lfoCos[ui] *= invMag;
            }
        }

        // Prime-spread quadrature LFOs for time-varying orthogonal Givens rotations
        static constexpr float rotRatios[4] = { 0.41f, 0.67f, 0.89f, 1.13f };
        for (int k = 0; k < 4; ++k) {
            const auto uk = static_cast<size_t>(k);
            const float rInc = baseInc * rotRatios[k];
            rotCosInc[uk] = std::cos(rInc);
            rotSinInc[uk] = std::sin(rInc);

            const float magSq = rotLfoSin[uk] * rotLfoSin[uk] + rotLfoCos[uk] * rotLfoCos[uk];
            if (magSq > 0.0001f) {
                const float invMag = 1.0f / std::sqrt(magSq);
                rotLfoSin[uk] *= invMag;
                rotLfoCos[uk] *= invMag;
            }
        }

        avgFb *= 0.125f;
        const float decayComp = std::clamp(std::sqrt(std::max(0.01f, 1.0f - avgFb * avgFb)), 0.15f, 1.0f);
        inGain = (0.35f + 0.25f * diff) * decayComp;
    }

    inline void processSample(float inL, float inR, float& outL, float& outR) noexcept {
        // 1. True stereo 4-stage all-pass input diffusion
        float diffL = 0.0f, diffR = 0.0f;
        inDiff.process(inL, inR, diffL, diffR);

        // 2. Velvet-Noise early pre-scattering (boosts echo density without altering T60)
        vnDelayL.push(diffL);
        vnDelayR.push(diffR);
        float vnL = 0.0f, vnR = 0.0f;
        for (int t = 0; t < kVelvetTaps; ++t) {
            const auto ut = static_cast<size_t>(t);
            vnL += vnDelayL.read(vnSampL[ut]) * vnWeightL[ut];
            vnR += vnDelayR.read(vnSampR[ut]) * vnWeightR[ut];
        }
        const float preL = diffL * vnDryGain + vnL * vnWetGain;
        const float preR = diffR * vnDryGain + vnR * vnWetGain;

        // 3. Smoothly slew delay scaling
        smoothedScale += sizeSlewCoeff * (targetScale - smoothedScale);

        // 4. Read 8 modulated delay lines + apply length-proportional 2-band attenuation
        float x[8];
        for (int i = 0; i < 8; ++i) {
            const auto ui = static_cast<size_t>(i);
            const float sVal = lfoSin[ui];
            const float cVal = lfoCos[ui];
            lfoSin[ui] = sVal * lfoCosInc[ui] + cVal * lfoSinInc[ui];
            lfoCos[ui] = cVal * lfoCosInc[ui] - sVal * lfoSinInc[ui];

            float s = delays[ui].read(baseDelaySamp[ui] * smoothedScale + sVal * modSamp);

            // Length-proportional 1-pole high-shelf attenuation (strictly passive)
            lpState[ui] = s * oneMinusDamp + lpState[ui] * dampCoeff;
            s = s + hiAlpha[ui] * (lpState[ui] - s);

            // Length-proportional 1-pole low-shelf bass damping (strictly passive)
            bassState[ui] += bassLpCoeff * (s - bassState[ui]);
            s -= bassState[ui] * bassBeta[ui];

            x[i] = s * fbGain[ui];
        }

        // 5. Paraunitary FFM Stage 1: Normalized 8x8 Hadamard orthogonal matrix
        auto butterfly = [](float& a, float& b) noexcept {
            const float s = a + b;
            const float d = a - b;
            a = s; b = d;
        };
        for (int i = 0; i < 8; i += 2) butterfly(x[i], x[i + 1]);
        for (int i = 0; i < 8; i += 4) { butterfly(x[i], x[i + 2]); butterfly(x[i + 1], x[i + 3]); }
        for (int i = 0; i < 4; ++i)    butterfly(x[i], x[i + 4]);

        constexpr float invSqrt8 = 0.35355339f;
        for (int i = 0; i < 8; ++i) {
            const auto ui = static_cast<size_t>(i);
            x[i] *= invSqrt8;
            // Lossless prime scattering delays between orthogonal mixing stages
            scatDelays[ui].push(x[i]);
            x[i] = scatDelays[ui].read(scatDelaySamp[ui]);
        }

        // 6. Paraunitary FFM Stage 2: Smooth time-varying orthogonal Cayley-Givens rotations
        // Strictly unit-norm (c^2 + s^2 = 1.0) at every sample with zero trig calls per sample
        static constexpr float baseRotT[4] = { 0.31f, -0.47f, 0.63f, -0.24f };
        static constexpr int pairA[4] = { 0, 1, 2, 3 };
        static constexpr int pairB[4] = { 5, 6, 7, 4 };

        for (int k = 0; k < 4; ++k) {
            const auto uk = static_cast<size_t>(k);
            const float rs = rotLfoSin[uk];
            const float rc = rotLfoCos[uk];
            rotLfoSin[uk] = rs * rotCosInc[uk] + rc * rotSinInc[uk];
            rotLfoCos[uk] = rc * rotCosInc[uk] - rs * rotSinInc[uk];

            const float t = baseRotT[k] * rotDiffScale + rs * rotModDepth;
            const float t2 = t * t;
            const float inv = 1.0f / (1.0f + t2);
            const float c = (1.0f - t2) * inv;
            const float s = (2.0f * t) * inv;

            const int ia = pairA[k];
            const int ib = pairB[k];
            const float a = x[ia];
            const float b = x[ib];
            x[ia] = c * a - s * b;
            x[ib] = s * a + c * b;
        }

        // 7. Colorless FDN balanced stereo input injection (breaks symmetric modal excitation)
        static constexpr float bL[8] = {  1.07838f, 0.0f, -0.93859f, 0.0f,  0.95856f, 0.0f, -1.01847f, 0.0f };
        static constexpr float bR[8] = {  0.0f,  1.05862f, 0.0f, -0.95875f, 0.0f, -1.03865f, 0.0f,  0.93878f };

        const float injL = preL * inGain;
        const float injR = preR * inGain;
        for (int i = 0; i < 8; ++i)
            delays[static_cast<size_t>(i)].push(x[i] + bL[i] * injL + bR[i] * injR);

        // 8. Colorless FDN unit-norm, L/R-orthogonal output extraction (dot(cL, cR) = 0)
        static constexpr float cL[8] = {  0.53946f,  0.13986f, -0.45954f, -0.17982f,  0.47952f, -0.15984f, -0.41958f,  0.11988f };
        static constexpr float cR[8] = { -0.13986f,  0.53946f,  0.17982f, -0.45954f,  0.15984f,  0.47952f, -0.11988f, -0.41958f };

        float sumL = 0.0f, sumR = 0.0f;
        for (int i = 0; i < 8; ++i) {
            sumL += x[i] * cL[i];
            sumR += x[i] * cR[i];
        }
        outL = sumL;
        outR = sumR;
    }

private:
    float sampleRate = 48000.0f;
    StereoInputDiffuser inDiff;
    ModDelayLine vnDelayL, vnDelayR;
    std::array<float, kVelvetTaps> vnSampL{};
    std::array<float, kVelvetTaps> vnSampR{};
    std::array<float, kVelvetTaps> vnWeightL{};
    std::array<float, kVelvetTaps> vnWeightR{};

    std::array<ModDelayLine, 8> delays;
    std::array<ModDelayLine, 8> scatDelays;
    std::array<float, 8> scatDelaySamp{};
    std::array<float, 8> lpState{};
    std::array<float, 8> bassState{};
    std::array<float, 8> lfoSin{};
    std::array<float, 8> lfoCos{};
    std::array<float, 8> lfoCosInc{};
    std::array<float, 8> lfoSinInc{};
    std::array<float, 8> baseDelaySamp{};
    std::array<float, 8> fbGain{};
    std::array<float, 8> hiAlpha{};
    std::array<float, 8> bassBeta{};

    std::array<float, 4> rotLfoSin{};
    std::array<float, 4> rotLfoCos{};
    std::array<float, 4> rotCosInc{};
    std::array<float, 4> rotSinInc{};

    float dampCoeff = 0.5f, oneMinusDamp = 0.5f;
    float bassLpCoeff = 0.03f;
    float modSamp = 0.0f, rotModDepth = 0.1f, rotDiffScale = 0.8f;
    float vnDryGain = 0.7f, vnWetGain = 0.7f;
    float targetScale = 1.0f, smoothedScale = 1.0f, sizeSlewCoeff = 0.001f;
    float inGain = 0.5f;
};

// =========================================================================
// Engine 1: Modernized Dattorro 4-Branch Hadamard Figure-8 Tank (v2.3)
// (Plate, Vintage 80s, Lush, Shimmer)
// Upgrades:
// - Transparent high-threshold soft-clipper (replaces 4x std::tanh/sample)
// - Sample-rate independent, length-proportional 2-band HF/LF damping
// - Zero-cost integer multi-tap stereo output extraction
// - Transparent tank DC blocker & smoothed shimmer feedback
// - 100% ReverbParams & preset compatible
// =========================================================================
class DattorroEngine {
public:
    void prepare(double sr) {
        sampleRate = static_cast<float>(sr);
        inDiff.prepare(sr);

        for (int b = 0; b < 4; ++b) {
            const auto ub = static_cast<size_t>(b);
            tankAp[ub].prepare(static_cast<int>(sr * 0.08));
            tankD[ub].prepare(static_cast<int>(sr * 0.35));

            const float ph = static_cast<float>(b) * (juce::MathConstants<float>::twoPi * 0.25f);
            lfoSin[ub] = std::sin(ph);
            lfoCos[ub] = std::cos(ph);
        }
        shimmerDelay.prepare(static_cast<int>(sr * 0.15));

        // Sample-rate independent envelope, size slew, bass crossover & DC blocker
        fastEnvAttack  = 1.0f - std::exp(-1.0f / (0.0015f * sampleRate)); // 1.5 ms
        fastEnvRelease = 1.0f - std::exp(-1.0f / (0.025f  * sampleRate)); // 25 ms
        slowEnvCoeff   = 1.0f - std::exp(-1.0f / (0.065f  * sampleRate)); // 65 ms
        sizeSlewCoeff  = 1.0f - std::exp(-1.0f / (0.030f  * sampleRate)); // 30 ms smooth morph
        bassLpCoeff    = 1.0f - std::exp(-juce::MathConstants<float>::twoPi * 220.0f / sampleRate);
        dcCoeff        = 1.0f - (juce::MathConstants<float>::twoPi * 7.0f / sampleRate);
        shimLpCoeff    = std::exp(-juce::MathConstants<float>::twoPi * 8000.0f / sampleRate);

        // Slow incommensurate drift LFOs (~0.113 Hz and ~0.179 Hz) for non-periodic wander
        const float dInc1 = juce::MathConstants<float>::twoPi * 0.113f / sampleRate;
        const float dInc2 = juce::MathConstants<float>::twoPi * 0.179f / sampleRate;
        driftCosInc1 = std::cos(dInc1); driftSinInc1 = std::sin(dInc1);
        driftCosInc2 = std::cos(dInc2); driftSinInc2 = std::sin(dInc2);

        reset();
    }

    void reset() {
        inDiff.reset();
        for (int b = 0; b < 4; ++b) {
            const auto ub = static_cast<size_t>(b);
            tankAp[ub].reset();
            tankD[ub].reset();
            lpState[ub] = 0.0f;
            bassState[ub] = 0.0f;
            dcIn[ub] = 0.0f;
            dcOut[ub] = 0.0f;
            branchState[ub] = 0.0f;
        }
        shimmerDelay.reset();
        shimLpState = 0.0f;
        fastEnvL = fastEnvR = slowEnvL = slowEnvR = 0.0f;
        shimPhase = 0.0f;
        driftSin1 = 0.0f; driftCos1 = 1.0f;
        driftSin2 = 0.5f; driftCos2 = 0.8660254f;
        smoothedScale = targetScale;
    }

    void updateBlock(const ReverbParams& p) noexcept {
        static constexpr float modeSize[4]    = { 0.88f, 1.05f, 1.35f, 1.45f };
        static constexpr float apBaseMs[4]    = { 11.3f, 13.1f, 15.7f, 17.3f };
        static constexpr float delayBaseMs[4] = { 56.7f, 48.9f, 64.3f, 53.7f };
        static constexpr float lfoRatios[4]   = { 0.73f, 1.00f, 1.37f, 1.61f };
        // Prime fractional mid-line tap ratios for denser stereo extraction
        static constexpr float midTapFrac[4]  = { 0.37f, 0.59f, 0.43f, 0.67f };

        inDiff.setDiffusion(p.diffusion, 0.20f, 0.75f, 0.625f);
        tankApGain = 0.32f + 0.26f * std::clamp(p.diffusion, 0.0f, 1.0f);

        isShimmer = (p.subMode == 3);
        targetScale = std::clamp(p.size, 0.4f, 2.0f) * modeSize[std::clamp(p.subMode, 0, 3)];
        if (smoothedScale <= 0.01f)
            smoothedScale = targetScale;

        // Length-proportional 2-band attenuation (full sample-rate independence)
        const float safeDecay = std::max(0.2f, p.decay);
        const float clampedDamp = std::clamp(p.damping, 500.0f, 18000.0f);
        const float normDamp = std::clamp((std::log(clampedDamp) - std::log(500.0f))
                                        / (std::log(18000.0f) - std::log(500.0f)), 0.0f, 1.0f);
        const float tHi = std::max(0.08f, safeDecay * (0.14f + 0.80f * std::pow(normDamp, 1.30f)));
        const float tLo = std::max(0.08f, safeDecay / (1.0f + 4.5f * std::clamp(p.bassDamp, 0.0f, 1.0f)));

        damp = std::exp(-juce::MathConstants<float>::twoPi * clampedDamp / sampleRate);
        oneMinusDamp = 1.0f - damp;
        const float lNyq = (1.0f - damp) / (1.0f + damp);
        const float invOneMinusLnyq = 1.0f / std::max(1e-5f, 1.0f - lNyq);

        const float baseInc = juce::MathConstants<float>::twoPi * p.modRate / sampleRate;
        const float maxGain = isShimmer ? 0.86f : 0.962f;

        float avgGain = 0.0f;
        for (int b = 0; b < 4; ++b) {
            const auto ub = static_cast<size_t>(b);
            apBaseSamp[ub]    = apBaseMs[b]    * 0.001f * sampleRate;
            delayBaseSamp[ub] = delayBaseMs[b] * 0.001f * sampleRate;
            midTapSamp[ub]    = std::max(4, static_cast<int>(delayBaseSamp[ub] * targetScale * midTapFrac[b]));

            const float loopSec = (apBaseMs[b] + delayBaseMs[b]) * targetScale * 0.001f;
            const float gMid = std::clamp(std::pow(10.0f, -3.0f * loopSec / safeDecay), 0.15f, maxGain);
            const float gHi  = std::clamp(std::pow(10.0f, -3.0f * loopSec / tHi), 0.02f, gMid);
            const float gLo  = std::clamp(std::pow(10.0f, -3.0f * loopSec / tLo), 0.02f, gMid);

            decayGain[ub] = gMid;
            hiAlpha[ub]   = std::clamp((1.0f - (gHi / gMid)) * invOneMinusLnyq, 0.0f, 1.0f);
            bassBeta[ub]  = std::clamp(1.0f - (gLo / gMid), 0.0f, 0.92f);
            avgGain += gMid;

            const float inc = baseInc * lfoRatios[b];
            lfoCosInc[ub] = std::cos(inc);
            lfoSinInc[ub] = std::sin(inc);

            const float magSq = lfoSin[ub] * lfoSin[ub] + lfoCos[ub] * lfoCos[ub];
            if (magSq > 0.0001f) {
                const float invMag = 1.0f / std::sqrt(magSq);
                lfoSin[ub] *= invMag;
                lfoCos[ub] *= invMag;
            }
        }

        // Re-normalize slow drift quadrature oscillators
        const float dMag1 = std::sqrt(driftSin1 * driftSin1 + driftCos1 * driftCos1);
        if (dMag1 > 0.0001f) { driftSin1 /= dMag1; driftCos1 /= dMag1; }
        const float dMag2 = std::sqrt(driftSin2 * driftSin2 + driftCos2 * driftCos2);
        if (dMag2 > 0.0001f) { driftSin2 /= dMag2; driftCos2 /= dMag2; }

        avgGain *= 0.25f;
        shimGain = isShimmer ? std::min(0.22f, 0.95f - avgGain) : 0.0f;

        // Decay-dependent input compensation prevents buildup at long decays
        const float decayComp = std::clamp(std::sqrt(std::max(0.01f, 1.0f - avgGain * avgGain)), 0.18f, 1.0f);
        inInjectGain = 0.52f * decayComp;

        modSampDelay = p.modDepth * 0.0024f * sampleRate;
        modSampAp    = p.modDepth * 0.00075f * sampleRate;
        shimWinSamp  = 0.045f * sampleRate;
        shimInc      = 1.0f / std::max(16.0f, shimWinSamp);
    }

    inline void processSample(float inL, float inR, float& outL, float& outR) noexcept {
        // 1. Transient-aware input conditioning
        const float absL = std::abs(inL);
        const float absR = std::abs(inR);
        fastEnvL += ((absL > fastEnvL) ? fastEnvAttack : fastEnvRelease) * (absL - fastEnvL);
        fastEnvR += ((absR > fastEnvR) ? fastEnvAttack : fastEnvRelease) * (absR - fastEnvR);
        slowEnvL += slowEnvCoeff * (absL - slowEnvL);
        slowEnvR += slowEnvCoeff * (absR - slowEnvR);

        const float spikeL = std::max(0.0f, fastEnvL - slowEnvL * 1.35f);
        const float spikeR = std::max(0.0f, fastEnvR - slowEnvR * 1.35f);
        const float condL = inL / (1.0f + 0.55f * spikeL);
        const float condR = inR / (1.0f + 0.55f * spikeR);

        // 2. True stereo parallel L/R input diffusion
        float diffL = 0.0f, diffR = 0.0f;
        inDiff.process(condL, condR, diffL, diffR);

        // 3. Smoothly slew variable tank scale ("Size")
        smoothedScale += sizeSlewCoeff * (targetScale - smoothedScale);

        // 4. Advance non-periodic drift LFOs
        const float ds1 = driftSin1, dc1 = driftCos1;
        driftSin1 = ds1 * driftCosInc1 + dc1 * driftSinInc1;
        driftCos1 = dc1 * driftCosInc1 - ds1 * driftSinInc1;

        const float ds2 = driftSin2, dc2 = driftCos2;
        driftSin2 = ds2 * driftCosInc2 + dc2 * driftSinInc2;
        driftCos2 = dc2 * driftCosInc2 - ds2 * driftSinInc2;

        // 5. Orthogonal 4x4 Hadamard cross-coupling of the 4 figure-8 branches
        float fb[4] = { branchState[0], branchState[1], branchState[2], branchState[3] };
        {
            const float a0 = fb[0] + fb[1];
            const float a1 = fb[0] - fb[1];
            const float a2 = fb[2] + fb[3];
            const float a3 = fb[2] - fb[3];
            fb[0] = 0.5f * (a0 + a2);
            fb[1] = 0.5f * (a1 + a3);
            fb[2] = 0.5f * (a0 - a2);
            fb[3] = 0.5f * (a1 - a3);
        }

        // Stereo injection preserves L/R localization across branches (0,2 = L; 1,3 = R)
        const float injL = diffL * inInjectGain;
        const float injR = diffR * inInjectGain;
        float branchIn[4] = {
            fb[0] + injL,
            fb[1] + injR,
            fb[2] + injL * 0.72f,
            fb[3] + injR * 0.72f
        };

        // Optional dual-window octave shimmer injection (with 8 kHz smoothing LPF)
        if (isShimmer) {
            shimPhase += shimInc;
            if (shimPhase >= 1.0f) shimPhase -= 1.0f;
            float ph2 = shimPhase + 0.5f;
            if (ph2 >= 1.0f) ph2 -= 1.0f;

            const float w1 = 4.0f * shimPhase * (1.0f - shimPhase);
            const float w2 = 4.0f * ph2 * (1.0f - ph2);
            const float d1 = (1.0f - shimPhase) * shimWinSamp + 4.0f;
            const float d2 = (1.0f - ph2) * shimWinSamp + 4.0f;
            const float rawShim = shimmerDelay.read(d1) * w1 + shimmerDelay.read(d2) * w2;
            shimLpState = rawShim * (1.0f - shimLpCoeff) + shimLpState * shimLpCoeff;
            shimmerDelay.push(0.25f * (branchState[0] + branchState[1] + branchState[2] + branchState[3]));

            const float shimInj = shimLpState * shimGain;
            for (int b = 0; b < 4; ++b)
                branchIn[b] += shimInj;
        }

        // 6. Process all 4 branches (Transparent Soft-Limit -> Mod AP -> Mod Delay -> 2-Band Damping + DC Block)
        float apOut[4];
        float dOut[4];
        const float driftA = 0.22f * ds1;
        const float driftB = 0.22f * ds2;

        for (int b = 0; b < 4; ++b) {
            const auto ub = static_cast<size_t>(b);
            const float sVal = lfoSin[ub];
            const float cVal = lfoCos[ub];
            lfoSin[ub] = sVal * lfoCosInc[ub] + cVal * lfoSinInc[ub];
            lfoCos[ub] = cVal * lfoCosInc[ub] - sVal * lfoSinInc[ub];

            const float nonPeriodicMod = sVal + ((b & 1) == 0 ? driftA : driftB);

            // Transparent high-threshold soft-limiter (zero distortion below ±1.25, no std::tanh)
            const float xIn = fastSoftLimit(branchIn[b]);

            // Modulated tank all-pass diffuser (4-point Hermite read)
            const float apDelay = apBaseSamp[ub] * smoothedScale - nonPeriodicMod * modSampAp;
            const float apRead = tankAp[ub].read(apDelay);
            const float apV = xIn - tankApGain * apRead;
            tankAp[ub].push(apV);
            apOut[b] = apRead + tankApGain * apV;

            // Modulated main tank delay line (4-point Hermite read)
            tankD[ub].push(apOut[b]);
            const float dDelay = delayBaseSamp[ub] * smoothedScale + nonPeriodicMod * modSampDelay;
            float sig = tankD[ub].read(dDelay);
            dOut[b] = sig;

            // Length-proportional 1-pole HF shelf damping (strictly passive)
            lpState[ub] = sig * oneMinusDamp + lpState[ub] * damp;
            sig += hiAlpha[ub] * (lpState[ub] - sig);

            // Length-proportional 1-pole LF bass damping (strictly passive)
            bassState[ub] += bassLpCoeff * (sig - bassState[ub]);
            sig -= bassState[ub] * bassBeta[ub];

            // Transparent ~7 Hz DC blocker
            const float dcY = sig - dcIn[ub] + dcCoeff * dcOut[ub];
            dcIn[ub] = sig;
            dcOut[ub] = dcY;

            branchState[ub] = dcY * decayGain[ub];
        }

        // 7. Classic Dattorro-inspired multi-tap stereo output (zero-cost integer mid-taps)
        const float mid0 = tankD[0].readInt(midTapSamp[0]);
        const float mid1 = tankD[1].readInt(midTapSamp[1]);
        const float mid2 = tankD[2].readInt(midTapSamp[2]);
        const float mid3 = tankD[3].readInt(midTapSamp[3]);

        outL = 0.40f * dOut[0] + 0.30f * dOut[2] + 0.22f * mid1 - 0.18f * mid3
             - 0.18f * apOut[1] + 0.14f * apOut[3];
        outR = 0.40f * dOut[1] + 0.30f * dOut[3] + 0.22f * mid0 - 0.18f * mid2
             - 0.18f * apOut[0] + 0.14f * apOut[2];
    }

private:
    // Strictly linear within [-1.25, 1.25], smooth rational saturation above ±1.25
    static inline float fastSoftLimit(float x) noexcept {
        if (x > 1.25f) {
            const float e = x - 1.25f;
            return 1.25f + (e / (1.0f + e)) * 0.75f;
        }
        if (x < -1.25f) {
            const float e = -x - 1.25f;
            return -1.25f - (e / (1.0f + e)) * 0.75f;
        }
        return x;
    }

    float sampleRate = 48000.0f;
    StereoInputDiffuser inDiff;
    std::array<ModDelayLine, 4> tankAp;
    std::array<ModDelayLine, 4> tankD;
    ModDelayLine shimmerDelay;

    std::array<float, 4> apBaseSamp{};
    std::array<float, 4> delayBaseSamp{};
    std::array<int, 4>   midTapSamp{};
    std::array<float, 4> decayGain{};
    std::array<float, 4> hiAlpha{};
    std::array<float, 4> bassBeta{};
    std::array<float, 4> lfoSin{};
    std::array<float, 4> lfoCos{};
    std::array<float, 4> lfoCosInc{};
    std::array<float, 4> lfoSinInc{};
    std::array<float, 4> lpState{};
    std::array<float, 4> bassState{};
    std::array<float, 4> dcIn{};
    std::array<float, 4> dcOut{};
    std::array<float, 4> branchState{};

    float tankApGain = 0.50f;
    float damp = 0.5f, oneMinusDamp = 0.5f;
    float bassLpCoeff = 0.028f, dcCoeff = 0.999f;
    float inInjectGain = 0.45f, shimGain = 0.0f;
    float modSampDelay = 0.0f, modSampAp = 0.0f;

    float targetScale = 1.0f, smoothedScale = 1.0f, sizeSlewCoeff = 0.001f;
    float fastEnvL = 0.0f, fastEnvR = 0.0f, slowEnvL = 0.0f, slowEnvR = 0.0f;
    float fastEnvAttack = 0.01f, fastEnvRelease = 0.001f, slowEnvCoeff = 0.0005f;

    float driftSin1 = 0.0f, driftCos1 = 1.0f, driftCosInc1 = 1.0f, driftSinInc1 = 0.0f;
    float driftSin2 = 0.5f, driftCos2 = 0.8660254f, driftCosInc2 = 1.0f, driftSinInc2 = 0.0f;

    float shimPhase = 0.0f, shimWinSamp = 2048.0f, shimInc = 0.0005f;
    float shimLpCoeff = 0.35f, shimLpState = 0.0f;
    bool isShimmer = false;
};

// =========================================================================
// Engine 2: Modernized Non-Linear 64-Tap Velvet-Noise Engine
// (Gated, Reverse, Bloom, Early ER)
// Features:
// - True stereo 4-stage L/R input diffusion
// - Stratified velvet-noise tap placement with independent L/R polarities
//   (eliminates comb-filtering buzz & mono phase cancellation)
// - Per-mode RMS energy normalization for consistent loudness across voicings
// - 4-zone cascaded progressive air absorption (later taps darken faster)
// - Smooth 25 ms slewed window scaling for zipper-free Decay/Size sweeps
// - Multi-phase quadrature LFO tap modulation (tapered near gate edges)
// - 1-pole Bass Damping subtraction
// =========================================================================
class NonLinEngine {
public:
    static constexpr int kTaps = 32;  // 32 stereo pairs = 64 taps total
    static constexpr int kZones = 4;  // 8 taps per chronological damping zone

    void prepare(double sr) {
        sampleRate = static_cast<float>(sr);
        inDiff.prepare(sr);
        delayL.prepare(static_cast<int>(sr * 1.65));
        delayR.prepare(static_cast<int>(sr * 1.65));

        // Deterministic PRNG for stratified velvet-noise tap grid & decorrelated polarities
        auto nextRand01 = [](uint32_t& state) noexcept -> float {
            state = state * 1664525u + 1013904223u;
            return static_cast<float>((state >> 8) & 0x00FFFFFFu) / 16777216.0f;
        };

        uint32_t seedL = 0x5A3C91E7u;
        uint32_t seedR = 0x9E3779B9u;

        // Balanced pseudorandom sign tables (+/-1) independently decorrelated for L and R
        static constexpr float signTableL[kTaps] = {
             1.0f, -1.0f, -1.0f,  1.0f,  1.0f,  1.0f, -1.0f, -1.0f,
            -1.0f,  1.0f,  1.0f, -1.0f,  1.0f, -1.0f, -1.0f,  1.0f,
             1.0f, -1.0f,  1.0f,  1.0f, -1.0f, -1.0f,  1.0f, -1.0f,
            -1.0f,  1.0f, -1.0f,  1.0f,  1.0f, -1.0f, -1.0f,  1.0f
        };
        static constexpr float signTableR[kTaps] = {
             1.0f,  1.0f, -1.0f, -1.0f, -1.0f,  1.0f,  1.0f, -1.0f,
            -1.0f, -1.0f,  1.0f, -1.0f,  1.0f,  1.0f, -1.0f,  1.0f,
            -1.0f,  1.0f,  1.0f, -1.0f,  1.0f, -1.0f,  1.0f,  1.0f,
             1.0f, -1.0f, -1.0f,  1.0f, -1.0f, -1.0f,  1.0f, -1.0f
        };

        for (int i = 0; i < kTaps; ++i) {
            const auto ui = static_cast<size_t>(i);
            const float slotStart = static_cast<float>(i) / static_cast<float>(kTaps);
            const float slotWidth = 1.0f / static_cast<float>(kTaps);

            // Stratified jitter within [0.15, 0.85] of each slot keeps taps chronological & buzz-free
            const float jL = 0.15f + 0.70f * nextRand01(seedL);
            const float jR = 0.15f + 0.70f * nextRand01(seedR);

            tapNormU[ui]    = (static_cast<float>(i) + 0.5f) / static_cast<float>(kTaps);
            tapPosNormL[ui] = std::clamp(slotStart + jL * slotWidth, 0.005f, 0.995f);
            tapPosNormR[ui] = std::clamp(slotStart + jR * slotWidth, 0.005f, 0.995f);
            tapSignL[ui]    = signTableL[i];
            tapSignR[ui]    = signTableR[i];
        }

        for (int l = 0; l < 4; ++l) {
            const auto ul = static_cast<size_t>(l);
            const float ph = static_cast<float>(l) * (juce::MathConstants<float>::twoPi * 0.25f);
            lfoSin[ul] = std::sin(ph);
            lfoCos[ul] = std::cos(ph);
        }

        winSlewCoeff = 1.0f - std::exp(-1.0f / (0.025f * sampleRate)); // 25 ms smooth window slew
        lastSubMode = -1;
        reset();
    }

    void reset() {
        inDiff.reset();
        delayL.reset();
        delayR.reset();
        lpL.fill(0.0f);
        lpR.fill(0.0f);
        hpL = hpR = 0.0f;
        smoothedWinSamp = targetWinSamp;
    }

    void updateBlock(const ReverbParams& p) noexcept {
        inDiff.setDiffusion(p.diffusion, 0.10f, 0.65f, 0.54f);

        const float winSec = std::clamp((0.12f + p.decay * 0.14f) * p.size, 0.08f, 1.45f);
        targetWinSamp = winSec * sampleRate;
        if (smoothedWinSamp <= 1.0f)
            smoothedWinSamp = targetWinSamp;

        damp = std::exp(-juce::MathConstants<float>::twoPi * std::clamp(p.damping, 500.0f, 18000.0f) / sampleRate);
        oneMinusDamp = 1.0f - damp;

        bassCoeff = std::clamp(p.bassDamp * 0.015f, 0.0001f, 0.02f);
        bassAmt   = p.bassDamp;

        // 4 prime-spread quadrature LFOs for multi-phase tap modulation
        static constexpr float lfoRatios[4] = { 0.79f, 1.00f, 1.27f, 1.53f };
        const float baseInc = juce::MathConstants<float>::twoPi * p.modRate / sampleRate;
        for (int l = 0; l < 4; ++l) {
            const auto ul = static_cast<size_t>(l);
            const float inc = baseInc * lfoRatios[l];
            lfoCosInc[ul] = std::cos(inc);
            lfoSinInc[ul] = std::sin(inc);

            const float magSq = lfoSin[ul] * lfoSin[ul] + lfoCos[ul] * lfoCos[ul];
            if (magSq > 0.0001f) {
                const float invMag = 1.0f / std::sqrt(magSq);
                lfoSin[ul] *= invMag;
                lfoCos[ul] *= invMag;
            }
        }
        modSamp = p.modDepth * 0.0018f * sampleRate;

        const bool modeChanged = (p.subMode != lastSubMode);
        if (modeChanged) {
            lastSubMode = p.subMode;
            std::array<float, kTaps> rawEnv{};
            float sumSq = 0.0f;

            for (int i = 0; i < kTaps; ++i) {
                const auto ui = static_cast<size_t>(i);
                const float u = tapNormU[ui];
                float env = 1.0f;
                float mScale = 1.0f;

                if (p.subMode == 0) {
                    // Gated: flat body with smooth cosine cutoff; taper modulation near gate edge
                    env = (u < 0.88f) ? 1.0f
                                      : 0.5f * (1.0f + std::cos(juce::MathConstants<float>::pi * (u - 0.88f) / 0.12f));
                    mScale = (u < 0.78f) ? 0.65f : std::max(0.0f, (0.90f - u) / 0.12f) * 0.65f;
                } else if (p.subMode == 1) {
                    // Reverse: cubic swell; taper modulation near final cutoff
                    env = (u < 0.96f) ? (0.08f + 0.92f * u * u * u) : 0.0f;
                    mScale = (u < 0.86f) ? 0.95f : std::max(0.0f, (0.96f - u) / 0.10f) * 0.95f;
                } else if (p.subMode == 2) {
                    // Bloom: raised-cosine swell with full lush modulation
                    env = 0.5f * (1.0f - std::cos(juce::MathConstants<float>::twoPi * u));
                    mScale = 1.0f;
                } else {
                    // Early ER: fast exponential cluster with subtle movement
                    env = std::exp(-3.2f * u);
                    mScale = 0.45f;
                }

                rawEnv[ui] = env;
                tapModScale[ui] = mScale;
                sumSq += env * env;
            }

            // Per-mode RMS energy normalization keeps perceived loudness matched across voicings
            const float rmsNorm = 1.0f / std::sqrt(std::max(1e-6f, sumSq));
            for (int i = 0; i < kTaps; ++i) {
                const auto ui = static_cast<size_t>(i);
                tapWeightL[ui] = rawEnv[ui] * tapSignL[ui] * rmsNorm;
                tapWeightR[ui] = rawEnv[ui] * tapSignR[ui] * rmsNorm;
            }
        }
    }

    inline void processSample(float inL, float inR, float& outL, float& outR) noexcept {
        float diffL = 0.0f, diffR = 0.0f;
        inDiff.process(inL, inR, diffL, diffR);

        delayL.push(diffL);
        delayR.push(diffR);

        // Smoothly slew window length for zipper-free Decay/Size automation
        smoothedWinSamp += winSlewCoeff * (targetWinSamp - smoothedWinSamp);

        // Advance 4 quadrature LFOs
        float modVal[4];
        for (int l = 0; l < 4; ++l) {
            const auto ul = static_cast<size_t>(l);
            const float sVal = lfoSin[ul];
            const float cVal = lfoCos[ul];
            lfoSin[ul] = sVal * lfoCosInc[ul] + cVal * lfoSinInc[ul];
            lfoCos[ul] = cVal * lfoCosInc[ul] - sVal * lfoSinInc[ul];
            modVal[l] = sVal * modSamp;
        }

        // Accumulate taps into 4 chronological zones (8 taps each) for progressive air absorption
        float zoneL[kZones] = { 0.0f, 0.0f, 0.0f, 0.0f };
        float zoneR[kZones] = { 0.0f, 0.0f, 0.0f, 0.0f };

        for (int i = 0; i < kTaps; ++i) {
            const auto ui = static_cast<size_t>(i);
            const int zone = i >> 3;
            const float m = modVal[i & 3] * tapModScale[ui];

            const float dL = tapPosNormL[ui] * smoothedWinSamp + m;
            const float dR = tapPosNormR[ui] * smoothedWinSamp - m;

            zoneL[zone] += delayL.read(dL) * tapWeightL[ui];
            zoneR[zone] += delayR.read(dR) * tapWeightR[ui];
        }

        // Cascaded 4-stage progressive air absorption (Horner chain):
        // Zone 3 (latest) passes through 4 LPF poles -> Zone 0 (earliest) passes through 1 pole
        lpL[3] = zoneL[3] * oneMinusDamp + lpL[3] * damp;
        lpL[2] = (zoneL[2] + lpL[3]) * oneMinusDamp + lpL[2] * damp;
        lpL[1] = (zoneL[1] + lpL[2]) * oneMinusDamp + lpL[1] * damp;
        lpL[0] = (zoneL[0] + lpL[1]) * oneMinusDamp + lpL[0] * damp;

        lpR[3] = zoneR[3] * oneMinusDamp + lpR[3] * damp;
        lpR[2] = (zoneR[2] + lpR[3]) * oneMinusDamp + lpR[2] * damp;
        lpR[1] = (zoneR[1] + lpR[2]) * oneMinusDamp + lpR[1] * damp;
        lpR[0] = (zoneR[0] + lpR[1]) * oneMinusDamp + lpR[0] * damp;

        // 1-pole bass damping subtraction
        float sigL = lpL[0];
        float sigR = lpR[0];
        hpL += bassCoeff * (sigL - hpL);
        hpR += bassCoeff * (sigR - hpR);
        outL = sigL - hpL * bassAmt;
        outR = sigR - hpR * bassAmt;
    }

private:
    float sampleRate = 48000.0f;
    StereoInputDiffuser inDiff;
    ModDelayLine delayL, delayR;

    std::array<float, kTaps> tapNormU{};
    std::array<float, kTaps> tapPosNormL{};
    std::array<float, kTaps> tapPosNormR{};
    std::array<float, kTaps> tapSignL{};
    std::array<float, kTaps> tapSignR{};
    std::array<float, kTaps> tapWeightL{};
    std::array<float, kTaps> tapWeightR{};
    std::array<float, kTaps> tapModScale{};

    std::array<float, 4> lfoSin{};
    std::array<float, 4> lfoCos{};
    std::array<float, 4> lfoCosInc{};
    std::array<float, 4> lfoSinInc{};

    std::array<float, kZones> lpL{};
    std::array<float, kZones> lpR{};
    float hpL = 0.0f, hpR = 0.0f;

    float targetWinSamp = 4800.0f, smoothedWinSamp = 4800.0f, winSlewCoeff = 0.001f;
    float damp = 0.5f, oneMinusDamp = 0.5f;
    float bassCoeff = 0.002f, bassAmt = 0.15f;
    float modSamp = 0.0f;
    int lastSubMode = -1;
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
