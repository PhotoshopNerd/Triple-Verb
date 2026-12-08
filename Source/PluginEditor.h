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

    struct TripleEngineRow {
        int engineId = 0;
        juce::TextButton upBtn { "^" };
        juce::TextButton downBtn { "v" };
        juce::TextButton enableBtn;
        juce::ComboBox categoryBox;
        juce::ComboBox presetBox;
        std::vector<int> filteredPresetIndices;

        std::array<std::unique_ptr<HardwareKnob>, 5> stripKnobs; // Low, Mid, High, Pan, Level
    };

    void addKnob(const juce::String& paramID, const juce::String& displayName, const juce::String& suffix);
    void setupPresetBar();
    void setupTripleVerbInterface();
    void refreshPresetDropdown();
    void refreshTripleRowDropdowns(int engineId, bool selectActivePreset);
    void moveTripleEngine(int engineId, int deltaSlot);
    void updateHardwareSwitches();
    void updateModeVisibility();
    void setChoiceParam(const char* paramID, int index);
    void setBoolParam(const char* paramID, bool value);
    void promptSaveUserPreset();

    TripleVerbAudioProcessor& audioProcessor;
    TripleVerbLookAndFeel lookAndFeel;
    TailVisualizer visualizer;

    // Top Preset Bar
    juce::ComboBox categoryBox;
    juce::ComboBox presetBox;
    juce::TextButton prevBtn { "<" }, nextBtn { ">" }, saveBtn { "SAVE" }, initBtn { "INIT" };
    std::vector<int> filteredPresetIndices;

    // Triple-Verb master mode toggle (always visible)
    juce::TextButton tripleModeBtn { "TRIPLE-VERB" };

    // Single-mode topology switches
    std::array<juce::TextButton, 3> engineBtns;
    std::array<juce::TextButton, 4> subModeBtns;
    std::array<juce::TextButton, 3> eraBtns;

    // Triple-Verb mode bar controls (Routing + Master Wet/Dry Mix slider)
    std::array<juce::TextButton, 2> routingBtns;
    juce::Slider tripleMasterMixSlider;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> tripleMasterMixAttachment;

    // Single-mode knobs
    std::vector<std::unique_ptr<HardwareKnob>> knobs;

    // Triple-Verb 3 engine strips (indexed by engineId: 0=FDN, 1=Dattorro, 2=Non-Lin)
    std::array<TripleEngineRow, 3> tripleRows;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(TripleVerbAudioProcessorEditor)
};
