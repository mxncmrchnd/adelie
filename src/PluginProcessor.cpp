#include "PluginProcessor.h"
#include "PluginEditor.h"

// VoiceFilter
void VoiceFilter::getStageQs (int slope, float resonance, float& q0, float& q1) {
    constexpr float maxQ = 10.0f;
    // resonance 0 = flat (Butterworth) response, 1 = Q of maxQ on the resonant stage
    auto resonantQ = [&] (float baseQ) { return baseQ * std::pow (maxQ / baseQ, juce::jlimit (0.0f, 1.0f, resonance)); };
    if (slope == 0) {
        q0 = resonantQ (0.7071f);   // 2nd-order Butterworth
        q1 = 0.7071f;               // unused
    } else {
        q0 = 0.5412f;               // 4th-order Butterworth: two stages with these Qs
        q1 = resonantQ (1.3066f);
    }
}

void VoiceFilter::prepare (double newSampleRate, juce::dsp::StateVariableTPTFilterType type) {
    sampleRate = newSampleRate;
    juce::dsp::ProcessSpec spec { newSampleRate, 512, 2 };
    for (auto& stage : stages) {
        stage.prepare (spec);
        stage.setType (type);
    }
    cutoff.reset (newSampleRate, 0.02); // 20 ms cutoff smoothing
    prepared = true;
    cutoff.setCurrentAndTargetValue (clampCutoff (params.cutoff));
    applyCutoff (cutoff.getCurrentValue());
    updateResonance();
    for (auto& stage : stages)
        stage.reset();
}

float VoiceFilter::clampCutoff (float hz) const {
    return juce::jlimit (20.0f, (float) (sampleRate * 0.45), hz);
}

void VoiceFilter::setParams (const FilterParams& newParams) {
    const auto old = params;
    params = newParams;
    if (!prepared) return;
    cutoff.setTargetValue (clampCutoff (params.cutoff));
    if (params.slope != old.slope || params.resonance != old.resonance)
        updateResonance();
    if (params.enabled && !old.enabled)
        snapToTarget();          // just switched on: start from a clean state
    else if (params.slope != old.slope)
        stages[1].reset();       // second stage was idle (or is going idle)
}

void VoiceFilter::snapToTarget() {
    if (!prepared) return;
    cutoff.setCurrentAndTargetValue (cutoff.getTargetValue());
    applyCutoff (cutoff.getCurrentValue());
    for (auto& stage : stages)
        stage.reset();
}

void VoiceFilter::advance (int numSamples) {
    if (cutoff.isSmoothing())
        applyCutoff (cutoff.skip (numSamples));
}

void VoiceFilter::applyCutoff (float hz) {
    for (auto& stage : stages)
        stage.setCutoffFrequency (hz);
}

void VoiceFilter::updateResonance() {
    float q0, q1;
    getStageQs (params.slope, params.resonance, q0, q1);
    stages[0].setResonance (q0);
    stages[1].setResonance (q1);
}

float VoiceFilter::processSample (int channel, float x) {
    x = stages[0].processSample (channel, x);
    if (params.slope == 1)
        x = stages[1].processSample (channel, x);
    return x;
}

void VoiceFilter::snapToZero() {
    for (auto& stage : stages)
        stage.snapToZero();
}

// SynthVoice : voices management
bool SynthVoice::canPlaySound (juce::SynthesiserSound* sound) {
    if (!isEnabled) return false;
    return dynamic_cast<SynthSound*> (sound) != nullptr;
}

void SynthVoice::setGlideTime(float seconds, double sampleRate) {
    glideActive = seconds > 0.001f;
    if (glideActive && sampleRate > 0.0)
        glideCoeff = std::exp(-10.0f / (float)(seconds * sampleRate));
    else
        glideCoeff = 0.0f;
}

void SynthVoice::startNote(int midiNoteNumber, float velocity, juce::SynthesiserSound*, int) {
    if (isMonoMode) {
        bool isLegato = isVoiceActive() && adsr.isActive(); // already playing = legato
        targetNotePitch = (float)midiNoteNumber;
        if (!isLegato) {
            currentNotePitch = (float)midiNoteNumber; // snap on first note
            adsr.reset();
            level = velocity * 0.15f;
            lowPassFilter.snapToTarget();
            highPassFilter.snapToTarget();
        }
        adsr.noteOn();
        heldNotes.erase(std::remove(heldNotes.begin(), heldNotes.end(), midiNoteNumber), heldNotes.end());
        heldNotes.push_back(midiNoteNumber);
    }
    else {
        currentNotePitch = (float)midiNoteNumber;
        targetNotePitch  = (float)midiNoteNumber;
        level = velocity * 0.15f;
        adsr.reset();
        adsr.noteOn();
        lowPassFilter.snapToTarget();
        highPassFilter.snapToTarget();
        heldNotes.push_back(midiNoteNumber);
    }
}

void SynthVoice::stopNote(float, bool allowTailOff) {
    if (isMonoMode) {
        heldNotes.erase(std::remove(heldNotes.begin(), heldNotes.end(), getCurrentlyPlayingNote()), heldNotes.end());
        if (!heldNotes.empty()) {
            targetNotePitch = (float)heldNotes.back();
            return;
        }
        heldNotes.clear();
        adsr.noteOff();
        return;
    }
    heldNotes.clear();
    if (allowTailOff)
        adsr.noteOff();
    else {
        adsr.reset();
        clearCurrentNote();
    }
}

void SynthVoice::pitchWheelMoved (int) {}
void SynthVoice::controllerMoved (int, int) {}

void SynthVoice::setADSRParameters (const juce::ADSR::Parameters& params) {
    adsr.setParameters (params);
}

void SynthVoice::setOscParams (int oscIndex, const OscParams& params) {
    oscStates[oscIndex].params = params;
}

void SynthVoice::setLFOModulation (float ampMod, float pitchMult) {
    lfoAmpMod    = ampMod;
    lfoPitchMult = pitchMult;
}

void SynthVoice::setFilterParams (const FilterParams& lowPass, const FilterParams& highPass) {
    lowPassFilter.setParams (lowPass);
    highPassFilter.setParams (highPass);
}

void SynthVoice::setCurrentPlaybackSampleRate (double newRate) {
    juce::SynthesiserVoice::setCurrentPlaybackSampleRate (newRate);
    if (newRate > 0.0) {
        lowPassFilter.prepare  (newRate, juce::dsp::StateVariableTPTFilterType::lowpass);
        highPassFilter.prepare (newRate, juce::dsp::StateVariableTPTFilterType::highpass);
    }
}

float SynthVoice::generateSample (int waveType, double angle, juce::Random& rng) {
    switch (waveType) {
        case 0: return (float) std::sin (angle);
        case 1: {
            double phase = angle / juce::MathConstants<double>::twoPi;
            return (float) (2.0 * (phase - std::floor (phase + 0.5)));
        }
        case 2: return (float) (2.0 / juce::MathConstants<double>::pi * std::asin (std::sin (angle)));
        case 3: return std::sin (angle) >= 0.0 ? 1.0f : -1.0f;
        case 4: return rng.nextFloat() * 2.0f - 1.0f;
        default: return (float) std::sin (angle);
    }
}

void SynthVoice::renderNextBlock(juce::AudioBuffer<float>& outputBuffer, int startSample, int numSamples) {
    if(!adsr.isActive()) {
        clearCurrentNote();
        return;
    }
    const double sr = getSampleRate();
    const bool isStereo = outputBuffer.getNumChannels() >= 2;
    // pre-block : pan and unison
    for (int o = 0; o < numOscillators; ++o) {
        auto& state = oscStates[o];
        if (!state.params.enabled) continue;
        int n = juce::jlimit(1, maxUnisonVoices, state.params.numUnisonVoices);
        for (int v = 0; v <n; ++v){
            double spacing = (n > 1) ? (double(v) / (n-1) * 2.0 - 1.0) : 0.0;
            float panPos = juce::jlimit(-1.0f, 1.0f, (float) spacing * state.params.spread);
            float panAngle = (panPos + 1.0f) * juce::MathConstants<float>::pi * 0.25f;
            state.panL[v] = std::cos(panAngle);
            state.panR[v] = std::sin(panAngle);
        }
    }
    // helper lambda
    auto computeAngleDeltas = [&](float pitchNote) {
        for (int o = 0; o < numOscillators; ++o) {
            auto& state = oscStates[o];
            if (!state.params.enabled) continue;
            int n = juce::jlimit(1, maxUnisonVoices, state.params.numUnisonVoices);
            for (int v = 0; v < n; ++v) {
                double spacing = (n > 1) ? (double(v) / (n - 1) * 2.0 - 1.0) : 0.0;
                double detune  = std::pow(2.0, (spacing * state.params.detuneCents) / 1200.0);
                double freq    = juce::MidiMessage::getMidiNoteInHertz(
                                     (pitchNote + (float)state.params.pitchSemitones)) * detune;
                state.angleDeltas[v] = (freq / sr)
                                     * juce::MathConstants<double>::twoPi
                                     * lfoPitchMult;
            }
        }
    };
    // pre-block for pitch (poly or mono without glide)
    const bool perSamplePitch = isMonoMode && glideActive;
    if (!perSamplePitch) {
        // Snap current pitch to target (no glide)
        currentNotePitch = targetNotePitch;
        computeAngleDeltas(currentNotePitch);
    }
    // sample loop
    for (int s = 0; s < numSamples; ++s) {
        // Per-sample pitch update for mono glide only
        if (perSamplePitch) {
            currentNotePitch = targetNotePitch
                            + glideCoeff * (currentNotePitch - targetNotePitch);
            if (std::abs(currentNotePitch - targetNotePitch) < 0.01f)
                currentNotePitch = targetNotePitch;
            computeAngleDeltas(currentNotePitch);
        }
        if (s % filterUpdateInterval == 0) {
            highPassFilter.advance (filterUpdateInterval);
            lowPassFilter.advance  (filterUpdateInterval);
        }
        float adsrGain    = adsr.getNextSample();
        float leftSample  = 0.0f, rightSample = 0.0f;
        for (int o = 0; o < numOscillators; ++o) {
            auto& state = oscStates[o];
            if (!state.params.enabled) continue;
            int n = juce::jlimit(1, maxUnisonVoices, state.params.numUnisonVoices);
            float oscL = 0.0f, oscR = 0.0f;
            for (int v = 0; v < n; ++v) {
                float sample = generateSample(state.params.waveType, state.angles[v], noiseRandom);
                oscL += sample * state.panL[v];
                oscR += sample * state.panR[v];
                state.angles[v] += state.angleDeltas[v];
                if (state.angles[v] >= juce::MathConstants<double>::twoPi)
                    state.angles[v] -= juce::MathConstants<double>::twoPi;
            }
            float unisonGain = 1.0f / std::sqrt((float)n);
            leftSample  += oscL * unisonGain * state.params.volume;
            rightSample += oscR * unisonGain * state.params.volume;
        }
        // filters (before the amp envelope, like a VCF -> VCA chain)
        if (highPassFilter.isEnabled()) {
            leftSample  = highPassFilter.processSample (0, leftSample);
            rightSample = highPassFilter.processSample (1, rightSample);
        }
        if (lowPassFilter.isEnabled()) {
            leftSample  = lowPassFilter.processSample (0, leftSample);
            rightSample = lowPassFilter.processSample (1, rightSample);
        }
        float finalL = leftSample  * level * adsrGain * lfoAmpMod;
        float finalR = rightSample * level * adsrGain * lfoAmpMod;
        if (isStereo) {
            outputBuffer.addSample(0, startSample, finalL);
            outputBuffer.addSample(1, startSample, finalR);
        } else {
            outputBuffer.addSample(0, startSample, (finalL + finalR) * 0.5f);
        }
        ++startSample;
        if (!adsr.isActive()) {
            clearCurrentNote();
            break;
        }
    }
    highPassFilter.snapToZero();
    lowPassFilter.snapToZero();
}

//AdelieAudioProcessor
float AdelieAudioProcessor::computeLFO (double phase, int waveType) {
    switch (waveType) {
        case 0: return (float) std::sin (phase * juce::MathConstants<double>::twoPi);
        case 1: return (float) (2.0 * phase - 1.0);
        case 2: return phase < 0.5 ? 1.0f : -1.0f;
        default: return (float) std::sin (phase * juce::MathConstants<double>::twoPi);
    }
}

//APVTS
juce::AudioProcessorValueTreeState::ParameterLayout AdelieAudioProcessor::createParameterLayout() {
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;
    // ADSR
    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        "attack",  "Attack",  juce::NormalisableRange<float> (0.001f, 2.0f, 0.0f, 0.4f), 0.01f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        "decay",   "Decay",   juce::NormalisableRange<float> (0.001f, 2.0f, 0.0f, 0.4f), 0.1f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        "sustain", "Sustain", juce::NormalisableRange<float> (0.0f, 1.0f, 0.00f), 0.8f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        "release", "Release", juce::NormalisableRange<float> (0.005f, 3.0f, 0.0f, 0.4f), 0.3f));
    // Oscillators
    const juce::StringArray waveTypes { "Sine", "Saw", "Triangle", "Square", "Noise" };
    for (int i = 1; i <= 3; ++i) {
        juce::String id   = "osc" + juce::String (i) + "_";
        juce::String name = "OSC " + juce::String (i) + " ";
        params.push_back (std::make_unique<juce::AudioParameterBool> (
            id + "enabled", name + "Enabled", i == 1));
        params.push_back (std::make_unique<juce::AudioParameterChoice> (
            id + "wave", name + "Wave", waveTypes, 0));
        params.push_back (std::make_unique<juce::AudioParameterFloat> (
            id + "volume", name + "Volume",
            juce::NormalisableRange<float> (0.0f, 1.0f, 0.001f), i == 1 ? 1.0f : 0.7f));
        params.push_back (std::make_unique<juce::AudioParameterInt> (
            id + "pitch", name + "Pitch", -12, 12, 0));
        params.push_back (std::make_unique<juce::AudioParameterFloat> (
            id + "detune", name + "Detune",
            juce::NormalisableRange<float> (0.0f, 100.0f, 0.5f), 0.0f));
        params.push_back (std::make_unique<juce::AudioParameterInt> (
            id + "voices", name + "Voices", 1, 8, 1));
        params.push_back (std::make_unique<juce::AudioParameterFloat> (
            id + "spread", name + "Spread",
            juce::NormalisableRange<float> (0.0f, 1.0f, 0.001f), 0.0f));
    }
    // LFOs
    const juce::StringArray lfoWaves { "Sine", "Saw", "Square" };
    const juce::StringArray lfoRates { "1/1", "1/2", "1/4", "1/8", "1/16" };
    params.push_back (std::make_unique<juce::AudioParameterChoice> (
        "lfoAmp_wave",  "LFO Amp Wave",  lfoWaves, 0));
    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        "lfoAmp_depth", "LFO Amp Depth",
        juce::NormalisableRange<float> (0.0f, 1.0f, 0.001f), 0.0f));
    params.push_back (std::make_unique<juce::AudioParameterChoice> (
        "lfoAmp_rate",  "LFO Amp Rate",  lfoRates, 2));
    params.push_back (std::make_unique<juce::AudioParameterChoice> (
        "lfoPitch_wave",  "LFO Pitch Wave",  lfoWaves, 0));
    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        "lfoPitch_depth", "LFO Pitch Depth",
        juce::NormalisableRange<float> (0.0f, 12.0f, 0.01f), 0.0f));
    params.push_back (std::make_unique<juce::AudioParameterChoice> (
        "lfoPitch_rate",  "LFO Pitch Rate",  lfoRates, 2));
    // Filters
    params.push_back (std::make_unique<juce::AudioParameterBool> (
        "lp_enabled", "LP Enabled", false));
    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        "lp_cutoff", "LP Cutoff",
        juce::NormalisableRange<float> (20.0f, 20000.0f, 0.1f, 0.25f), 20000.0f));
    params.push_back (std::make_unique<juce::AudioParameterBool> (
        "hp_enabled", "HP Enabled", false));
    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        "hp_cutoff", "HP Cutoff",
        juce::NormalisableRange<float> (20.0f, 20000.0f, 0.1f, 0.25f), 20.0f));
    // Defaults (no resonance, 12 dB) give the same response as before these parameters existed
    const juce::StringArray filterSlopes { "12 dB", "24 dB" };
    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        "lp_resonance", "LP Resonance", juce::NormalisableRange<float> (0.0f, 1.0f, 0.001f), 0.0f));
    params.push_back (std::make_unique<juce::AudioParameterChoice> (
        "lp_slope", "LP Slope", filterSlopes, 0));
    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        "hp_resonance", "HP Resonance", juce::NormalisableRange<float> (0.0f, 1.0f, 0.001f), 0.0f));
    params.push_back (std::make_unique<juce::AudioParameterChoice> (
        "hp_slope", "HP Slope", filterSlopes, 0));
    // Mono + glide
    params.push_back (std::make_unique<juce::AudioParameterBool> ("mono", "Mono Mode", false));
    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        "glide", "Glide", juce::NormalisableRange<float>(0.0f, 2.0f, 0.001f, 0.3f), 0.0f));
    // Master volume
    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        "master_vol", "Master Volume", juce::NormalisableRange<float> (0.0f, 1.0f, 0.001f), 0.8f));
    return { params.begin(), params.end() };
}

// Constructor
AdelieAudioProcessor::AdelieAudioProcessor()
     : AudioProcessor (BusesProperties()
                      .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
       apvts (*this, nullptr, "Parameters", createParameterLayout()) {
        juce::Desktop::getInstance().setGlobalScaleFactor(1.0f);     
        synthesiser.addSound (new SynthSound());
        for (int i = 0; i < 16; ++i)
            synthesiser.addVoice (new SynthVoice());
    }

// Destructor
AdelieAudioProcessor::~AdelieAudioProcessor() {}

const juce::String AdelieAudioProcessor::getName() const { return "Adelie"; }

bool AdelieAudioProcessor::acceptsMidi() const {
    #if JucePlugin_WantsMidiInput
        return true;
    #else
        return false;
    #endif
}

bool AdelieAudioProcessor::producesMidi() const {
    #if JucePlugin_ProducesMidiOutput
        return true;
    #else
        return false;
    #endif
}

bool AdelieAudioProcessor::isMidiEffect() const {
    #if JucePlugin_IsMidiEffect
        return true;
    #else
        return false;
    #endif
}

double AdelieAudioProcessor::getTailLengthSeconds() const { return 0.0; }
int AdelieAudioProcessor::getNumPrograms() { return 1; }
int AdelieAudioProcessor::getCurrentProgram() { return 0; }
void AdelieAudioProcessor::setCurrentProgram (int index) { juce::ignoreUnused (index); }
const juce::String AdelieAudioProcessor::getProgramName (int index) { juce::ignoreUnused (index); return {}; }
void AdelieAudioProcessor::changeProgramName (int index, const juce::String& newName) { juce::ignoreUnused (index, newName); }

void AdelieAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock) {
    juce::ignoreUnused (samplesPerBlock);
    synthesiser.setCurrentPlaybackSampleRate (sampleRate); // also prepares each voice's filters
    lfoAmpPhase   = 0.0;
    lfoPitchPhase = 0.0;
}

void AdelieAudioProcessor::releaseResources() {}

bool AdelieAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const {
    if (layouts.getMainOutputChannelSet() != juce::AudioChannelSet::mono()
     && layouts.getMainOutputChannelSet() != juce::AudioChannelSet::stereo())
        return false;
    return true;
}

void AdelieAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages) {
    juce::ScopedNoDenormals noDenormals;
    buffer.clear();
    keyboardState.processNextMidiBuffer (midiMessages, 0, buffer.getNumSamples(), true);
    bool monoMode = apvts.getRawParameterValue ("mono")->load() > 0.5f;
    float masterVol = apvts.getRawParameterValue ("master_vol")->load();
    juce::ADSR::Parameters adsrParams;
    adsrParams.attack  = apvts.getRawParameterValue ("attack")->load();
    adsrParams.decay   = apvts.getRawParameterValue ("decay")->load();
    adsrParams.sustain = apvts.getRawParameterValue ("sustain")->load();
    adsrParams.release = apvts.getRawParameterValue ("release")->load();
    OscParams oscParams[3];
    for (int i = 0; i < 3; ++i) {
        juce::String id = "osc" + juce::String (i + 1) + "_";
        oscParams[i].enabled         = apvts.getRawParameterValue (id + "enabled")->load() > 0.5f;
        oscParams[i].waveType        = (int) apvts.getRawParameterValue (id + "wave")->load();
        oscParams[i].volume          = apvts.getRawParameterValue (id + "volume")->load();
        oscParams[i].pitchSemitones  = (int) apvts.getRawParameterValue (id + "pitch")->load();
        oscParams[i].detuneCents     = apvts.getRawParameterValue (id + "detune")->load();
        oscParams[i].numUnisonVoices = (int) apvts.getRawParameterValue (id + "voices")->load();
        oscParams[i].spread          = apvts.getRawParameterValue (id + "spread")->load();
    }
    // LFOs
    const double lfoRateValues[] = { 1.0, 0.5, 0.25, 0.125, 0.0625 }; // in beats
    int   ampWave   = (int) apvts.getRawParameterValue ("lfoAmp_wave")->load();
    float ampDepth  = apvts.getRawParameterValue ("lfoAmp_depth")->load();
    int   ampRateIdx = juce::jlimit (0, 4, (int) apvts.getRawParameterValue ("lfoAmp_rate")->load());
    double ampRate  = lfoRateValues[ampRateIdx];
    int   pitchWave  = (int) apvts.getRawParameterValue ("lfoPitch_wave")->load();
    float pitchDepth = apvts.getRawParameterValue ("lfoPitch_depth")->load();
    int   pitchRateIdx = juce::jlimit (0, 4, (int) apvts.getRawParameterValue ("lfoPitch_rate")->load());
    double pitchRate = lfoRateValues[pitchRateIdx];
    bool synced = false;
    if (auto* ph = getPlayHead()) {
        auto position = ph->getPosition();
        if (position.hasValue() && position->getIsPlaying()) {
            if (auto ppqOpt = position->getPpqPosition()) {
                double ppq  = *ppqOpt;
                lfoAmpPhase   = std::fmod (ppq, ampRate)   / ampRate;
                lfoPitchPhase = std::fmod (ppq, pitchRate) / pitchRate;
                synced = true;
            }
        }
    }
    if (!synced) {
        const double beatsPerSecond = 120.0 / 60.0;
        double blockBeats = (buffer.getNumSamples() / getSampleRate()) * beatsPerSecond;
        lfoAmpPhase   = std::fmod (lfoAmpPhase   + blockBeats / ampRate,   1.0);
        lfoPitchPhase = std::fmod (lfoPitchPhase + blockBeats / pitchRate, 1.0);
    }
    float lfoAmpMod    = 1.0f - ampDepth   * (1.0f - (computeLFO (lfoAmpPhase,   ampWave)   + 1.0f) * 0.5f);
    float lfoPitchMult = (float) std::pow (2.0, computeLFO (lfoPitchPhase, pitchWave) * pitchDepth / 12.0);
    // Filters (applied per voice)
    FilterParams lpParams, hpParams;
    lpParams.enabled   = apvts.getRawParameterValue ("lp_enabled")->load() > 0.5f;
    lpParams.cutoff    = apvts.getRawParameterValue ("lp_cutoff")->load();
    lpParams.resonance = apvts.getRawParameterValue ("lp_resonance")->load();
    lpParams.slope     = (int) apvts.getRawParameterValue ("lp_slope")->load();
    hpParams.enabled   = apvts.getRawParameterValue ("hp_enabled")->load() > 0.5f;
    hpParams.cutoff    = std::min (apvts.getRawParameterValue ("hp_cutoff")->load(), lpParams.cutoff);
    hpParams.resonance = apvts.getRawParameterValue ("hp_resonance")->load();
    hpParams.slope     = (int) apvts.getRawParameterValue ("hp_slope")->load();
    // Voices update, and filters
    for (int i = 0; i < synthesiser.getNumVoices(); ++i) {
        if (auto* voice = dynamic_cast<SynthVoice*> (synthesiser.getVoice(i))) {
            bool isVoiceActive = monoMode ? (i == 0) : true;
            voice->setEnabled(isVoiceActive);
            voice->setMonoConfig(monoMode, (i == 0));
            voice->setADSRParameters (adsrParams);
            voice->setLFOModulation (lfoAmpMod, lfoPitchMult);
            voice->setFilterParams (lpParams, hpParams);
            float glideTime = monoMode
                ? apvts.getRawParameterValue("glide")->load()
                : 0.0f;
            voice->setGlideTime(glideTime, getSampleRate());
            for (int o = 0; o < 3; ++o)
                voice->setOscParams (o, oscParams[o]);
        }
    }
    // Audio rendering
    synthesiser.renderNextBlock (buffer, midiMessages, 0, buffer.getNumSamples());
    buffer.applyGain (masterVol);
}

bool AdelieAudioProcessor::hasEditor() const { return true; }

juce::AudioProcessorEditor* AdelieAudioProcessor::createEditor() {
    return new AdelieAudioProcessorEditor (*this);
}

void AdelieAudioProcessor::getStateInformation (juce::MemoryBlock& destData) {
    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml (state.createXml());
    copyXmlToBinary (*xml, destData);
}

void AdelieAudioProcessor::setStateInformation (const void* data, int sizeInBytes) {
    std::unique_ptr<juce::XmlElement> xml (getXmlFromBinary (data, sizeInBytes));
    if (xml != nullptr && xml->hasTagName (apvts.state.getType()))
        apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() {
    return new AdelieAudioProcessor();
}