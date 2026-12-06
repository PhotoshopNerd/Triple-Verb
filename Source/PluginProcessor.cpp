#include "PluginProcessor.h"
#include "PluginEditor.h"

TripleVerbAudioProcessor::TripleVerbAudioProcessor()
    : AudioProcessor(BusesProperties()
                     .withInput("Input", juce::AudioChannelSet::stereo(), true)
                     .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "PARAMETERS", createParameterLayout()),
      presetManager(apvts)
{
}

juce::AudioProcessorValueTreeState::ParameterLayout TripleVerbAudioProcessor::createParameterLayout() {
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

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

    return { params.begin(), params.end() };
}

bool TripleVerbAudioProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const {
    const auto& out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::stereo())
        return false;
    const auto& in = layouts.getMainInputChannelSet();
    return in == juce::AudioChannelSet::stereo() || in == juce::AudioChannelSet::mono();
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

    smoothPreDelay.setCurrentAndTargetValue(apvts.getRawParameterValue("preDelay")->load() * 0.001f * static_cast<float>(sampleRate));
    smoothMix.setCurrentAndTargetValue(apvts.getRawParameterValue("mix")->load());
    smoothWidth.setCurrentAndTargetValue(apvts.getRawParameterValue("width")->load());

    lastEngine = static_cast<int>(apvts.getRawParameterValue("engine")->load());
    hpL = hpR = lpL = lpR = 0.0f;
}

void TripleVerbAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer&) {
    juce::ScopedNoDenormals noDenormals;

    const int numSamples = buffer.getNumSamples();
    const int numIn  = getTotalNumInputChannels();
    const int numOut = getTotalNumOutputChannels();

    for (int ch = 2; ch < numOut; ++ch)
        buffer.clear(ch, 0, numSamples);

    if (buffer.getNumChannels() < 2 || numSamples == 0)
        return;

    ReverbParams p;
    p.engine    = std::clamp(static_cast<int>(apvts.getRawParameterValue("engine")->load()), 0, 2);
    p.subMode   = std::clamp(static_cast<int>(apvts.getRawParameterValue("subMode")->load()), 0, 3);
    p.era       = std::clamp(static_cast<int>(apvts.getRawParameterValue("era")->load()), 0, 2);
    p.preDelay  = apvts.getRawParameterValue("preDelay")->load();
    p.decay     = apvts.getRawParameterValue("decay")->load();
    p.size      = apvts.getRawParameterValue("size")->load();
    p.diffusion = apvts.getRawParameterValue("diffusion")->load();
    p.damping   = apvts.getRawParameterValue("damping")->load();
    p.bassDamp  = apvts.getRawParameterValue("bassDamp")->load();
    p.modRate   = apvts.getRawParameterValue("modRate")->load();
    p.modDepth  = apvts.getRawParameterValue("modDepth")->load();

    // Reset newly selected engine cleanly on topology switch to prevent stale tail bursts
    if (p.engine != lastEngine) {
        if (p.engine == 0)      fdnEngine.reset();
        else if (p.engine == 1) dattorroEngine.reset();
        else                    nonLinEngine.reset();
        eraStage.reset();
        hpL = hpR = lpL = lpR = 0.0f;
        lastEngine = p.engine;
    }

    // Precompute all DSP coefficients once per audio block
    if (p.engine == 0)      fdnEngine.updateBlock(p);
    else if (p.engine == 1) dattorroEngine.updateBlock(p);
    else                    nonLinEngine.updateBlock(p);

    const float lowCut  = apvts.getRawParameterValue("lowCut")->load();
    const float highCut = apvts.getRawParameterValue("highCut")->load();

    smoothPreDelay.setTargetValue(p.preDelay * 0.001f * static_cast<float>(currentSampleRate));
    smoothWidth.setTargetValue(apvts.getRawParameterValue("width")->load());
    smoothMix.setTargetValue(apvts.getRawParameterValue("mix")->load());

    const float srF = static_cast<float>(currentSampleRate);
    const float hpCoeff = 1.0f - std::exp(-juce::MathConstants<float>::twoPi * lowCut / srF);
    const float lpCoeff = std::exp(-juce::MathConstants<float>::twoPi * highCut / srF);
    const float oneMinusLp = 1.0f - lpCoeff;

    float* chL = buffer.getWritePointer(0);
    float* chR = buffer.getWritePointer(1);

    float wetPeak = 0.0f;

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

        // Wet Low-Cut & High-Cut
        hpL += hpCoeff * (wetL - hpL);
        hpR += hpCoeff * (wetR - hpR);
        wetL -= hpL;
        wetR -= hpR;

        lpL = wetL * oneMinusLp + lpL * lpCoeff;
        lpR = wetR * oneMinusLp + lpR * lpCoeff;
        wetL = lpL;
        wetR = lpR;

        // Stereo Mid/Side Width
        const float w = smoothWidth.getNextValue();
        const float mid  = 0.5f * (wetL + wetR);
        const float side = 0.5f * (wetL - wetR) * w;
        wetL = mid + side;
        wetR = mid - side;

        wetPeak = std::max(wetPeak, std::max(std::abs(wetL), std::abs(wetR)));

        // Equal-power dry/wet mix (smooth, no -6dB mid-position dip)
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
    copyXmlToBinary(*xml, destData);
}

void TripleVerbAudioProcessor::setStateInformation(const void* data, int sizeInBytes) {
    std::unique_ptr<juce::XmlElement> xml(getXmlFromBinary(data, sizeInBytes));
    if (xml != nullptr && xml->hasTagName(apvts.state.getType()))
        apvts.replaceState(juce::ValueTree::fromXml(*xml));
}

juce::AudioProcessorEditor* TripleVerbAudioProcessor::createEditor() {
    return new TripleVerbAudioProcessorEditor(*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() {
    return new TripleVerbAudioProcessor();
}
