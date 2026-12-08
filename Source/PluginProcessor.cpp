#include "PluginProcessor.h"
#include "PluginEditor.h"

TripleVerbAudioProcessor::TripleVerbAudioProcessor()
    : AudioProcessor(BusesProperties()
                     .withInput("Input", juce::AudioChannelSet::stereo(), true)
                     .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "PARAMETERS", createParameterLayout()),
      presetManager(apvts)
{
    for (auto& idx : triplePresetIndices)
        idx.store(-1, std::memory_order_relaxed);
    initDefaultTriplePresets();
}

TripleVerbAudioProcessor::~TripleVerbAudioProcessor() {
    cancelPendingUpdate();
}

void TripleVerbAudioProcessor::initDefaultTriplePresets() {
    const auto& all = presetManager.getAllPresets();
    for (int e = 0; e < 3; ++e) {
        int foundIdx = -1;
        for (int i = 0; i < static_cast<int>(all.size()); ++i) {
            if (all[static_cast<size_t>(i)].engine == e) {
                foundIdx = i;
                break;
            }
        }
        if (foundIdx >= 0) {
            setTriplePresetForEngine(e, foundIdx);
        } else {
            juce::SpinLock::ScopedLockType lock(triplePresetLock);
            tripleStates[static_cast<size_t>(e)] = TripleEngineDSPState{};
            tripleStates[static_cast<size_t>(e)].params.engine = e;
            triplePresetIndices[static_cast<size_t>(e)].store(-1, std::memory_order_relaxed);
        }
    }
}

void TripleVerbAudioProcessor::setTriplePresetForEngine(int engineId, int globalPresetIndex) {
    if (engineId < 0 || engineId > 2)
        return;

    const auto& all = presetManager.getAllPresets();
    if (globalPresetIndex < 0 || globalPresetIndex >= static_cast<int>(all.size()))
        return;

    const auto& p = all[static_cast<size_t>(globalPresetIndex)];
    TripleEngineDSPState st;
    st.params.engine    = engineId;
    st.params.subMode   = std::clamp(p.subMode, 0, 3);
    st.params.era       = std::clamp(p.era, 0, 2);
    st.params.preDelay  = p.preDelay;
    st.params.decay     = p.decay;
    st.params.size      = p.size;
    st.params.diffusion = p.diffusion;
    st.params.damping   = p.damping;
    st.params.bassDamp  = p.bassDamp;
    st.params.modRate   = p.modRate;
    st.params.modDepth  = p.modDepth;
    st.lowCut           = p.lowCut;
    st.highCut          = p.highCut;
    st.width            = p.width;

    {
        juce::SpinLock::ScopedLockType lock(triplePresetLock);
        tripleStates[static_cast<size_t>(engineId)] = st;
    }
    triplePresetIndices[static_cast<size_t>(engineId)].store(globalPresetIndex, std::memory_order_relaxed);
}

int TripleVerbAudioProcessor::getTriplePresetIndexForEngine(int engineId) const noexcept {
    if (engineId < 0 || engineId > 2)
        return -1;
    return triplePresetIndices[static_cast<size_t>(engineId)].load(std::memory_order_relaxed);
}

TripleEngineDSPState TripleVerbAudioProcessor::getTripleEngineStateCopy(int engineId) const noexcept {
    if (engineId < 0 || engineId > 2)
        return {};
    juce::SpinLock::ScopedLockType lock(triplePresetLock);
    return tripleStates[static_cast<size_t>(engineId)];
}

juce::AudioProcessorValueTreeState::ParameterLayout TripleVerbAudioProcessor::createParameterLayout() {
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    // Single-mode parameters
    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        "engine", "Engine", juce::StringArray{"FDN 8x8", "Dattorro", "Non-Lin"}, 0));
    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        "subMode", "SubMode", juce::StringArray{"Mode 1", "Mode 2", "Mode 3", "Mode 4"}, 0));
    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        "era", "Era", juce::StringArray{"1970s", "1980s", "Modern"}, 2));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "preDelay", "Pre-Delay", juce::NormalisableRange<float>(0.0f, 250.0f, 0.1f, 0.5f), 12.0f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "decay", "Decay", juce::NormalisableRange<float>(0.15f, 20.0f, 0.01f, 0.4f), 2.4f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "size", "Size", juce::NormalisableRange<float>(0.4f, 2.0f, 0.01f), 1.0f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "diffusion", "Diffusion", juce::NormalisableRange<float>(0.0f, 1.0f, 0.01f), 0.78f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "damping", "Damping", juce::NormalisableRange<float>(500.0f, 18000.0f, 1.0f, 0.35f), 6500.0f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "bassDamp", "Bass Damp", juce::NormalisableRange<float>(0.0f, 1.0f, 0.01f), 0.15f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "modRate", "Mod Rate", juce::NormalisableRange<float>(0.05f, 4.0f, 0.01f, 0.5f), 0.65f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "modDepth", "Mod Depth", juce::NormalisableRange<float>(0.0f, 1.0f, 0.01f), 0.35f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "lowCut", "Low Cut", juce::NormalisableRange<float>(20.0f, 1000.0f, 1.0f, 0.4f), 60.0f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "highCut", "High Cut", juce::NormalisableRange<float>(1000.0f, 20000.0f, 1.0f, 0.4f), 16000.0f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "width", "Width", juce::NormalisableRange<float>(0.0f, 1.5f, 0.01f), 1.0f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "mix", "Mix", juce::NormalisableRange<float>(0.0f, 1.0f, 0.01f), 0.35f));

    // Triple-Verb multi-engine parameters
    params.push_back(std::make_unique<juce::AudioParameterBool>(
        "tripleMode", "Triple-Verb Mode", false));
    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        "tripleRouting", "Triple Routing", juce::StringArray{"Parallel", "Serial"}, 0));
    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        "tripleOrder", "Triple Engine Order",
        juce::StringArray{"FDN > DAT > NL", "FDN > NL > DAT", "DAT > FDN > NL",
                          "DAT > NL > FDN", "NL > FDN > DAT", "NL > DAT > FDN"}, 0));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "tripleMasterMix", "Triple Master Mix", juce::NormalisableRange<float>(0.0f, 1.0f, 0.01f), 0.40f));

    static const char* engTag[3] = { "FDN", "Dattorro", "Non-Lin" };
    for (int e = 0; e < 3; ++e) {
        const juce::String idx(e);
        const juce::String name(engTag[e]);

        params.push_back(std::make_unique<juce::AudioParameterBool>(
            "tv_en_" + idx, name + " Enable", true));
        params.push_back(std::make_unique<juce::AudioParameterFloat>(
            "tv_eqLow_" + idx, name + " EQ Low", juce::NormalisableRange<float>(-12.0f, 12.0f, 0.1f), 0.0f));
        params.push_back(std::make_unique<juce::AudioParameterFloat>(
            "tv_eqMid_" + idx, name + " EQ Mid", juce::NormalisableRange<float>(-12.0f, 12.0f, 0.1f), 0.0f));
        params.push_back(std::make_unique<juce::AudioParameterFloat>(
            "tv_eqHigh_" + idx, name + " EQ High", juce::NormalisableRange<float>(-12.0f, 12.0f, 0.1f), 0.0f));
        params.push_back(std::make_unique<juce::AudioParameterFloat>(
            "tv_pan_" + idx, name + " Pan", juce::NormalisableRange<float>(-1.0f, 1.0f, 0.01f), 0.0f));
        params.push_back(std::make_unique<juce::AudioParameterFloat>(
            "tv_vol_" + idx, name + " Level", juce::NormalisableRange<float>(-24.0f, 6.0f, 0.1f), 0.0f));
    }

    return { params.begin(), params.end() };
}

int TripleVerbAudioProcessor::getNumPrograms() {
    return std::max(1, static_cast<int>(presetManager.getAllPresets().size()));
}

int TripleVerbAudioProcessor::getCurrentProgram() {
    return std::max(0, presetManager.getCurrentPresetIndex());
}

void TripleVerbAudioProcessor::setCurrentProgram(int index) {
    const int total = static_cast<int>(presetManager.getAllPresets().size());
    if (index >= 0 && index < total) {
        if (juce::MessageManager::getInstance()->isThisTheMessageThread()) {
            presetManager.loadPreset(index);
        } else {
            pendingProgramChange.store(index, std::memory_order_relaxed);
            triggerAsyncUpdate();
        }
    }
}

const juce::String TripleVerbAudioProcessor::getProgramName(int index) {
    const auto& all = presetManager.getAllPresets();
    if (index >= 0 && index < static_cast<int>(all.size()))
        return all[static_cast<size_t>(index)].name;
    return {};
}

bool TripleVerbAudioProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const {
    const auto& out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::stereo())
        return false;
    const auto& in = layouts.getMainInputChannelSet();
    return in == juce::AudioChannelSet::stereo() || in == juce::AudioChannelSet::mono();
}

void TripleVerbAudioProcessor::resetAllTripleStates() {
    fdnEngine.reset();
    dattorroEngine.reset();
    nonLinEngine.reset();
    eraStage.reset();
    hpL = hpR = lpL = lpR = 0.0f;

    for (size_t e = 0; e < 3; ++e) {
        tvPreDelayL[e].reset();
        tvPreDelayR[e].reset();
        tvEraStage[e].reset();
        tvEQ[e].reset();
        tvHpL[e] = tvHpR[e] = tvLpL[e] = tvLpR[e] = 0.0f;
    }
}

void TripleVerbAudioProcessor::prepareToPlay(double sampleRate, int) {
    currentSampleRate = sampleRate;
    preDelayL.prepare(static_cast<int>(sampleRate * 0.30));
    preDelayR.prepare(static_cast<int>(sampleRate * 0.30));
    fdnEngine.prepare(sampleRate);
    dattorroEngine.prepare(sampleRate);
    nonLinEngine.prepare(sampleRate);
    eraStage.prepare(sampleRate);

    smoothPreDelay.reset(sampleRate, 0.025);
    smoothMix.reset(sampleRate, 0.020);
    smoothWidth.reset(sampleRate, 0.020);
    smoothTripleMix.reset(sampleRate, 0.020);

    smoothPreDelay.setCurrentAndTargetValue(apvts.getRawParameterValue("preDelay")->load() * 0.001f * static_cast<float>(sampleRate));
    smoothMix.setCurrentAndTargetValue(apvts.getRawParameterValue("mix")->load());
    smoothWidth.setCurrentAndTargetValue(apvts.getRawParameterValue("width")->load());
    smoothTripleMix.setCurrentAndTargetValue(apvts.getRawParameterValue("tripleMasterMix")->load());

    for (size_t e = 0; e < 3; ++e) {
        const juce::String idx(static_cast<int>(e));
        tvPreDelayL[e].prepare(static_cast<int>(sampleRate * 0.30));
        tvPreDelayR[e].prepare(static_cast<int>(sampleRate * 0.30));
        tvEraStage[e].prepare(sampleRate);
        tvEQ[e].prepare(sampleRate);
        tvHpL[e] = tvHpR[e] = tvLpL[e] = tvLpR[e] = 0.0f;

        smoothTvPreDelay[e].reset(sampleRate, 0.025);
        smoothTvVol[e].reset(sampleRate, 0.020);
        smoothTvPan[e].reset(sampleRate, 0.020);

        const auto st = getTripleEngineStateCopy(static_cast<int>(e));
        smoothTvPreDelay[e].setCurrentAndTargetValue(st.params.preDelay * 0.001f * static_cast<float>(sampleRate));

        const float volDb = apvts.getRawParameterValue("tv_vol_" + idx)->load();
        smoothTvVol[e].setCurrentAndTargetValue(juce::Decibels::decibelsToGain(volDb));
        smoothTvPan[e].setCurrentAndTargetValue(apvts.getRawParameterValue("tv_pan_" + idx)->load());
    }

    lastEngine = static_cast<int>(apvts.getRawParameterValue("engine")->load());
    wasTripleMode = apvts.getRawParameterValue("tripleMode")->load() > 0.5f;
    hpL = hpR = lpL = lpR = 0.0f;
}

void TripleVerbAudioProcessor::handleMidiMessages(const juce::MidiBuffer& midiMessages) {
    auto setNormalizedParam = [this](const juce::String& paramID, int ccValue) {
        if (auto* param = apvts.getParameter(paramID)) {
            const float normVal = juce::jlimit(0.0f, 1.0f, static_cast<float>(ccValue) / 127.0f);
            param->setValueNotifyingHost(normVal);
        }
    };

    for (const auto metadata : midiMessages) {
        const auto msg = metadata.getMessage();

        if (msg.isController()) {
            const int cc  = msg.getControllerNumber();
            const int val = msg.getControllerValue();

            switch (cc) {
                case 1:  setNormalizedParam("modDepth",  val); break;
                case 14: setNormalizedParam("engine",    val); break;
                case 15: setNormalizedParam("subMode",   val); break;
                case 16: setNormalizedParam("era",       val); break;
                case 20: setNormalizedParam("preDelay",  val); break;
                case 21: setNormalizedParam("decay",     val); break;
                case 22: setNormalizedParam("size",      val); break;
                case 23: setNormalizedParam("diffusion", val); break;
                case 24: setNormalizedParam("damping",   val); break;
                case 25: setNormalizedParam("bassDamp",  val); break;
                case 26: setNormalizedParam("modRate",   val); break;
                case 27: setNormalizedParam("lowCut",    val); break;
                case 28: setNormalizedParam("highCut",   val); break;
                case 29: setNormalizedParam("width",     val); break;
                case 64: midiFreezeActive.store(val >= 64, std::memory_order_relaxed); break;
                case 91: setNormalizedParam("mix",       val); break;
                default: break;
            }
        } else if (msg.isProgramChange()) {
            pendingProgramChange.store(msg.getProgramChangeNumber(), std::memory_order_relaxed);
            triggerAsyncUpdate();
        }
    }
}

void TripleVerbAudioProcessor::handleAsyncUpdate() {
    const int prog = pendingProgramChange.exchange(-1, std::memory_order_relaxed);
    if (prog < 0)
        return;

    const int total = static_cast<int>(presetManager.getAllPresets().size());
    if (prog < total) {
        presetManager.loadPreset(prog);
        updateHostDisplay(juce::AudioProcessor::ChangeDetails().withProgramChanged(true));
    }
}

void TripleVerbAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages) {
    juce::ScopedNoDenormals noDenormals;

    if (!midiMessages.isEmpty()) {
        handleMidiMessages(midiMessages);
        midiMessages.clear();
    }

    const int numSamples = buffer.getNumSamples();
    const int numIn  = getTotalNumInputChannels();
    const int numOut = getTotalNumOutputChannels();

    for (int ch = 2; ch < numOut; ++ch)
        buffer.clear(ch, 0, numSamples);

    if (buffer.getNumChannels() < 2 || numSamples == 0)
        return;

    const bool freeze = midiFreezeActive.load(std::memory_order_relaxed);
    const bool isTriple = apvts.getRawParameterValue("tripleMode")->load() > 0.5f;

    if (isTriple != wasTripleMode) {
        resetAllTripleStates();
        wasTripleMode = isTriple;
    }

    float* chL = buffer.getWritePointer(0);
    float* chR = buffer.getWritePointer(1);
    const float srF = static_cast<float>(currentSampleRate);
    float wetPeak = 0.0f;

    // =========================================================================
    // TRIPLE-VERB MULTI-ENGINE MODE (Parallel or Serial)
    // =========================================================================
    if (isTriple) {
        const bool isSerial = static_cast<int>(apvts.getRawParameterValue("tripleRouting")->load()) == 1;
        const int orderIdx  = std::clamp(static_cast<int>(apvts.getRawParameterValue("tripleOrder")->load()), 0, 5);

        std::array<TripleEngineDSPState, 3> localStates{};
        {
            juce::SpinLock::ScopedLockType lock(triplePresetLock);
            localStates = tripleStates;
        }

        std::array<bool, 3> enabled{};
        std::array<float, 3> hpCoeff{};
        std::array<float, 3> lpCoeff{};
        std::array<float, 3> oneMinusLp{};

        int activeCount = 0;
        for (size_t e = 0; e < 3; ++e) {
            const juce::String idx(static_cast<int>(e));
            enabled[e] = apvts.getRawParameterValue("tv_en_" + idx)->load() > 0.5f;
            if (enabled[e]) ++activeCount;

            auto& st = localStates[e];
            st.params.engine = static_cast<int>(e);
            if (freeze)
                st.params.decay = 20.0f;

            smoothTvPreDelay[e].setTargetValue(st.params.preDelay * 0.001f * srF);

            const float lowDb  = apvts.getRawParameterValue("tv_eqLow_" + idx)->load();
            const float midDb  = apvts.getRawParameterValue("tv_eqMid_" + idx)->load();
            const float highDb = apvts.getRawParameterValue("tv_eqHigh_" + idx)->load();
            tvEQ[e].updateCoefficients(lowDb, midDb, highDb);

            const float volDb = apvts.getRawParameterValue("tv_vol_" + idx)->load();
            const float volGain = (volDb <= -23.95f) ? 0.0f : juce::Decibels::decibelsToGain(volDb);
            smoothTvVol[e].setTargetValue(volGain);
            smoothTvPan[e].setTargetValue(apvts.getRawParameterValue("tv_pan_" + idx)->load());

            hpCoeff[e]    = 1.0f - std::exp(-juce::MathConstants<float>::twoPi * st.lowCut / srF);
            lpCoeff[e]    = std::exp(-juce::MathConstants<float>::twoPi * st.highCut / srF);
            oneMinusLp[e] = 1.0f - lpCoeff[e];
        }

        if (enabled[0]) fdnEngine.updateBlock(localStates[0].params);
        if (enabled[1]) dattorroEngine.updateBlock(localStates[1].params);
        if (enabled[2]) nonLinEngine.updateBlock(localStates[2].params);

        smoothTripleMix.setTargetValue(apvts.getRawParameterValue("tripleMasterMix")->load());

        constexpr float kSqrt2 = 1.41421356237f;

        auto processSingleRow = [&](size_t e, float srcL, float srcR, float& outL, float& outR) noexcept {
            const float preSamp = smoothTvPreDelay[e].getNextValue();
            tvPreDelayL[e].push(srcL);
            tvPreDelayR[e].push(srcR);
            const float inL = (preSamp > 1.0f) ? tvPreDelayL[e].read(preSamp) : srcL;
            const float inR = (preSamp > 1.0f) ? tvPreDelayR[e].read(preSamp) : srcR;

            float wL = 0.0f, wR = 0.0f;
            if (e == 0)      fdnEngine.processSample(inL, inR, wL, wR);
            else if (e == 1) dattorroEngine.processSample(inL, inR, wL, wR);
            else             nonLinEngine.processSample(inL, inR, wL, wR);

            tvEraStage[e].process(wL, wR, localStates[e].params.era);

            // Wet Low-Cut & High-Cut from engine's selected preset
            tvHpL[e] += hpCoeff[e] * (wL - tvHpL[e]);
            tvHpR[e] += hpCoeff[e] * (wR - tvHpR[e]);
            wL -= tvHpL[e];
            wR -= tvHpR[e];

            tvLpL[e] = wL * oneMinusLp[e] + tvLpL[e] * lpCoeff[e];
            tvLpR[e] = wR * oneMinusLp[e] + tvLpR[e] * lpCoeff[e];
            wL = tvLpL[e];
            wR = tvLpR[e];

            // Stereo Width from engine's selected preset
            const float w = localStates[e].width;
            const float mid  = 0.5f * (wL + wR);
            const float side = 0.5f * (wL - wR) * w;
            wL = mid + side;
            wR = mid - side;

            // 3-Band Channel Strip EQ
            tvEQ[e].processSample(wL, wR);

            // Equal-power stereo pan (unity at center) & channel level
            const float pan = std::clamp(smoothTvPan[e].getNextValue(), -1.0f, 1.0f);
            const float panAngle = (pan + 1.0f) * 0.5f * juce::MathConstants<float>::halfPi;
            const float gainL = std::cos(panAngle) * kSqrt2;
            const float gainR = std::sin(panAngle) * kSqrt2;
            const float vol   = smoothTvVol[e].getNextValue();

            outL = wL * gainL * vol;
            outR = wR * gainR * vol;
        };

        for (int i = 0; i < numSamples; ++i) {
            const float dryL = chL[i];
            const float dryR = (numIn > 1) ? chR[i] : dryL;

            float wetL = 0.0f, wetR = 0.0f;

            if (activeCount > 0) {
                if (!isSerial) {
                    // Parallel: all enabled engines receive dry input and sum together
                    for (size_t e = 0; e < 3; ++e) {
                        if (enabled[e]) {
                            float rowL = 0.0f, rowR = 0.0f;
                            processSingleRow(e, dryL, dryR, rowL, rowR);
                            wetL += rowL;
                            wetR += rowR;
                        } else {
                            smoothTvPreDelay[e].skip(1);
                            smoothTvPan[e].skip(1);
                            smoothTvVol[e].skip(1);
                        }
                    }
                } else {
                    // Serial: signal flows through enabled engines in kOrderTable[orderIdx] order
                    float sigL = dryL;
                    float sigR = dryR;
                    for (int slot = 0; slot < 3; ++slot) {
                        const auto e = static_cast<size_t>(kOrderTable[orderIdx][slot]);
                        if (enabled[e]) {
                            float rowL = 0.0f, rowR = 0.0f;
                            processSingleRow(e, sigL, sigR, rowL, rowR);
                            sigL = rowL;
                            sigR = rowR;
                        } else {
                            smoothTvPreDelay[e].skip(1);
                            smoothTvPan[e].skip(1);
                            smoothTvVol[e].skip(1);
                        }
                    }
                    wetL = sigL;
                    wetR = sigR;
                }
            } else {
                for (size_t e = 0; e < 3; ++e) {
                    smoothTvPreDelay[e].skip(1);
                    smoothTvPan[e].skip(1);
                    smoothTvVol[e].skip(1);
                }
            }

            wetPeak = std::max(wetPeak, std::max(std::abs(wetL), std::abs(wetR)));

            const float m = smoothTripleMix.getNextValue();
            const float dryGain = std::cos(m * juce::MathConstants<float>::halfPi);
            const float wetGain = std::sin(m * juce::MathConstants<float>::halfPi);

            chL[i] = dryL * dryGain + wetL * wetGain;
            chR[i] = dryR * dryGain + wetR * wetGain;
        }

        visualizerFIFO.push(wetPeak);
        return;
    }

    // =========================================================================
    // STANDARD SINGLE-ENGINE MODE
    // =========================================================================
    ReverbParams p;
    p.engine    = std::clamp(static_cast<int>(apvts.getRawParameterValue("engine")->load()), 0, 2);
    p.subMode   = std::clamp(static_cast<int>(apvts.getRawParameterValue("subMode")->load()), 0, 3);
    p.era       = std::clamp(static_cast<int>(apvts.getRawParameterValue("era")->load()), 0, 2);
    p.preDelay  = apvts.getRawParameterValue("preDelay")->load();
    p.decay     = freeze ? 20.0f : apvts.getRawParameterValue("decay")->load();
    p.size      = apvts.getRawParameterValue("size")->load();
    p.diffusion = apvts.getRawParameterValue("diffusion")->load();
    p.damping   = apvts.getRawParameterValue("damping")->load();
    p.bassDamp  = apvts.getRawParameterValue("bassDamp")->load();
    p.modRate   = apvts.getRawParameterValue("modRate")->load();
    p.modDepth  = apvts.getRawParameterValue("modDepth")->load();

    if (p.engine != lastEngine) {
        if (p.engine == 0)      fdnEngine.reset();
        else if (p.engine == 1) dattorroEngine.reset();
        else                    nonLinEngine.reset();
        eraStage.reset();
        hpL = hpR = lpL = lpR = 0.0f;
        lastEngine = p.engine;
    }

    if (p.engine == 0)      fdnEngine.updateBlock(p);
    else if (p.engine == 1) dattorroEngine.updateBlock(p);
    else                    nonLinEngine.updateBlock(p);

    const float lowCut  = apvts.getRawParameterValue("lowCut")->load();
    const float highCut = apvts.getRawParameterValue("highCut")->load();

    smoothPreDelay.setTargetValue(p.preDelay * 0.001f * srF);
    smoothWidth.setTargetValue(apvts.getRawParameterValue("width")->load());
    smoothMix.setTargetValue(apvts.getRawParameterValue("mix")->load());

    const float hpCoeff = 1.0f - std::exp(-juce::MathConstants<float>::twoPi * lowCut / srF);
    const float lpCoeff = std::exp(-juce::MathConstants<float>::twoPi * highCut / srF);
    const float oneMinusLp = 1.0f - lpCoeff;

    for (int i = 0; i < numSamples; ++i) {
        const float dryL = chL[i];
        const float dryR = (numIn > 1) ? chR[i] : dryL;

        const float preSamp = smoothPreDelay.getNextValue();
        preDelayL.push(dryL);
        preDelayR.push(dryR);
        const float inL = (preSamp > 1.0f) ? preDelayL.read(preSamp) : dryL;
        const float inR = (preSamp > 1.0f) ? preDelayR.read(preSamp) : dryR;

        float wetL = 0.0f, wetR = 0.0f;
        if (p.engine == 0)      fdnEngine.processSample(inL, inR, wetL, wetR);
        else if (p.engine == 1) dattorroEngine.processSample(inL, inR, wetL, wetR);
        else                    nonLinEngine.processSample(inL, inR, wetL, wetR);

        eraStage.process(wetL, wetR, p.era);

        hpL += hpCoeff * (wetL - hpL);
        hpR += hpCoeff * (wetR - hpR);
        wetL -= hpL;
        wetR -= hpR;

        lpL = wetL * oneMinusLp + lpL * lpCoeff;
        lpR = wetR * oneMinusLp + lpR * lpCoeff;
        wetL = lpL;
        wetR = lpR;

        const float w = smoothWidth.getNextValue();
        const float mid  = 0.5f * (wetL + wetR);
        const float side = 0.5f * (wetL - wetR) * w;
        wetL = mid + side;
        wetR = mid - side;

        wetPeak = std::max(wetPeak, std::max(std::abs(wetL), std::abs(wetR)));

        const float m = smoothMix.getNextValue();
        const float dryGain = std::cos(m * juce::MathConstants<float>::halfPi);
        const float wetGain = std::sin(m * juce::MathConstants<float>::halfPi);

        chL[i] = dryL * dryGain + wetL * wetGain;
        chR[i] = dryR * dryGain + wetR * wetGain;
    }

    visualizerFIFO.push(wetPeak);
}

void TripleVerbAudioProcessor::getStateInformation(juce::MemoryBlock& destData) {
    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml(state.createXml());

    // Store Triple-Verb selected preset names per engine for DAW session recall
    const auto& all = presetManager.getAllPresets();
    for (int e = 0; e < 3; ++e) {
        const int idx = getTriplePresetIndexForEngine(e);
        if (idx >= 0 && idx < static_cast<int>(all.size()))
            xml->setAttribute("triplePresetName_" + juce::String(e), all[static_cast<size_t>(idx)].name);
    }

    copyXmlToBinary(*xml, destData);
}

void TripleVerbAudioProcessor::setStateInformation(const void* data, int sizeInBytes) {
    std::unique_ptr<juce::XmlElement> xml(getXmlFromBinary(data, sizeInBytes));
    if (xml != nullptr && xml->hasTagName(apvts.state.getType())) {
        apvts.replaceState(juce::ValueTree::fromXml(*xml));

        const auto& all = presetManager.getAllPresets();
        for (int e = 0; e < 3; ++e) {
            const auto savedName = xml->getStringAttribute("triplePresetName_" + juce::String(e), {});
            if (savedName.isNotEmpty()) {
                for (int i = 0; i < static_cast<int>(all.size()); ++i) {
                    if (all[static_cast<size_t>(i)].engine == e && all[static_cast<size_t>(i)].name == savedName) {
                        setTriplePresetForEngine(e, i);
                        break;
                    }
                }
            }
        }
    }
}

juce::AudioProcessorEditor* TripleVerbAudioProcessor::createEditor() {
    return new TripleVerbAudioProcessorEditor(*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() {
    return new TripleVerbAudioProcessor();
}
