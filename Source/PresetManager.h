#pragma once
#include <JuceHeader.h>
#include <vector>

struct ReverbPreset {
    juce::String name;
    juce::String category;
    bool isFactory = true;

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
    float lowCut    = 60.0f;
    float highCut   = 16000.0f;
    float width     = 1.0f;
    float mix       = 0.35f;
};

class PresetManager {
public:
    explicit PresetManager(juce::AudioProcessorValueTreeState& apvtsRef);

    void loadFactoryPresetsFromBinary();
    void scanUserPresets();

    juce::StringArray getCategories() const;
    std::vector<int> getPresetIndicesForCategory(const juce::String& category) const;
    juce::StringArray getCategoriesForEngine(int engineId) const;
    std::vector<int> getPresetIndicesForEngineAndCategory(int engineId, const juce::String& category) const;
    const std::vector<ReverbPreset>& getAllPresets() const { return presets; }

    int getCurrentPresetIndex() const { return currentIndex; }
    juce::String getCurrentPresetName() const;
    juce::String getCurrentCategory() const;

    void loadPreset(int globalIndex);
    void nextPreset();
    void prevPreset();
    void initPreset();

    bool saveUserPreset(const juce::String& presetName);
    juce::File getUserPresetDirectory() const;

private:
    void applyPresetToAPVTS(const ReverbPreset& p);
    ReverbPreset captureCurrentState(const juce::String& name, const juce::String& category) const;
    static ReverbPreset parsePresetVar(const juce::var& obj, bool isFactory);
    static juce::var serializePreset(const ReverbPreset& p);

    juce::AudioProcessorValueTreeState& apvts;
    std::vector<ReverbPreset> presets;
    int currentIndex = 0;
};
