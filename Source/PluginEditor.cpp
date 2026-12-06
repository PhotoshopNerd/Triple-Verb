#include "PluginEditor.h"

TripleVerbAudioProcessorEditor::TripleVerbAudioProcessorEditor(TripleVerbAudioProcessor& p)
    : AudioProcessorEditor(&p),
      audioProcessor(p),
      visualizer(p)
{
    setLookAndFeel(&lookAndFeel);

    addAndMakeVisible(visualizer);
    setupPresetBar();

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

    audioProcessor.apvts.addParameterListener("engine",  this);
    audioProcessor.apvts.addParameterListener("subMode", this);
    audioProcessor.apvts.addParameterListener("era",     this);

    updateHardwareSwitches();

    // Call setSize last so resized() lays out all dynamically added knobs
    setSize(940, 584);
}

TripleVerbAudioProcessorEditor::~TripleVerbAudioProcessorEditor() {
    audioProcessor.apvts.removeParameterListener("engine",  this);
    audioProcessor.apvts.removeParameterListener("subMode", this);
    audioProcessor.apvts.removeParameterListener("era",     this);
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
            }
        }
    }), true);
}

void TripleVerbAudioProcessorEditor::setChoiceParam(const char* paramID, int index) {
    if (auto* param = audioProcessor.apvts.getParameter(paramID))
        param->setValueNotifyingHost(param->convertTo0to1(static_cast<float>(index)));
}

void TripleVerbAudioProcessorEditor::parameterChanged(const juce::String&, float) {
    juce::MessageManager::callAsync([safeThis = juce::Component::SafePointer<TripleVerbAudioProcessorEditor>(this)] {
        if (safeThis != nullptr)
            safeThis->updateHardwareSwitches();
    });
}

void TripleVerbAudioProcessorEditor::updateHardwareSwitches() {
    const int engine  = std::clamp(static_cast<int>(audioProcessor.apvts.getRawParameterValue("engine")->load()), 0, 2);
    const int subMode = std::clamp(static_cast<int>(audioProcessor.apvts.getRawParameterValue("subMode")->load()), 0, 3);
    const int era     = std::clamp(static_cast<int>(audioProcessor.apvts.getRawParameterValue("era")->load()), 0, 2);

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
}

void TripleVerbAudioProcessorEditor::paint(juce::Graphics& g) {
    const int w = getWidth();
    const int h = getHeight();
    constexpr int cheekW = 28;
    const float plateX = static_cast<float>(cheekW);
    const float plateW = static_cast<float>(w - cheekW * 2);
    const float plateH = static_cast<float>(h);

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

        // Subtle lower-corner vignette to accentuate top-down light falloff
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

    // Subtle vintage brass top trim rule with overhead specular highlight
    g.setColour(juce::Colour(0xFFD4A44C).withAlpha(0.32f));
    g.drawHorizontalLine(74, 46.0f, static_cast<float>(w - 46));
    g.setColour(juce::Colours::white.withAlpha(0.05f));
    g.drawHorizontalLine(75, 46.0f, static_cast<float>(w - 46));

    // Upscale Vintage Nameplate:
    // Line 1: Developer name in wide-tracked brushed vintage brass
    {
        juce::Font devFont(juce::FontOptions(juce::Font::getDefaultSansSerifFontName(), 10.5f, juce::Font::bold));
        devFont.setExtraKerningFactor(0.28f);
        g.setFont(devFont);
        g.setColour(juce::Colour(0xFFD4A44C));
        g.drawText("REDTAILS AUDIO LAB", 47, 13, 250, 14, juce::Justification::left);
    }

    // Line 2: Much larger Plugin Name in upscale vintage serif display
    {
        juce::Font titleFont(juce::FontOptions(juce::Font::getDefaultSerifFontName(), 31.0f, juce::Font::bold));
        titleFont.setExtraKerningFactor(0.10f);
        g.setFont(titleFont);

        // Embossed dark drop shadow
        g.setColour(juce::Colours::black.withAlpha(0.78f));
        g.drawText("TRIPLE-VERB", 47, 30, 260, 36, juce::Justification::left);

        // Warm antique ivory face
        g.setColour(juce::Colour(0xFFF7F2E8));
        g.drawText("TRIPLE-VERB", 46, 28, 260, 36, juce::Justification::left);
    }

    // Subtle overhead bezel shadow & bottom catch-light around Tail Visualizer
    g.setColour(juce::Colours::black.withAlpha(0.45f));
    g.drawRoundedRectangle(45.0f, 85.0f, 850.0f, 104.0f, 4.0f, 1.5f);
    g.setColour(juce::Colours::white.withAlpha(0.08f));
    g.drawHorizontalLine(189, 47.0f, 893.0f);

    auto drawSectionBox = [&](int x, int y, int bw, int bh, const juce::String& title) {
        // Outer recessed shadow + main border
        g.setColour(juce::Colours::black.withAlpha(0.40f));
        g.drawRoundedRectangle(static_cast<float>(x), static_cast<float>(y) + 1.0f,
                               static_cast<float>(bw), static_cast<float>(bh), 4.0f, 1.0f);

        g.setColour(juce::Colour(0xFF343840));
        g.drawRoundedRectangle(static_cast<float>(x), static_cast<float>(y),
                               static_cast<float>(bw), static_cast<float>(bh), 4.0f, 1.0f);

        // Overhead catch-light along top border of section box
        g.setColour(juce::Colours::white.withAlpha(0.08f));
        g.drawHorizontalLine(y, static_cast<float>(x + 4), static_cast<float>(x + bw - 4));

        g.setColour(juce::Colour(0xFF191C20));
        g.fillRect(x + 10, y - 7, 124, 14);
        g.setColour(juce::Colour(0xFFD4A44C).withAlpha(0.88f));
        g.setFont(juce::FontOptions(10.5f, juce::Font::bold));
        g.drawText(title, x + 12, y - 8, 120, 16, juce::Justification::centred);
    };

    g.setColour(juce::Colour(0xFFB4B8C0));
    g.setFont(juce::FontOptions(10.5f, juce::Font::bold));
    g.drawText("ENGINE TOPOLOGY", 46, 198, 240, 14, juce::Justification::left);
    g.drawText("VOICING / ALGORITHM", 312, 198, 320, 14, juce::Justification::left);
    g.drawText("ERA COLOR", 666, 198, 220, 14, juce::Justification::left);

    drawSectionBox(44, 270, 852, 294, "ANALOG CONTROL");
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

    for (int i = 0; i < 3; ++i)
        engineBtns[static_cast<size_t>(i)].setBounds(46 + i * 82, 216, 78, 34);

    for (int i = 0; i < 4; ++i)
        subModeBtns[static_cast<size_t>(i)].setBounds(312 + i * 84, 216, 80, 34);

    for (int i = 0; i < 3; ++i)
        eraBtns[static_cast<size_t>(i)].setBounds(666 + i * 78, 216, 74, 34);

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
}
