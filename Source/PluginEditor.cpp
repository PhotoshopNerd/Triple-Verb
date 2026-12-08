#include "PluginEditor.h"

TripleVerbAudioProcessorEditor::TripleVerbAudioProcessorEditor(TripleVerbAudioProcessor& p)
    : AudioProcessorEditor(&p),
      audioProcessor(p),
      visualizer(p)
{
    setLookAndFeel(&lookAndFeel);

    addAndMakeVisible(visualizer);
    setupPresetBar();

    // Triple-Verb Mode Toggle Button (always visible)
    tripleModeBtn.getProperties().set("ledColour", "FF4ADE80");
    tripleModeBtn.onClick = [this] {
        const bool cur = audioProcessor.apvts.getRawParameterValue("tripleMode")->load() > 0.5f;
        setBoolParam("tripleMode", !cur);
    };
    addAndMakeVisible(tripleModeBtn);

    // Single-mode switches
    const char* engineLabels[3] = { "FDN 8x8", "DATTORRO", "NON-LIN" };
    for (int i = 0; i < 3; ++i) {
        engineBtns[static_cast<size_t>(i)].setButtonText(engineLabels[i]);
        engineBtns[static_cast<size_t>(i)].getProperties().set("ledColour", "FFF5A623");
        engineBtns[static_cast<size_t>(i)].onClick = [this, i] { setChoiceParam("engine", i); };
        addAndMakeVisible(engineBtns[static_cast<size_t>(i)]);
    }

    for (int i = 0; i < 4; ++i) {
        subModeBtns[static_cast<size_t>(i)].getProperties().set("ledColour", "FF4FC3F7");
        subModeBtns[static_cast<size_t>(i)].onClick = [this, i] { setChoiceParam("subMode", i); };
        addAndMakeVisible(subModeBtns[static_cast<size_t>(i)]);
    }

    const char* eraLabels[3] = { "1970s", "1980s", "MODERN" };
    for (int i = 0; i < 3; ++i) {
        eraBtns[static_cast<size_t>(i)].setButtonText(eraLabels[i]);
        eraBtns[static_cast<size_t>(i)].getProperties().set("ledColour", "FFFF5252");
        eraBtns[static_cast<size_t>(i)].onClick = [this, i] { setChoiceParam("era", i); };
        addAndMakeVisible(eraBtns[static_cast<size_t>(i)]);
    }

    addKnob("preDelay",  "PRE-DELAY", " ms");
    addKnob("decay",     "DECAY",     " s");
    addKnob("size",      "SIZE",      "x");
    addKnob("diffusion", "DIFFUSION", "");
    addKnob("damping",   "DAMPING",   " Hz");
    addKnob("bassDamp",  "BASS DAMP", "");

    addKnob("lowCut",    "LOW CUT",   " Hz");
    addKnob("highCut",   "HIGH CUT",  " Hz");
    addKnob("modRate",   "MOD RATE",  " Hz");
    addKnob("modDepth",  "MOD DEPTH", "");
    addKnob("width",     "WIDTH",     "");
    addKnob("mix",       "MIX",       "");

    setupTripleVerbInterface();

    audioProcessor.apvts.addParameterListener("engine",        this);
    audioProcessor.apvts.addParameterListener("subMode",       this);
    audioProcessor.apvts.addParameterListener("era",           this);
    audioProcessor.apvts.addParameterListener("tripleMode",    this);
    audioProcessor.apvts.addParameterListener("tripleRouting", this);
    audioProcessor.apvts.addParameterListener("tripleOrder",   this);
    audioProcessor.apvts.addParameterListener("tv_en_0",       this);
    audioProcessor.apvts.addParameterListener("tv_en_1",       this);
    audioProcessor.apvts.addParameterListener("tv_en_2",       this);

    updateHardwareSwitches();
    updateModeVisibility();

    // Call setSize last so resized() lays out all dynamically added controls
    setSize(940, 584);
}

TripleVerbAudioProcessorEditor::~TripleVerbAudioProcessorEditor() {
    audioProcessor.apvts.removeParameterListener("engine",        this);
    audioProcessor.apvts.removeParameterListener("subMode",       this);
    audioProcessor.apvts.removeParameterListener("era",           this);
    audioProcessor.apvts.removeParameterListener("tripleMode",    this);
    audioProcessor.apvts.removeParameterListener("tripleRouting", this);
    audioProcessor.apvts.removeParameterListener("tripleOrder",   this);
    audioProcessor.apvts.removeParameterListener("tv_en_0",       this);
    audioProcessor.apvts.removeParameterListener("tv_en_1",       this);
    audioProcessor.apvts.removeParameterListener("tv_en_2",       this);
    setLookAndFeel(nullptr);
}

void TripleVerbAudioProcessorEditor::addKnob(const juce::String& paramID,
                                             const juce::String& displayName,
                                             const juce::String& suffix) {
    auto k = std::make_unique<HardwareKnob>();
    k->slider.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
    k->slider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 70, 18);
    k->slider.setTextValueSuffix(suffix);

    k->label.setText(displayName, juce::dontSendNotification);
    k->label.setJustificationType(juce::Justification::centred);
    k->label.setFont(juce::FontOptions(11.5f, juce::Font::bold));

    addAndMakeVisible(k->slider);
    addAndMakeVisible(k->label);

    k->attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
        audioProcessor.apvts, paramID, k->slider);
    knobs.push_back(std::move(k));
}

void TripleVerbAudioProcessorEditor::setupTripleVerbInterface() {
    // Parallel / Serial routing buttons
    const char* routingLabels[2] = { "PARALLEL", "SERIAL" };
    for (int i = 0; i < 2; ++i) {
        routingBtns[static_cast<size_t>(i)].setButtonText(routingLabels[i]);
        routingBtns[static_cast<size_t>(i)].getProperties().set("ledColour", "FF4FC3F7");
        routingBtns[static_cast<size_t>(i)].onClick = [this, i] { setChoiceParam("tripleRouting", i); };
        addChildComponent(routingBtns[static_cast<size_t>(i)]);
    }

    // Master Wet / Dry Mix horizontal slider
    tripleMasterMixSlider.setSliderStyle(juce::Slider::LinearHorizontal);
    tripleMasterMixSlider.setTextBoxStyle(juce::Slider::TextBoxRight, false, 52, 22);
    tripleMasterMixSlider.textFromValueFunction = [](double v) {
        return juce::String(juce::roundToInt(v * 100.0)) + "%";
    };
    tripleMasterMixSlider.valueFromTextFunction = [](const juce::String& text) {
        return std::clamp(text.getDoubleValue() / 100.0, 0.0, 1.0);
    };
    addChildComponent(tripleMasterMixSlider);
    tripleMasterMixAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
        audioProcessor.apvts, "tripleMasterMix", tripleMasterMixSlider);

    // Three horizontal engine rows (FDN 8x8, DATTORRO, NON-LIN)
    static const char* engineLabels[3] = { "FDN 8x8", "DATTORRO", "NON-LIN" };
    static const char* stripNames[5]   = { "LOW", "MID", "HIGH", "PAN", "LEVEL" };
    static const char* stripParams[5]  = { "tv_eqLow_", "tv_eqMid_", "tv_eqHigh_", "tv_pan_", "tv_vol_" };
    static const char* stripSuffix[5]  = { " dB", " dB", " dB", "", " dB" };

    for (int e = 0; e < 3; ++e) {
        auto& row = tripleRows[static_cast<size_t>(e)];
        row.engineId = e;

        row.upBtn.setButtonText(juce::String::fromUTF8("\xE2\x96\xB2"));   // ▲
        row.downBtn.setButtonText(juce::String::fromUTF8("\xE2\x96\xBC")); // ▼
        row.upBtn.getProperties().set("compactButton", true);
        row.downBtn.getProperties().set("compactButton", true);
        row.upBtn.onClick   = [this, e] { moveTripleEngine(e, -1); };
        row.downBtn.onClick = [this, e] { moveTripleEngine(e, +1); };
        addChildComponent(row.upBtn);
        addChildComponent(row.downBtn);

        row.enableBtn.setButtonText(engineLabels[e]);
        row.enableBtn.getProperties().set("ledColour", "FFF5A623");
        row.enableBtn.onClick = [this, e] {
            const juce::String paramId = "tv_en_" + juce::String(e);
            const bool cur = audioProcessor.apvts.getRawParameterValue(paramId)->load() > 0.5f;
            setBoolParam(paramId.toRawUTF8(), !cur);
        };
        addChildComponent(row.enableBtn);

        row.categoryBox.getProperties().set("compactCombo", true);
        row.presetBox.getProperties().set("compactCombo", true);

        row.categoryBox.onChange = [this, e] {
            refreshTripleRowDropdowns(e, false);
            auto& r = tripleRows[static_cast<size_t>(e)];
            if (!r.filteredPresetIndices.empty()) {
                r.presetBox.setSelectedId(1, juce::dontSendNotification);
                audioProcessor.setTriplePresetForEngine(e, r.filteredPresetIndices[0]);
            }
        };

        row.presetBox.onChange = [this, e] {
            auto& r = tripleRows[static_cast<size_t>(e)];
            const int sel = r.presetBox.getSelectedItemIndex();
            if (sel >= 0 && sel < static_cast<int>(r.filteredPresetIndices.size()))
                audioProcessor.setTriplePresetForEngine(e, r.filteredPresetIndices[static_cast<size_t>(sel)]);
        };

        addChildComponent(row.categoryBox);
        addChildComponent(row.presetBox);

        // Channel Strip: 3-Band EQ (Low, Mid, High), Pan, Level
        for (int k = 0; k < 5; ++k) {
            auto knob = std::make_unique<HardwareKnob>();
            knob->slider.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
            knob->slider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 58, 14);
            knob->slider.getProperties().set("compactKnob", true);
            knob->slider.setTextValueSuffix(stripSuffix[k]);

            if (k == 3) {
                // Pan readout: L100 .. C .. R100
                knob->slider.textFromValueFunction = [](double v) {
                    const int pct = juce::roundToInt(v * 100.0);
                    if (std::abs(pct) <= 1) return juce::String("C");
                    return (pct < 0 ? "L" : "R") + juce::String(std::abs(pct));
                };
                knob->slider.valueFromTextFunction = [](const juce::String& text) {
                    auto t = text.trim().toUpperCase();
                    if (t == "C") return 0.0;
                    if (t.startsWith("L")) return -std::clamp(t.substring(1).getDoubleValue() / 100.0, 0.0, 1.0);
                    if (t.startsWith("R")) return  std::clamp(t.substring(1).getDoubleValue() / 100.0, 0.0, 1.0);
                    return std::clamp(t.getDoubleValue(), -1.0, 1.0);
                };
            }

            knob->label.setText(stripNames[k], juce::dontSendNotification);
            knob->label.setJustificationType(juce::Justification::centred);
            knob->label.setFont(juce::FontOptions(9.5f, juce::Font::bold));

            addChildComponent(knob->slider);
            addChildComponent(knob->label);

            const juce::String paramId = juce::String(stripParams[k]) + juce::String(e);
            knob->attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
                audioProcessor.apvts, paramId, knob->slider);

            row.stripKnobs[static_cast<size_t>(k)] = std::move(knob);
        }

        refreshTripleRowDropdowns(e, true);
    }
}

void TripleVerbAudioProcessorEditor::refreshTripleRowDropdowns(int engineId, bool selectActivePreset) {
    if (engineId < 0 || engineId > 2)
        return;

    auto& pm = audioProcessor.getPresetManager();
    auto& row = tripleRows[static_cast<size_t>(engineId)];
    const auto& all = pm.getAllPresets();
    const int activeGlobal = audioProcessor.getTriplePresetIndexForEngine(engineId);

    if (selectActivePreset || row.categoryBox.getNumItems() == 0) {
        auto cats = pm.getCategoriesForEngine(engineId);
        row.categoryBox.clear(juce::dontSendNotification);
        for (int i = 0; i < cats.size(); ++i)
            row.categoryBox.addItem(cats[i], i + 1);

        int catSelectId = 1;
        if (selectActivePreset && activeGlobal >= 0 && activeGlobal < static_cast<int>(all.size())) {
            const auto& activeCat = all[static_cast<size_t>(activeGlobal)].category;
            const int foundCat = cats.indexOf(activeCat);
            if (foundCat >= 0)
                catSelectId = foundCat + 1;
        }
        row.categoryBox.setSelectedId(catSelectId, juce::dontSendNotification);
    }

    auto cat = row.categoryBox.getText();
    if (cat.isEmpty()) cat = "All";

    row.filteredPresetIndices = pm.getPresetIndicesForEngineAndCategory(engineId, cat);
    row.presetBox.clear(juce::dontSendNotification);

    int presetSelectId = 0;
    for (size_t i = 0; i < row.filteredPresetIndices.size(); ++i) {
        const int gIdx = row.filteredPresetIndices[i];
        row.presetBox.addItem(all[static_cast<size_t>(gIdx)].name, static_cast<int>(i) + 1);
        if (gIdx == activeGlobal)
            presetSelectId = static_cast<int>(i) + 1;
    }

    if (presetSelectId > 0)
        row.presetBox.setSelectedId(presetSelectId, juce::dontSendNotification);
    else if (!row.filteredPresetIndices.empty())
        row.presetBox.setSelectedId(1, juce::dontSendNotification);
}

void TripleVerbAudioProcessorEditor::moveTripleEngine(int engineId, int deltaSlot) {
    const int orderIdx = std::clamp(static_cast<int>(audioProcessor.apvts.getRawParameterValue("tripleOrder")->load()), 0, 5);
    std::array<int, 3> ord = {
        TripleVerbAudioProcessor::kOrderTable[orderIdx][0],
        TripleVerbAudioProcessor::kOrderTable[orderIdx][1],
        TripleVerbAudioProcessor::kOrderTable[orderIdx][2]
    };

    int curSlot = 0;
    for (int s = 0; s < 3; ++s) {
        if (ord[static_cast<size_t>(s)] == engineId) {
            curSlot = s;
            break;
        }
    }

    const int newSlot = std::clamp(curSlot + deltaSlot, 0, 2);
    if (newSlot == curSlot)
        return;

    std::swap(ord[static_cast<size_t>(curSlot)], ord[static_cast<size_t>(newSlot)]);
    setChoiceParam("tripleOrder", TripleVerbAudioProcessor::findOrderIndex(ord));
}

void TripleVerbAudioProcessorEditor::setupPresetBar() {
    auto& pm = audioProcessor.getPresetManager();
    auto categories = pm.getCategories();

    categoryBox.clear();
    for (int i = 0; i < categories.size(); ++i)
        categoryBox.addItem(categories[i], i + 1);
    categoryBox.setSelectedId(1, juce::dontSendNotification);
    categoryBox.onChange = [this] { refreshPresetDropdown(); };

    presetBox.onChange = [this] {
        const int sel = presetBox.getSelectedItemIndex();
        if (sel >= 0 && sel < static_cast<int>(filteredPresetIndices.size()))
            audioProcessor.getPresetManager().loadPreset(filteredPresetIndices[static_cast<size_t>(sel)]);
    };

    auto stepCategoryPreset = [this](int delta) {
        if (filteredPresetIndices.empty())
            return;

        auto& pm = audioProcessor.getPresetManager();
        const int curGlobal = pm.getCurrentPresetIndex();
        int curPos = -1;

        for (size_t i = 0; i < filteredPresetIndices.size(); ++i) {
            if (filteredPresetIndices[i] == curGlobal) {
                curPos = static_cast<int>(i);
                break;
            }
        }

        const int count = static_cast<int>(filteredPresetIndices.size());
        int nextPos = 0;
        if (curPos < 0)
            nextPos = (delta > 0) ? 0 : (count - 1);
        else
            nextPos = (curPos + delta + count) % count;

        pm.loadPreset(filteredPresetIndices[static_cast<size_t>(nextPos)]);
        presetBox.setSelectedId(nextPos + 1, juce::dontSendNotification);
    };

    prevBtn.onClick = [stepCategoryPreset] { stepCategoryPreset(-1); };
    nextBtn.onClick = [stepCategoryPreset] { stepCategoryPreset(+1); };
    initBtn.onClick = [this] { audioProcessor.getPresetManager().initPreset(); };
    saveBtn.onClick = [this] { promptSaveUserPreset(); };

    addAndMakeVisible(categoryBox);
    addAndMakeVisible(presetBox);
    addAndMakeVisible(prevBtn);
    addAndMakeVisible(nextBtn);
    addAndMakeVisible(saveBtn);
    addAndMakeVisible(initBtn);

    refreshPresetDropdown();
}

void TripleVerbAudioProcessorEditor::refreshPresetDropdown() {
    auto& pm = audioProcessor.getPresetManager();
    auto cat = categoryBox.getText();
    if (cat.isEmpty()) cat = "All";

    filteredPresetIndices = pm.getPresetIndicesForCategory(cat);
    const auto& all = pm.getAllPresets();
    const int curGlobal = pm.getCurrentPresetIndex();

    presetBox.clear(juce::dontSendNotification);
    int selectId = 0;
    for (size_t i = 0; i < filteredPresetIndices.size(); ++i) {
        const int idx = filteredPresetIndices[i];
        presetBox.addItem(all[static_cast<size_t>(idx)].name, static_cast<int>(i) + 1);
        if (idx == curGlobal)
            selectId = static_cast<int>(i) + 1;
    }
    if (selectId > 0)
        presetBox.setSelectedId(selectId, juce::dontSendNotification);
}

void TripleVerbAudioProcessorEditor::promptSaveUserPreset() {
    auto* aw = new juce::AlertWindow("Save User Preset",
                                     "Enter a name for your custom Triple-Verb preset:",
                                     juce::MessageBoxIconType::NoIcon);
    aw->addTextEditor("presetName", "My Custom Verb");
    aw->addButton("Save", 1, juce::KeyPress(juce::KeyPress::returnKey));
    aw->addButton("Cancel", 0, juce::KeyPress(juce::KeyPress::escapeKey));

    juce::Component::SafePointer<TripleVerbAudioProcessorEditor> safeThis(this);
    aw->enterModalState(true, juce::ModalCallbackFunction::create([safeThis, aw](int result) {
        if (safeThis == nullptr) return;
        if (result == 1) {
            auto name = aw->getTextEditorContents("presetName");
            if (safeThis->audioProcessor.getPresetManager().saveUserPreset(name)) {
                auto cats = safeThis->audioProcessor.getPresetManager().getCategories();
                safeThis->categoryBox.clear(juce::dontSendNotification);
                for (int i = 0; i < cats.size(); ++i)
                    safeThis->categoryBox.addItem(cats[i], i + 1);
                safeThis->categoryBox.setSelectedId(1, juce::dontSendNotification);
                safeThis->refreshPresetDropdown();
                for (int e = 0; e < 3; ++e)
                    safeThis->refreshTripleRowDropdowns(e, true);
            }
        }
    }), true);
}

void TripleVerbAudioProcessorEditor::setChoiceParam(const char* paramID, int index) {
    if (auto* param = audioProcessor.apvts.getParameter(paramID))
        param->setValueNotifyingHost(param->convertTo0to1(static_cast<float>(index)));
}

void TripleVerbAudioProcessorEditor::setBoolParam(const char* paramID, bool value) {
    if (auto* param = audioProcessor.apvts.getParameter(paramID))
        param->setValueNotifyingHost(value ? 1.0f : 0.0f);
}

void TripleVerbAudioProcessorEditor::parameterChanged(const juce::String&, float) {
    juce::MessageManager::callAsync([safeThis = juce::Component::SafePointer<TripleVerbAudioProcessorEditor>(this)] {
        if (safeThis != nullptr) {
            safeThis->updateHardwareSwitches();
            safeThis->updateModeVisibility();
            safeThis->resized();
            safeThis->repaint();
        }
    });
}

void TripleVerbAudioProcessorEditor::updateHardwareSwitches() {
    const int engine   = std::clamp(static_cast<int>(audioProcessor.apvts.getRawParameterValue("engine")->load()), 0, 2);
    const int subMode  = std::clamp(static_cast<int>(audioProcessor.apvts.getRawParameterValue("subMode")->load()), 0, 3);
    const int era      = std::clamp(static_cast<int>(audioProcessor.apvts.getRawParameterValue("era")->load()), 0, 2);
    const bool triple  = audioProcessor.apvts.getRawParameterValue("tripleMode")->load() > 0.5f;
    const int routing  = std::clamp(static_cast<int>(audioProcessor.apvts.getRawParameterValue("tripleRouting")->load()), 0, 1);
    const int orderIdx = std::clamp(static_cast<int>(audioProcessor.apvts.getRawParameterValue("tripleOrder")->load()), 0, 5);

    tripleModeBtn.setToggleState(triple, juce::dontSendNotification);

    static const char* subLabels[3][4] = {
        { "ROOM",   "CHAMBER",  "HALL",    "CATHEDRAL" },
        { "PLATE",  "VINT 80s", "LUSH",    "SHIMMER"   },
        { "GATED",  "REVERSE",  "BLOOM",   "EARLY ER"  }
    };

    for (int i = 0; i < 3; ++i)
        engineBtns[static_cast<size_t>(i)].setToggleState(i == engine, juce::dontSendNotification);

    for (int i = 0; i < 4; ++i) {
        subModeBtns[static_cast<size_t>(i)].setButtonText(subLabels[engine][i]);
        subModeBtns[static_cast<size_t>(i)].setToggleState(i == subMode, juce::dontSendNotification);
    }

    for (int i = 0; i < 3; ++i)
        eraBtns[static_cast<size_t>(i)].setToggleState(i == era, juce::dontSendNotification);

    for (int i = 0; i < 2; ++i)
        routingBtns[static_cast<size_t>(i)].setToggleState(i == routing, juce::dontSendNotification);

    for (int slot = 0; slot < 3; ++slot) {
        const int e = TripleVerbAudioProcessor::kOrderTable[orderIdx][slot];
        auto& row = tripleRows[static_cast<size_t>(e)];
        const bool en = audioProcessor.apvts.getRawParameterValue("tv_en_" + juce::String(e))->load() > 0.5f;
        row.enableBtn.setToggleState(en, juce::dontSendNotification);
        row.upBtn.setEnabled(slot > 0);
        row.downBtn.setEnabled(slot < 2);
    }
}

void TripleVerbAudioProcessorEditor::updateModeVisibility() {
    const bool isTriple = audioProcessor.apvts.getRawParameterValue("tripleMode")->load() > 0.5f;

    // Gray out top preset bar in Triple-Verb mode
    const float presetAlpha = isTriple ? 0.30f : 1.0f;
    categoryBox.setEnabled(!isTriple); categoryBox.setAlpha(presetAlpha);
    presetBox.setEnabled(!isTriple);   presetBox.setAlpha(presetAlpha);
    prevBtn.setEnabled(!isTriple);     prevBtn.setAlpha(presetAlpha);
    nextBtn.setEnabled(!isTriple);     nextBtn.setAlpha(presetAlpha);
    saveBtn.setEnabled(!isTriple);     saveBtn.setAlpha(presetAlpha);
    initBtn.setEnabled(!isTriple);     initBtn.setAlpha(presetAlpha);

    // Single-mode controls
    for (auto& b : engineBtns)  b.setVisible(!isTriple);
    for (auto& b : subModeBtns) b.setVisible(!isTriple);
    for (auto& b : eraBtns)     b.setVisible(!isTriple);
    for (auto& k : knobs) {
        k->slider.setVisible(!isTriple);
        k->label.setVisible(!isTriple);
    }

    // Triple-Verb mode controls
    for (auto& b : routingBtns) b.setVisible(isTriple);
    tripleMasterMixSlider.setVisible(isTriple);

    for (auto& row : tripleRows) {
        row.upBtn.setVisible(isTriple);
        row.downBtn.setVisible(isTriple);
        row.enableBtn.setVisible(isTriple);
        row.categoryBox.setVisible(isTriple);
        row.presetBox.setVisible(isTriple);
        for (auto& k : row.stripKnobs) {
            k->slider.setVisible(isTriple);
            k->label.setVisible(isTriple);
        }
    }
}

void TripleVerbAudioProcessorEditor::paint(juce::Graphics& g) {
    const int w = getWidth();
    const int h = getHeight();
    constexpr int cheekW = 28;
    const float plateX = static_cast<float>(cheekW);
    const float plateW = static_cast<float>(w - cheekW * 2);
    const float plateH = static_cast<float>(h);
    const bool isTriple = audioProcessor.apvts.getRawParameterValue("tripleMode")->load() > 0.5f;

    // Anodized charcoal-obsidian faceplate base
    juce::ColourGradient plateGrad(juce::Colour(0xFF23262B), 0.0f, 0.0f,
                                   juce::Colour(0xFF101114), 0.0f, plateH, false);
    g.setGradientFill(plateGrad);
    g.fillRect(cheekW, 0, w - cheekW * 2, h);

    // Overhead studio spotlight wash shining down from top-center
    {
        const float lightCx = static_cast<float>(w) * 0.50f;
        const float lightCy = 26.0f;
        const float lightRadius = static_cast<float>(w) * 0.62f;

        juce::ColourGradient overheadSpot(juce::Colour(0xFFF3F5F8).withAlpha(0.11f),
                                          lightCx, lightCy,
                                          juce::Colour(0xFF101114).withAlpha(0.0f),
                                          lightCx + lightRadius, lightCy + lightRadius * 0.85f,
                                          true);
        overheadSpot.addColour(0.35, juce::Colour(0xFFE6EAF0).withAlpha(0.06f));
        overheadSpot.addColour(0.70, juce::Colour(0xFFD0D6E0).withAlpha(0.02f));
        g.setGradientFill(overheadSpot);
        g.fillRect(cheekW, 0, w - cheekW * 2, h);

        juce::ColourGradient vignette(juce::Colours::transparentBlack,
                                      lightCx, static_cast<float>(h) * 0.28f,
                                      juce::Colours::black.withAlpha(0.28f),
                                      plateX, plateH,
                                      true);
        g.setGradientFill(vignette);
        g.fillRect(cheekW, 0, w - cheekW * 2, h);
    }

    // Crisp overhead top-edge catch-light across the faceplate
    g.setColour(juce::Colours::white.withAlpha(0.10f));
    g.drawHorizontalLine(0, plateX, plateX + plateW);

    TripleVerbLookAndFeel::drawWalnutCheeks(g, w, h, cheekW);

    // Subtle vintage brass top trim rule
    g.setColour(juce::Colour(0xFFD4A44C).withAlpha(0.32f));
    g.drawHorizontalLine(74, 46.0f, static_cast<float>(w - 46));
    g.setColour(juce::Colours::white.withAlpha(0.05f));
    g.drawHorizontalLine(75, 46.0f, static_cast<float>(w - 46));

    // Upscale Vintage Nameplate
    {
        juce::Font devFont(juce::FontOptions(juce::Font::getDefaultSansSerifFontName(), 10.5f, juce::Font::bold));
        devFont.setExtraKerningFactor(0.28f);
        g.setFont(devFont);
        g.setColour(juce::Colour(0xFFD4A44C));
        g.drawText("REDTAILS AUDIO LAB", 47, 13, 250, 14, juce::Justification::left);
    }
    {
        juce::Font titleFont(juce::FontOptions(juce::Font::getDefaultSerifFontName(), 31.0f, juce::Font::bold));
        titleFont.setExtraKerningFactor(0.10f);
        g.setFont(titleFont);
        g.setColour(juce::Colours::black.withAlpha(0.78f));
        g.drawText("TRIPLE-VERB", 47, 30, 260, 36, juce::Justification::left);
        g.setColour(juce::Colour(0xFFF7F2E8));
        g.drawText("TRIPLE-VERB", 46, 28, 260, 36, juce::Justification::left);
    }

    // Subtle bezel around Tail Visualizer
    g.setColour(juce::Colours::black.withAlpha(0.45f));
    g.drawRoundedRectangle(45.0f, 85.0f, 850.0f, 104.0f, 4.0f, 1.5f);
    g.setColour(juce::Colours::white.withAlpha(0.08f));
    g.drawHorizontalLine(189, 47.0f, 893.0f);

    auto drawSectionBox = [&](int x, int y, int bw, int bh, const juce::String& title, int titleW) {
        g.setColour(juce::Colours::black.withAlpha(0.40f));
        g.drawRoundedRectangle(static_cast<float>(x), static_cast<float>(y) + 1.0f,
                               static_cast<float>(bw), static_cast<float>(bh), 4.0f, 1.0f);

        g.setColour(juce::Colour(0xFF343840));
        g.drawRoundedRectangle(static_cast<float>(x), static_cast<float>(y),
                               static_cast<float>(bw), static_cast<float>(bh), 4.0f, 1.0f);

        g.setColour(juce::Colours::white.withAlpha(0.08f));
        g.drawHorizontalLine(y, static_cast<float>(x + 4), static_cast<float>(x + bw - 4));

        g.setColour(juce::Colour(0xFF191C20));
        g.fillRect(x + 10, y - 7, titleW + 8, 14);
        g.setColour(juce::Colour(0xFFD4A44C).withAlpha(0.88f));
        g.setFont(juce::FontOptions(10.5f, juce::Font::bold));
        g.drawText(title, x + 12, y - 8, titleW + 4, 16, juce::Justification::centred);
    };

    g.setColour(juce::Colour(0xFFB4B8C0));
    g.setFont(juce::FontOptions(10.5f, juce::Font::bold));
    g.drawText("MODE", 46, 198, 96, 14, juce::Justification::left);

    if (!isTriple) {
        g.drawText("ENGINE TOPOLOGY",    154, 198, 220, 14, juce::Justification::left);
        g.drawText("VOICING / ALGORITHM", 384, 198, 300, 14, juce::Justification::left);
        g.drawText("ERA COLOR",          702, 198, 190, 14, juce::Justification::left);
        drawSectionBox(44, 270, 852, 294, "ANALOG CONTROL", 120);
    } else {
        g.drawText("ROUTING", 156, 198, 160, 14, juce::Justification::left);
        g.drawText("MASTER WET / DRY MIX", 342, 198, 220, 14, juce::Justification::left);
        drawSectionBox(44, 270, 852, 294, "TRIPLE-VERB ENGINE MATRIX", 180);

        const bool isSerial = static_cast<int>(audioProcessor.apvts.getRawParameterValue("tripleRouting")->load()) == 1;
        const int orderIdx  = std::clamp(static_cast<int>(audioProcessor.apvts.getRawParameterValue("tripleOrder")->load()), 0, 5);

        constexpr int rowX = 52;
        constexpr int rowW = 836;
        constexpr int rowH = 84;
        constexpr int rowGap = 9;
        constexpr int firstRowY = 284;

        for (int slot = 0; slot < 3; ++slot) {
            const int ry = firstRowY + slot * (rowH + rowGap);
            const int e = TripleVerbAudioProcessor::kOrderTable[orderIdx][slot];
            const bool en = audioProcessor.apvts.getRawParameterValue("tv_en_" + juce::String(e))->load() > 0.5f;

            auto stripRect = juce::Rectangle<float>(static_cast<float>(rowX), static_cast<float>(ry),
                                                    static_cast<float>(rowW), static_cast<float>(rowH));

            juce::ColourGradient stripGrad(juce::Colour(en ? 0xFF1E2228 : 0xFF15171B), stripRect.getX(), stripRect.getY(),
                                           juce::Colour(0xFF111316), stripRect.getX(), stripRect.getBottom(), false);
            g.setGradientFill(stripGrad);
            g.fillRoundedRectangle(stripRect, 4.0f);

            g.setColour(en ? juce::Colour(0xFF3E434D) : juce::Colour(0xFF262930));
            g.drawRoundedRectangle(stripRect, 4.0f, 1.0f);

            // Slot number badge between ▲ and ▼ buttons
            g.setFont(juce::FontOptions(11.0f, juce::Font::bold));
            g.setColour(isSerial ? juce::Colour(0xFF4FC3F7) : juce::Colour(0xFFD4A44C).withAlpha(0.75f));
            g.drawText(juce::String(slot + 1), rowX + 6, ry + 33, 24, 18, juce::Justification::centred);

            // Subtle column labels for Category & Preset
            g.setFont(juce::FontOptions(9.0f, juce::Font::bold));
            g.setColour(juce::Colour(0xFF8E939D));
            g.drawText("CATEGORY", rowX + 128, ry + 11, 114, 12, juce::Justification::left);
            g.drawText("PRESET",   rowX + 248, ry + 11, 168, 12, juce::Justification::left);

            // Subtle vertical divider separating Preset selection from Channel Strip
            g.setColour(juce::Colour(0xFF2D3139));
            g.drawVerticalLine(rowX + 426, static_cast<float>(ry + 8), static_cast<float>(ry + rowH - 8));
        }
    }
}

void TripleVerbAudioProcessorEditor::resized() {
    // Preset browser aligned vertically with the vintage nameplate
    categoryBox.setBounds(312, 28, 134, 26);
    presetBox.setBounds(452, 28, 244, 26);
    prevBtn.setBounds(702, 28, 32, 26);
    nextBtn.setBounds(738, 28, 32, 26);
    saveBtn.setBounds(778, 28, 56, 26);
    initBtn.setBounds(838, 28, 56, 26);

    visualizer.setBounds(46, 86, 848, 102);

    // Always-visible Triple-Verb toggle on the left of the mode bar
    tripleModeBtn.setBounds(46, 216, 98, 34);

    // Single-mode switches
    for (int i = 0; i < 3; ++i)
        engineBtns[static_cast<size_t>(i)].setBounds(154 + i * 73, 216, 70, 34);

    for (int i = 0; i < 4; ++i)
        subModeBtns[static_cast<size_t>(i)].setBounds(384 + i * 77, 216, 74, 34);

    for (int i = 0; i < 3; ++i)
        eraBtns[static_cast<size_t>(i)].setBounds(702 + i * 65, 216, 62, 34);

    // Triple-Verb mode bar controls
    routingBtns[0].setBounds(156, 216, 82, 34);
    routingBtns[1].setBounds(242, 216, 82, 34);
    tripleMasterMixSlider.setBounds(342, 218, 552, 30);

    // Single-mode 12 knobs
    constexpr int cols = 6;
    constexpr int startX = 60;
    constexpr int startY = 290;
    constexpr int cellW = 138;
    constexpr int cellH = 132;

    for (size_t i = 0; i < knobs.size(); ++i) {
        const int col = static_cast<int>(i) % cols;
        const int row = static_cast<int>(i) / cols;
        const int kx = startX + col * cellW;
        const int ky = startY + row * cellH;

        knobs[i]->label.setBounds(kx, ky, 122, 16);
        knobs[i]->slider.setBounds(kx + 8, ky + 16, 106, 106);
    }

    // Triple-Verb 3 engine rows laid out in current slot order
    const int orderIdx = std::clamp(static_cast<int>(audioProcessor.apvts.getRawParameterValue("tripleOrder")->load()), 0, 5);
    constexpr int rowX = 52;
    constexpr int rowH = 84;
    constexpr int rowGap = 9;
    constexpr int firstRowY = 284;

    for (int slot = 0; slot < 3; ++slot) {
        const int e = TripleVerbAudioProcessor::kOrderTable[orderIdx][slot];
        auto& row = tripleRows[static_cast<size_t>(e)];
        const int ry = firstRowY + slot * (rowH + rowGap);

        row.upBtn.setBounds(rowX + 6, ry + 8, 24, 22);
        row.downBtn.setBounds(rowX + 6, ry + 54, 24, 22);

        row.enableBtn.setBounds(rowX + 36, ry + 24, 84, 36);

        row.categoryBox.setBounds(rowX + 128, ry + 28, 114, 26);
        row.presetBox.setBounds(rowX + 248, ry + 28, 170, 26);

        constexpr int stripStartX = rowX + 434;
        constexpr int knobCellW = 79;
        for (int k = 0; k < 5; ++k) {
            const int kx = stripStartX + k * knobCellW;
            row.stripKnobs[static_cast<size_t>(k)]->label.setBounds(kx, ry + 4, knobCellW - 4, 13);
            row.stripKnobs[static_cast<size_t>(k)]->slider.setBounds(kx + 2, ry + 17, knobCellW - 8, 63);
        }
    }
}
