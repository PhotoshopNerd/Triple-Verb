#pragma once
#include <JuceHeader.h>
#include <atomic>
#include <array>
#include <cmath>
#include "ReverbEngines.h"
#include "PresetManager.h"
#include "VisualizerFIFO.h"

// =========================================================================
// Lightweight Zero-Allocation Stereo 3-Band Channel Strip EQ (RBJ Biquads)
// Low Shelf (200 Hz), Mid Peak (1200 Hz), High Shelf (5000 Hz)
// =========================================================================
class StereoThreeBandEQ {
public:
    void prepare(double sr) noexcept {
        sampleRate = std::max(8000.0, sr);
        reset();
        updateCoefficients(0.0f, 0.0f, 0.0f, true);
    }

    void reset() noexcept {
        for (auto& b : bands) {
            b.z1L = b.z2L = 0.0f;
            b.z1R = b.z2R = 0.0f;
        }
    }

    void updateCoefficients(float lowDb, float midDb, float highDb, bool force = false) noexcept {
        if (force || std::abs(lowDb - lastLowDb) > 0.01f) {
            lastLowDb = lowDb;
            setLowShelf(bands[0], 200.0, lowDb);
        }
        if (force || std::abs(midDb - lastMidDb) > 0.01f) {
            lastMidDb = midDb;
            setPeak(bands[1], 1200.0, 0.9, midDb);
        }
        if (force || std::abs(highDb - lastHighDb) > 0.01f) {
            lastHighDb = highDb;
            setHighShelf(bands[2], 5000.0, highDb);
        }
    }

    inline void processSample(float& l, float& r) noexcept {
        for (auto& b : bands) {
            const float outL = b.b0 * l + b.z1L;
            b.z1L = b.b1 * l - b.a1 * outL + b.z2L;
            b.z2L = b.b2 * l - b.a2 * outL;
            l = outL;

            const float outR = b.b0 * r + b.z1R;
            b.z1R = b.b1 * r - b.a1 * outR + b.z2R;
            b.z2R = b.b2 * r - b.a2 * outR;
            r = outR;
        }
    }

private:
    struct Biquad {
        float b0 = 1.0f, b1 = 0.0f, b2 = 0.0f;
        float a1 = 0.0f, a2 = 0.0f;
        float z1L = 0.0f, z2L = 0.0f;
        float z1R = 0.0f, z2R = 0.0f;
    };

    void setUnity(Biquad& b) noexcept {
        b.b0 = 1.0f; b.b1 = 0.0f; b.b2 = 0.0f;
        b.a1 = 0.0f; b.a2 = 0.0f;
    }

    void setLowShelf(Biquad& b, double freq, float gainDb) noexcept {
        if (std::abs(gainDb) < 0.05f) { setUnity(b); return; }
        const double A = std::pow(10.0, static_cast<double>(gainDb) / 40.0);
        const double w0 = 2.0 * juce::MathConstants<double>::pi * freq / sampleRate;
        const double cosW = std::cos(w0);
        const double sinW = std::sin(w0);
        const double alpha = sinW * 0.5 * std::sqrt(2.0);
        const double twoSqrtAAlpha = 2.0 * std::sqrt(A) * alpha;

        const double a0 = (A + 1.0) + (A - 1.0) * cosW + twoSqrtAAlpha;
        const double invA0 = 1.0 / a0;
        b.b0 = static_cast<float>((A * ((A + 1.0) - (A - 1.0) * cosW + twoSqrtAAlpha)) * invA0);
        b.b1 = static_cast<float>((2.0 * A * ((A - 1.0) - (A + 1.0) * cosW)) * invA0);
        b.b2 = static_cast<float>((A * ((A + 1.0) - (A - 1.0) * cosW - twoSqrtAAlpha)) * invA0);
        b.a1 = static_cast<float>((-2.0 * ((A - 1.0) + (A + 1.0) * cosW)) * invA0);
        b.a2 = static_cast<float>((((A + 1.0) + (A - 1.0) * cosW - twoSqrtAAlpha)) * invA0);
    }

    void setHighShelf(Biquad& b, double freq, float gainDb) noexcept {
        if (std::abs(gainDb) < 0.05f) { setUnity(b); return; }
        const double A = std::pow(10.0, static_cast<double>(gainDb) / 40.0);
        const double w0 = 2.0 * juce::MathConstants<double>::pi * freq / sampleRate;
        const double cosW = std::cos(w0);
        const double sinW = std::sin(w0);
        const double alpha = sinW * 0.5 * std::sqrt(2.0);
        const double twoSqrtAAlpha = 2.0 * std::sqrt(A) * alpha;

        const double a0 = (A + 1.0) - (A - 1.0) * cosW + twoSqrtAAlpha;
        const double invA0 = 1.0 / a0;
        b.b0 = static_cast<float>((A * ((A + 1.0) + (A - 1.0) * cosW + twoSqrtAAlpha)) * invA0);
        b.b1 = static_cast<float>((-2.0 * A * ((A - 1.0) + (A + 1.0) * cosW)) * invA0);
        b.b2 = static_cast<float>((A * ((A + 1.0) + (A - 1.0) * cosW - twoSqrtAAlpha)) * invA0);
        b.a1 = static_cast<float>((2.0 * ((A - 1.0) - (A + 1.0) * cosW)) * invA0);
        b.a2 = static_cast<float>((((A + 1.0) - (A - 1.0) * cosW - twoSqrtAAlpha)) * invA0);
    }

    void setPeak(Biquad& b, double freq, double Q, float gainDb) noexcept {
        if (std::abs(gainDb) < 0.05f) { setUnity(b); return; }
        const double A = std::pow(10.0, static_cast<double>(gainDb) / 40.0);
        const double w0 = 2.0 * juce::MathConstants<double>::pi * freq / sampleRate;
        const double cosW = std::cos(w0);
        const double sinW = std::sin(w0);
        const double alpha = sinW / (2.0 * Q);

        const double a0 = 1.0 + alpha / A;
        const double invA0 = 1.0 / a0;
        b.b0 = static_cast<float>((1.0 + alpha * A) * invA0);
        b.b1 = static_cast<float>((-2.0 * cosW) * invA0);
        b.b2 = static_cast<float>((1.0 - alpha * A) * invA0);
        b.a1 = static_cast<float>((-2.0 * cosW) * invA0);
        b.a2 = static_cast<float>((1.0 - alpha / A) * invA0);
    }

    double sampleRate = 48000.0;
    std::array<Biquad, 3> bands{};
    float lastLowDb = 0.0f, lastMidDb = 0.0f, lastHighDb = 0.0f;
};

struct TripleEngineDSPState {
    ReverbParams params;
    float lowCut  = 60.0f;
    float highCut = 16000.0f;
    float width   = 1.0f;
};

class TripleVerbAudioProcessor : public juce::AudioProcessor,
                                  private juce::AsyncUpdater {
public:
    static constexpr int kOrderTable[6][3] = {
        { 0, 1, 2 },
        { 0, 2, 1 },
        { 1, 0, 2 },
        { 1, 2, 0 },
        { 2, 0, 1 },
        { 2, 1, 0 }
    };

    static int findOrderIndex(const std::array<int, 3>& ord) noexcept {
        for (int i = 0; i < 6; ++i) {
            if (kOrderTable[i][0] == ord[0] && kOrderTable[i][1] == ord[1] && kOrderTable[i][2] == ord[2])
                return i;
        }
        return 0;
    }

    TripleVerbAudioProcessor();
    ~TripleVerbAudioProcessor() override;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}

    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 20.0; }

    int getNumPrograms() override;
    int getCurrentProgram() override;
    void setCurrentProgram(int index) override;
    const juce::String getProgramName(int index) override;
    void changeProgramName(int, const juce::String&) override {}

    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    PresetManager& getPresetManager() { return presetManager; }
    VisualizerFIFO& getVisualizerFIFO() { return visualizerFIFO; }
    bool isMidiFreezeActive() const noexcept { return midiFreezeActive.load(std::memory_order_relaxed); }

    // Triple-Verb mode preset management (per-engine independent preset slots)
    void setTriplePresetForEngine(int engineId, int globalPresetIndex);
    int getTriplePresetIndexForEngine(int engineId) const noexcept;
    TripleEngineDSPState getTripleEngineStateCopy(int engineId) const noexcept;

    juce::AudioProcessorValueTreeState apvts;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();
    void handleMidiMessages(const juce::MidiBuffer& midiMessages);
    void handleAsyncUpdate() override;
    void initDefaultTriplePresets();
    void resetAllTripleStates();

    PresetManager presetManager;
    VisualizerFIFO visualizerFIFO;

    // Single-mode pre-delay & color stages
    ModDelayLine preDelayL, preDelayR;
    EraColorStage eraStage;

    // Shared 3 DSP reverb engines (used individually in Single mode or simultaneously in Triple-Verb mode)
    FDN8Engine fdnEngine;
    DattorroEngine dattorroEngine;
    NonLinEngine nonLinEngine;

    // Triple-Verb per-engine independent pre-delay, era color, wet filters, and 3-band EQ
    std::array<ModDelayLine, 3> tvPreDelayL;
    std::array<ModDelayLine, 3> tvPreDelayR;
    std::array<EraColorStage, 3> tvEraStage;
    std::array<StereoThreeBandEQ, 3> tvEQ;
    std::array<float, 3> tvHpL{}, tvHpR{}, tvLpL{}, tvLpR{};

    std::array<juce::SmoothedValue<float>, 3> smoothTvPreDelay;
    std::array<juce::SmoothedValue<float>, 3> smoothTvVol;
    std::array<juce::SmoothedValue<float>, 3> smoothTvPan;
    juce::SmoothedValue<float> smoothTripleMix;

    mutable juce::SpinLock triplePresetLock;
    std::array<TripleEngineDSPState, 3> tripleStates{};
    std::array<std::atomic<int>, 3> triplePresetIndices;

    juce::SmoothedValue<float> smoothPreDelay;
    juce::SmoothedValue<float> smoothMix;
    juce::SmoothedValue<float> smoothWidth;

    std::atomic<int> pendingProgramChange { -1 };
    std::atomic<bool> midiFreezeActive { false };

    double currentSampleRate = 48000.0;
    int lastEngine = 0;
    bool wasTripleMode = false;
    float hpL = 0.0f, hpR = 0.0f;
    float lpL = 0.0f, lpR = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(TripleVerbAudioProcessor)
};
