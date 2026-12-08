#include "PresetManager.h"
#include "BinaryData.h"

PresetManager::PresetManager(juce::AudioProcessorValueTreeState& apvtsRef)
    : apvts(apvtsRef)
{
    loadFactoryPresetsFromBinary();
    scanUserPresets();
}

juce::File PresetManager::getUserPresetDirectory() const {
    auto dir = juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
                   .getChildFile("Redtails Audio Lab")
                   .getChildFile("Triple-Verb")
                   .getChildFile("UserPresets");
    if (!dir.exists())
        dir.createDirectory();
    return dir;
}

void PresetManager::loadFactoryPresetsFromBinary() {
    presets.clear();

    juce::String jsonText = juce::String::fromUTF8(
        BinaryData::FactoryPresets_json,
        BinaryData::FactoryPresets_jsonSize);

    auto parsed = juce::JSON::parse(jsonText);
    if (auto* arr = parsed.getArray()) {
        presets.reserve(static_cast<size_t>(arr->size()));
        for (const auto& item : *arr)
            presets.push_back(parsePresetVar(item, true));
    }
}

void PresetManager::scanUserPresets() {
    auto dir = getUserPresetDirectory();
    auto files = dir.findChildFiles(juce::File::findFiles, false, "*.json");
    files.sort();

    for (const auto& f : files) {
        auto parsed = juce::JSON::parse(f.loadFileAsString());
        if (parsed.isObject())
            presets.push_back(parsePresetVar(parsed, false));
    }
}

juce::StringArray PresetManager::getCategories() const {
    juce::StringArray cats;
    cats.add("All");
    for (const auto& p : presets) {
        if (!cats.contains(p.category))
            cats.add(p.category);
    }
    return cats;
}

std::vector<int> PresetManager::getPresetIndicesForCategory(const juce::String& category) const {
    std::vector<int> indices;
    for (int i = 0; i < static_cast<int>(presets.size()); ++i) {
        if (category == "All" || presets[static_cast<size_t>(i)].category == category)
            indices.push_back(i);
    }
    return indices;
}

juce::StringArray PresetManager::getCategoriesForEngine(int engineId) const {
    juce::StringArray cats;
    cats.add("All");
    for (const auto& p : presets) {
        if (p.engine == engineId && !cats.contains(p.category))
            cats.add(p.category);
    }
    return cats;
}

std::vector<int> PresetManager::getPresetIndicesForEngineAndCategory(int engineId, const juce::String& category) const {
    std::vector<int> indices;
    for (int i = 0; i < static_cast<int>(presets.size()); ++i) {
        const auto& p = presets[static_cast<size_t>(i)];
        if (p.engine == engineId && (category == "All" || p.category == category))
            indices.push_back(i);
    }
    return indices;
}

juce::String PresetManager::getCurrentPresetName() const {
    if (currentIndex >= 0 && currentIndex < static_cast<int>(presets.size()))
        return presets[static_cast<size_t>(currentIndex)].name;
    return "Init";
}

juce::String PresetManager::getCurrentCategory() const {
    if (currentIndex >= 0 && currentIndex < static_cast<int>(presets.size()))
        return presets[static_cast<size_t>(currentIndex)].category;
    return "All";
}

void PresetManager::loadPreset(int globalIndex) {
    if (globalIndex < 0 || globalIndex >= static_cast<int>(presets.size()))
        return;

    currentIndex = globalIndex;
    applyPresetToAPVTS(presets[static_cast<size_t>(currentIndex)]);
}

void PresetManager::nextPreset() {
    if (presets.empty()) return;
    loadPreset((currentIndex + 1) % static_cast<int>(presets.size()));
}

void PresetManager::prevPreset() {
    if (presets.empty()) return;
    int prev = (currentIndex - 1 + static_cast<int>(presets.size())) % static_cast<int>(presets.size());
    loadPreset(prev);
}

void PresetManager::initPreset() {
    ReverbPreset init;
    init.name = "Init";
    init.category = "Rooms";
    applyPresetToAPVTS(init);
}

bool PresetManager::saveUserPreset(const juce::String& presetName) {
    auto cleanName = presetName.trim();
    if (cleanName.isEmpty()) return false;

    auto preset = captureCurrentState(cleanName, "User");
    preset.isFactory = false;

    auto file = getUserPresetDirectory().getChildFile(
        juce::File::createLegalFileName(cleanName) + ".json");

    auto jsonStr = juce::JSON::toString(serializePreset(preset), true);
    if (!file.replaceWithText(jsonStr))
        return false;

    // Update existing user preset in place if name matches (prevents duplicates)
    for (size_t i = 0; i < presets.size(); ++i) {
        if (!presets[i].isFactory && presets[i].name.equalsIgnoreCase(cleanName)) {
            presets[i] = preset;
            currentIndex = static_cast<int>(i);
            return true;
        }
    }

    presets.push_back(preset);
    currentIndex = static_cast<int>(presets.size()) - 1;
    return true;
}

void PresetManager::applyPresetToAPVTS(const ReverbPreset& p) {
    auto setParam = [this](const char* id, float value) {
        if (auto* param = apvts.getParameter(id))
            param->setValueNotifyingHost(param->convertTo0to1(value));
    };

    setParam("engine",    static_cast<float>(p.engine));
    setParam("subMode",   static_cast<float>(p.subMode));
    setParam("era",       static_cast<float>(p.era));
    setParam("preDelay",  p.preDelay);
    setParam("decay",     p.decay);
    setParam("size",      p.size);
    setParam("diffusion", p.diffusion);
    setParam("damping",   p.damping);
    setParam("bassDamp",  p.bassDamp);
    setParam("modRate",   p.modRate);
    setParam("modDepth",  p.modDepth);
    setParam("lowCut",    p.lowCut);
    setParam("highCut",   p.highCut);
    setParam("width",     p.width);
    setParam("mix",       p.mix);
}

ReverbPreset PresetManager::captureCurrentState(const juce::String& name, const juce::String& category) const {
    ReverbPreset p;
    p.name      = name;
    p.category  = category;
    p.engine    = static_cast<int>(apvts.getRawParameterValue("engine")->load());
    p.subMode   = static_cast<int>(apvts.getRawParameterValue("subMode")->load());
    p.era       = static_cast<int>(apvts.getRawParameterValue("era")->load());
    p.preDelay  = apvts.getRawParameterValue("preDelay")->load();
    p.decay     = apvts.getRawParameterValue("decay")->load();
    p.size      = apvts.getRawParameterValue("size")->load();
    p.diffusion = apvts.getRawParameterValue("diffusion")->load();
    p.damping   = apvts.getRawParameterValue("damping")->load();
    p.bassDamp  = apvts.getRawParameterValue("bassDamp")->load();
    p.modRate   = apvts.getRawParameterValue("modRate")->load();
    p.modDepth  = apvts.getRawParameterValue("modDepth")->load();
    p.lowCut    = apvts.getRawParameterValue("lowCut")->load();
    p.highCut   = apvts.getRawParameterValue("highCut")->load();
    p.width     = apvts.getRawParameterValue("width")->load();
    p.mix       = apvts.getRawParameterValue("mix")->load();
    return p;
}

ReverbPreset PresetManager::parsePresetVar(const juce::var& obj, bool isFactory) {
    ReverbPreset p;
    p.isFactory = isFactory;
    p.name      = obj.getProperty("name", "Untitled").toString();
    p.category  = obj.getProperty("category", "Rooms").toString();
    p.engine    = static_cast<int>(obj.getProperty("engine", 0));
    p.subMode   = static_cast<int>(obj.getProperty("subMode", 0));
    p.era       = static_cast<int>(obj.getProperty("era", 2));
    p.preDelay  = static_cast<float>(obj.getProperty("preDelay", 12.0));
    p.decay     = static_cast<float>(obj.getProperty("decay", 2.4));
    p.size      = static_cast<float>(obj.getProperty("size", 1.0));
    p.diffusion = static_cast<float>(obj.getProperty("diffusion", 0.78));
    p.damping   = static_cast<float>(obj.getProperty("damping", 6500.0));
    p.bassDamp  = static_cast<float>(obj.getProperty("bassDamp", 0.15));
    p.modRate   = static_cast<float>(obj.getProperty("modRate", 0.65));
    p.modDepth  = static_cast<float>(obj.getProperty("modDepth", 0.35));
    p.lowCut    = static_cast<float>(obj.getProperty("lowCut", 60.0));
    p.highCut   = static_cast<float>(obj.getProperty("highCut", 16000.0));
    p.width     = static_cast<float>(obj.getProperty("width", 1.0));
    p.mix       = static_cast<float>(obj.getProperty("mix", 0.35));
    return p;
}

juce::var PresetManager::serializePreset(const ReverbPreset& p) {
    auto* obj = new juce::DynamicObject();
    obj->setProperty("name",      p.name);
    obj->setProperty("category",  p.category);
    obj->setProperty("engine",    p.engine);
    obj->setProperty("subMode",   p.subMode);
    obj->setProperty("era",       p.era);
    obj->setProperty("preDelay",  p.preDelay);
    obj->setProperty("decay",     p.decay);
    obj->setProperty("size",      p.size);
    obj->setProperty("diffusion", p.diffusion);
    obj->setProperty("damping",   p.damping);
    obj->setProperty("bassDamp",  p.bassDamp);
    obj->setProperty("modRate",   p.modRate);
    obj->setProperty("modDepth",  p.modDepth);
    obj->setProperty("lowCut",    p.lowCut);
    obj->setProperty("highCut",   p.highCut);
    obj->setProperty("width",     p.width);
    obj->setProperty("mix",       p.mix);
    return juce::var(obj);
}
