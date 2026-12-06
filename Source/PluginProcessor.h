#pragma once
#include <JuceHeader.h>
#include "ReverbEngines.h"
#include "PresetManager.h"
#include "VisualizerFIFO.h"

class TripleVerbAudioProcessor : public juce::AudioProcessor {
public:
    TripleVerbAudioProcessor();
    ~TripleVerbAudioProcessor() override = default;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}

    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 20.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}

    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    PresetManager& getPresetManager() { return presetManager; }
    VisualizerFIFO& getVisualizerFIFO() { return visualizerFIFO; }

    juce::AudioProcessorValueTreeState apvts;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

    PresetManager presetManager;
    VisualizerFIFO visualizerFIFO;

    ModDelayLine preDelayL, preDelayR;
    FDN8Engine fdnEngine;
    DattorroEngine dattorroEngine;
    NonLinEngine nonLinEngine;
    EraColorStage eraStage;

    juce::SmoothedValue<float> smoothPreDelay;
    juce::SmoothedValue<float> smoothMix;
    juce::SmoothedValue<float> smoothWidth;

    double currentSampleRate = 48000.0;
    int lastEngine = 0;
    float hpL = 0.0f, hpR = 0.0f;
    float lpL = 0.0f, lpR = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(TripleVerbAudioProcessor)
};
