#include "PluginProcessor.h"
#include "PluginEditor.h"

//==============================================================================
bool SynthVoice::canPlaySound (juce::SynthesiserSound* sound)
{
    if (!isEnabled) return false;
    return dynamic_cast<SynthSound*> (sound) != nullptr;
}

void SynthVoice::startNote(int midiNoteNumber, float velocity, juce::SynthesiserSound*, int)
{
    float targetPitch = (float)midiNoteNumber;

    if (isMonoMode)
    {
        // Mono legato: glide to new note without resetting smoothedPitch
        if (!heldNotes.empty())
        {
            // Keep current smoothedPitch value, just set new target
            smoothedPitch.setTargetValue(targetPitch);
        }
        else
        {
            // First mono note: initialize smoothedPitch
            smoothedPitch.setCurrentAndTargetValue(targetPitch);
            level = velocity * 0.15f;
            adsr.noteOn();
        }

        // Update legato stack
        heldNotes.erase(std::remove(heldNotes.begin(), heldNotes.end(), midiNoteNumber), heldNotes.end());
        heldNotes.push_back(midiNoteNumber);
    }
    else
    {
        // Poly: retrigger note normally
        smoothedPitch.setCurrentAndTargetValue(targetPitch);
        level = velocity * 0.15f;
        adsr.noteOn();
        heldNotes.push_back(midiNoteNumber);
    }
}

void SynthVoice::stopNote(float velocity, bool allowTailOff)
{
    if (isMonoMode)
    {
        // Remove current note from legato stack
        heldNotes.erase(std::remove(heldNotes.begin(), heldNotes.end(), getCurrentlyPlayingNote()), heldNotes.end());

        if (!heldNotes.empty())
        {
            // Glide to previous note instead of cutting
            int nextNote = heldNotes.back();
            smoothedPitch.setTargetValue((float)nextNote);
            return; 
        }
    }

    // Poly or last mono note: release normally
    heldNotes.clear();

    if (allowTailOff)
        adsr.noteOff();
    else
    {
        adsr.reset();
        clearCurrentNote();
    }
}

void SynthVoice::pitchWheelMoved (int) {}
void SynthVoice::controllerMoved (int, int) {}

void SynthVoice::setADSRParameters (const juce::ADSR::Parameters& params)
{
    adsr.setParameters (params);
}

void SynthVoice::setOscParams (int oscIndex, const OscParams& params)
{
    oscStates[oscIndex].params = params;
    computeAngleDeltas (oscIndex);
}

void SynthVoice::setLFOModulation (float ampMod, float pitchMult)
{
    lfoAmpMod    = ampMod;
    lfoPitchMult = pitchMult;
}

void SynthVoice::computeAngleDeltas (int oscIndex)
{
    auto& state  = oscStates[oscIndex];
    auto& params = state.params;

    if (! params.enabled) return;

    int n = juce::jlimit (1, maxUnisonVoices, params.numUnisonVoices);

    for (int v = 0; v < n; ++v)
    {
        double spacing = (n > 1) ? (double(v) / (n - 1) * 2.0 - 1.0) : 0.0;

        // On ne calcule plus freq ici ! On ne fait que le Pan
        float panPos = (float)spacing * params.spread;
        panPos = juce::jlimit (-1.0f, 1.0f, panPos);
        
        float angle = (panPos + 1.0f) * juce::MathConstants<float>::pi * 0.25f;
        state.panL[v] = std::cos(angle);
        state.panR[v] = std::sin(angle);
    }
}

float SynthVoice::generateSample (int waveType, double angle, juce::Random& rng)
{
    switch (waveType)
    {
        case 0: return (float) std::sin (angle);
        case 1:
        {
            double phase = angle / juce::MathConstants<double>::twoPi;
            return (float) (2.0 * (phase - std::floor (phase + 0.5)));
        }
        case 2: return (float) (2.0 / juce::MathConstants<double>::pi * std::asin (std::sin (angle)));
        case 3: return std::sin (angle) >= 0.0 ? 1.0f : -1.0f;
        case 4: return rng.nextFloat() * 2.0f - 1.0f;
        default: return (float) std::sin (angle);
    }
}

void SynthVoice::setGlideParams(bool mono, float gTime)
{
    isMonoMode = mono;
    double sr = getSampleRate();
    if (sr <= 0) sr = 44100.0;

    glideTime = std::max(0.001f, gTime);
    smoothedPitch.reset(sr, glideTime);
}

void SynthVoice::renderNextBlock(juce::AudioBuffer<float>& outputBuffer, int startSample, int numSamples)
{
    if (!adsr.isActive())
    {
        clearCurrentNote();
        return;
    }

    const double sr = getSampleRate();
    const int updateRate = 16; // control-rate block size
    int samplesRemaining = numSamples;

    while (samplesRemaining > 0)
    {
        int samplesThisBlock = std::min(samplesRemaining, updateRate);

        // --- CONTROL RATE CALCULATIONS (per block) ---
        float blockPitch = smoothedPitch.getNextValue(); // base pitch for this block

        // Precompute angleDeltas per oscillator/unison
        for (int o = 0; o < numOscillators; ++o)
        {
            auto& state = oscStates[o];
            if (!state.params.enabled) continue;

            int n = juce::jlimit(1, maxUnisonVoices, state.params.numUnisonVoices);

            for (int v = 0; v < n; ++v)
            {
                double spacing = (n > 1) ? (double(v) / (n - 1) * 2.0 - 1.0) : 0.0;
                double detune = std::pow(2.0, (spacing * state.params.detuneCents) / 1200.0);

                double baseFreq = juce::MidiMessage::getMidiNoteInHertz(blockPitch + state.params.pitchSemitones);
                state.angleDeltas[v] = (baseFreq * detune / sr) * juce::MathConstants<double>::twoPi * (double)lfoPitchMult;
            }
        }

        // --- AUDIO RATE LOOP (per sample) ---
        for (int s = 0; s < samplesThisBlock; ++s)
        {
            float currentPitch = smoothedPitch.getNextValue(); // sample-accurate pitch
            float currentAdsrGain = adsr.getNextSample();

            double pitchRatio = std::pow(2.0, (currentPitch - blockPitch) / 12.0);

            float leftSample = 0.0f;
            float rightSample = 0.0f;

            for (int o = 0; o < numOscillators; ++o)
            {
                auto& state = oscStates[o];
                if (!state.params.enabled) continue;

                int n = juce::jlimit(1, maxUnisonVoices, state.params.numUnisonVoices);
                float oscL = 0.0f;
                float oscR = 0.0f;

                for (int v = 0; v < n; ++v)
                {
                    // --- SAMPLE-ACCURATE GLIDE WITHOUT CLICK ---
                    state.angles[v] += state.angleDeltas[v] * pitchRatio;
                    if (state.angles[v] >= juce::MathConstants<double>::twoPi)
                        state.angles[v] -= juce::MathConstants<double>::twoPi;

                    float sample = generateSample(state.params.waveType, state.angles[v], noiseRandom);
                    oscL += sample * (float)state.panL[v];
                    oscR += sample * (float)state.panR[v];
                }

                float unisonGain = 1.0f / std::sqrt((float)n);
                leftSample  += oscL * unisonGain * state.params.volume;
                rightSample += oscR * unisonGain * state.params.volume;
            }

            // Apply ADSR and LFO amplitude
            float finalL = leftSample  * level * currentAdsrGain * lfoAmpMod;
            float finalR = rightSample * level * currentAdsrGain * lfoAmpMod;

            if (outputBuffer.getNumChannels() >= 2)
            {
                outputBuffer.addSample(0, startSample, finalL);
                outputBuffer.addSample(1, startSample, finalR);
            }
            else if (outputBuffer.getNumChannels() == 1)
            {
                outputBuffer.addSample(0, startSample, (finalL + finalR) * 0.5f);
            }

            ++startSample;
        }

        samplesRemaining -= samplesThisBlock;
    }
}

//==============================================================================
float AdelieAudioProcessor::computeLFO (double phase, int waveType)
{
    switch (waveType)
    {
        case 0: return (float) std::sin (phase * juce::MathConstants<double>::twoPi);
        case 1: return (float) (2.0 * phase - 1.0);
        case 2: return phase < 0.5 ? 1.0f : -1.0f;
        default: return (float) std::sin (phase * juce::MathConstants<double>::twoPi);
    }
}

//==============================================================================
juce::AudioProcessorValueTreeState::ParameterLayout AdelieAudioProcessor::createParameterLayout()
{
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
    for (int i = 1; i <= 3; ++i)
    {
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

    // Mono + glide
    params.push_back (std::make_unique<juce::AudioParameterBool> ("mono", "Mono Mode", false));
    params.push_back (std::make_unique<juce::AudioParameterFloat> ("glide", "Glide", 
        juce::NormalisableRange<float> (0.0f, 1.0f, 0.001f, 0.5f), 0.0f));

    // Master volume
    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        "master_vol", "Master Volume", juce::NormalisableRange<float> (0.0f, 1.0f, 0.001f), 0.8f));

    return { params.begin(), params.end() };
}

//==============================================================================
AdelieAudioProcessor::AdelieAudioProcessor()
     : AudioProcessor (BusesProperties()
                      .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
       apvts (*this, nullptr, "Parameters", createParameterLayout())
    {
        juce::Desktop::getInstance().setGlobalScaleFactor(1.0f);
        
        synthesiser.addSound (new SynthSound());

        // On ajoute un nombre fixe de voix (ex: 16) une fois pour toutes.
        for (int i = 0; i < 16; ++i)
            synthesiser.addVoice (new SynthVoice());
    }

AdelieAudioProcessor::~AdelieAudioProcessor() {}

const juce::String AdelieAudioProcessor::getName() const { return JucePlugin_Name; }

bool AdelieAudioProcessor::acceptsMidi() const
{
#if JucePlugin_WantsMidiInput
    return true;
#else
    return false;
#endif
}

bool AdelieAudioProcessor::producesMidi() const
{
#if JucePlugin_ProducesMidiOutput
    return true;
#else
    return false;
#endif
}

bool AdelieAudioProcessor::isMidiEffect() const
{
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

void AdelieAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    synthesiser.setCurrentPlaybackSampleRate (sampleRate);
    lfoAmpPhase   = 0.0;
    lfoPitchPhase = 0.0;

    juce::dsp::ProcessSpec spec;
    spec.sampleRate       = sampleRate;
    spec.maximumBlockSize = (juce::uint32) samplesPerBlock;
    spec.numChannels      = 2;

    lowPassFilter.prepare (spec);
    lowPassFilter.setType (juce::dsp::StateVariableTPTFilterType::lowpass);
    lowPassFilter.setResonance (0.7071f);
    lowPassFilter.reset();

    highPassFilter.prepare (spec);
    highPassFilter.setType (juce::dsp::StateVariableTPTFilterType::highpass);
    highPassFilter.setResonance (0.7071f);
    highPassFilter.reset();
}

void AdelieAudioProcessor::releaseResources() {}

bool AdelieAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    if (layouts.getMainOutputChannelSet() != juce::AudioChannelSet::mono()
     && layouts.getMainOutputChannelSet() != juce::AudioChannelSet::stereo())
        return false;
    return true;
}

void AdelieAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages)
{
    juce::ScopedNoDenormals noDenormals;
    
    // 1. Nettoyage impératif du buffer
    buffer.clear();

    // 2. Mise à jour de l'état du clavier
    keyboardState.processNextMidiBuffer (midiMessages, 0, buffer.getNumSamples(), true);

    // ==========================================
    // RÉCUPÉRATION DES PARAMÈTRES (APVTS)
    // ==========================================
    bool monoMode = apvts.getRawParameterValue ("mono")->load() > 0.5f;
    float glideVal = apvts.getRawParameterValue ("glide")->load();
    float masterVol = apvts.getRawParameterValue ("master_vol")->load();

    juce::ADSR::Parameters adsrParams;
    adsrParams.attack  = apvts.getRawParameterValue ("attack")->load();
    adsrParams.decay   = apvts.getRawParameterValue ("decay")->load();
    adsrParams.sustain = apvts.getRawParameterValue ("sustain")->load();
    adsrParams.release = apvts.getRawParameterValue ("release")->load();

    OscParams oscParams[3];
    for (int i = 0; i < 3; ++i)
    {
        juce::String id = "osc" + juce::String (i + 1) + "_";
        oscParams[i].enabled         = apvts.getRawParameterValue (id + "enabled")->load() > 0.5f;
        oscParams[i].waveType        = (int) apvts.getRawParameterValue (id + "wave")->load();
        oscParams[i].volume          = apvts.getRawParameterValue (id + "volume")->load();
        oscParams[i].pitchSemitones  = (int) apvts.getRawParameterValue (id + "pitch")->load();
        oscParams[i].detuneCents     = apvts.getRawParameterValue (id + "detune")->load();
        oscParams[i].numUnisonVoices = (int) apvts.getRawParameterValue (id + "voices")->load();
        oscParams[i].spread          = apvts.getRawParameterValue (id + "spread")->load();
    }

    // ==========================================
    // CALCUL DES LFO
    // ==========================================
    const double lfoRateValues[] = { 4.0, 2.0, 1.0, 0.5, 0.25 };
    float lfoAmpMod = 1.0f;
    float lfoPitchMult = 1.0f;

    if (auto* ph = getPlayHead())
    {
        auto position = ph->getPosition();
        if (position.hasValue() && position->getIsPlaying())
        {
            if (auto ppqOpt = position->getPpqPosition())
            {
                double ppq = *ppqOpt;
                
                // LFO Amp
                int ampWave = (int) apvts.getRawParameterValue ("lfoAmp_wave")->load();
                float ampDepth = apvts.getRawParameterValue ("lfoAmp_depth")->load();
                double ampRate = lfoRateValues[juce::jlimit(0, 4, (int)apvts.getRawParameterValue("lfoAmp_rate")->load())];
                lfoAmpPhase = std::fmod (ppq, ampRate) / ampRate;
                lfoAmpMod = 1.0f - ampDepth * (1.0f - (computeLFO (lfoAmpPhase, ampWave) + 1.0f) * 0.5f);

                // LFO Pitch
                int pitchWave = (int) apvts.getRawParameterValue ("lfoPitch_wave")->load();
                float pitchDepth = apvts.getRawParameterValue ("lfoPitch_depth")->load();
                double pitchRate = lfoRateValues[juce::jlimit(0, 4, (int)apvts.getRawParameterValue("lfoPitch_rate")->load())];
                lfoPitchPhase = std::fmod (ppq, pitchRate) / pitchRate;
                lfoPitchMult = (float) std::pow (2.0, computeLFO (lfoPitchPhase, pitchWave) * pitchDepth / 12.0);
            }
        }
    }

    // ==========================================
    // MISE À JOUR ET FILTRAGE DES VOIX
    // ==========================================
    for (int i = 0; i < synthesiser.getNumVoices(); ++i)
    {
        if (auto* voice = dynamic_cast<SynthVoice*> (synthesiser.getVoice(i)))
        {
            // CRUCIAL : On définit si la voix est utilisable par JUCE
            // En mode mono, seule la voix 0 est "Enabled"
            bool isVoiceActive = monoMode ? (i == 0) : true;
            voice->setEnabled(isVoiceActive);
            
            // On transmet les réglages à la voix
            voice->setMonoConfig(monoMode, (i == 0)); // Pour que startNote sache quoi faire
            voice->setADSRParameters (adsrParams);
            voice->setGlideParams (monoMode, glideVal);
            voice->setLFOModulation (lfoAmpMod, lfoPitchMult);

            for (int o = 0; o < 3; ++o)
                voice->setOscParams (o, oscParams[o]);
        }
    }

    // ==========================================
    // RENDU AUDIO
    // ==========================================
    synthesiser.renderNextBlock (buffer, midiMessages, 0, buffer.getNumSamples());

    // ==========================================
    // POST-PROCESSING (Filtres & Gain)
    // ==========================================
    float lpCutoff = apvts.getRawParameterValue ("lp_cutoff")->load();
    float hpCutoff = apvts.getRawParameterValue ("hp_cutoff")->load();
    hpCutoff = std::min (hpCutoff, lpCutoff); // Sécurité

    auto block = juce::dsp::AudioBlock<float> (buffer);
    auto context = juce::dsp::ProcessContextReplacing<float> (block);

    if (apvts.getRawParameterValue ("hp_enabled")->load() > 0.5f)
    {
        highPassFilter.setCutoffFrequency (hpCutoff);
        highPassFilter.process (context);
    }

    if (apvts.getRawParameterValue ("lp_enabled")->load() > 0.5f)
    {
        lowPassFilter.setCutoffFrequency (lpCutoff);
        lowPassFilter.process (context);
    }

    buffer.applyGain (masterVol);
}

bool AdelieAudioProcessor::hasEditor() const { return true; }

juce::AudioProcessorEditor* AdelieAudioProcessor::createEditor()
{
    return new AdelieAudioProcessorEditor (*this);
}

void AdelieAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml (state.createXml());
    copyXmlToBinary (*xml, destData);
}

void AdelieAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xml (getXmlFromBinary (data, sizeInBytes));
    if (xml != nullptr && xml->hasTagName (apvts.state.getType()))
        apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new AdelieAudioProcessor();
}