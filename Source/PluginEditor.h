#pragma once
#include <JuceHeader.h>
#include "PluginProcessor.h"
#include "TripleVerbLookAndFeel.h"
#include "TailVisualizer.h"
#include <array>
#include <vector>

class TripleVerbAudioProcessorEditor : public juce::AudioProcessorEditor,
                                       private juce::AudioProcessorValueTreeState::Listener {
public:
    explicit TripleVerbAudioProcessorEditor(TripleVerbAudioProcessor&);
    ~TripleVerbAudioProcessorEditor() override;

    void paint(juce::Graphics&) override;
    void resized() override;

private:
    void parameterChanged(const juce::String& parameterID, float newValue) override;

    struct HardwareKnob {
        juce::Slider slider;
        juce::Label label;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
    };

    void addKnob(const juce::String& paramID, const juce::String& displayName, const juce::String& suffix);
    void setupPresetBar();
    void refreshPresetDropdown();
    void updateHardwareSwitches();
    void setChoiceParam(const char* paramID, int index);
    void promptSaveUserPreset();

    TripleVerbAudioProcessor& audioProcessor;
    TripleVerbLookAndFeel lookAndFeel;
    TailVisualizer visualizer;

    juce::ComboBox categoryBox;
    juce::ComboBox presetBox;
    juce::TextButton prevBtn { "<" }, nextBtn { ">" }, saveBtn { "SAVE" }, initBtn { "INIT" };
    std::vector<int> filteredPresetIndices;

    std::array<juce::TextButton, 3> engineBtns;
    std::array<juce::TextButton, 4> subModeBtns;
    std::array<juce::TextButton, 3> eraBtns;

    std::vector<std::unique_ptr<HardwareKnob>> knobs;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(TripleVerbAudioProcessorEditor)
};
