#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "dsp/Lfo.h"

AdelieAudioProcessor::AdelieAudioProcessor()
    : AudioProcessor (BusesProperties()
                      .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "Parameters", Params::createLayout()),
      params (apvts) {
    juce::Desktop::getInstance().setGlobalScaleFactor (1.0f);
    synthesiser.addSound (new SynthSound());
    for (int i = 0; i < numVoices; ++i)
        synthesiser.addVoice (new SynthVoice());
}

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

bool AdelieAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const {
    const auto out = layouts.getMainOutputChannelSet();
    return out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo();
}

void AdelieAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock) {
    juce::ignoreUnused (samplesPerBlock);
    synthesiser.setCurrentPlaybackSampleRate (sampleRate); // also prepares each voice
    lfoAmpPhase   = 0.0;
    lfoPitchPhase = 0.0;
    masterGain.reset (sampleRate, 0.02); // 20 ms
    masterGain.setCurrentAndTargetValue (params.masterVol->load());
}

void AdelieAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages) {
    juce::ScopedNoDenormals noDenormals;
    const int numSamples = buffer.getNumSamples();
    buffer.clear();
    keyboardState.processNextMidiBuffer (midiMessages, 0, numSamples, true);
    updateVoices (numSamples);
    synthesiser.renderNextBlock (buffer, midiMessages, 0, numSamples);
    masterGain.setTargetValue (params.masterVol->load());
    masterGain.applyGain (buffer, numSamples);
}

// Reads the parameters and passes them to every voice, once per block
void AdelieAudioProcessor::updateVoices (int numSamples) {
    const bool monoMode = params.mono->load() > 0.5f;
    // Amp envelope
    juce::ADSR::Parameters adsrParams;
    adsrParams.attack  = params.attack->load();
    adsrParams.decay   = params.decay->load();
    adsrParams.sustain = params.sustain->load();
    adsrParams.release = params.release->load();
    // Oscillators
    OscParams oscParams[Params::numOscillators];
    for (int i = 0; i < Params::numOscillators; ++i) {
        const auto& p = params.osc[i];
        oscParams[i].enabled         = p.enabled->load() > 0.5f;
        oscParams[i].waveType        = (int) p.wave->load();
        oscParams[i].volume          = p.volume->load();
        oscParams[i].pitchSemitones  = (int) p.pitch->load();
        oscParams[i].detuneCents     = p.detune->load();
        oscParams[i].numUnisonVoices = (int) p.voices->load();
        oscParams[i].spread          = p.spread->load();
        oscParams[i].octave          = (int) p.octave->load();
        oscParams[i].fineCents       = p.fine->load();
        oscParams[i].pulseWidth      = p.pulseWidth->load();
        oscParams[i].pan             = p.pan->load();
        oscParams[i].phaseMode       = (int) p.phase->load();
        if (p.sync != nullptr) { // osc 2 and 3
            oscParams[i].sync     = p.sync->load() > 0.5f;
            oscParams[i].fmAmount = p.fm->load();
            oscParams[i].ringMod  = p.ring->load() > 0.5f;
        }
    }
    // LFOs: synced to the host position while it plays, else free-running at 120 BPM
    const int    ampWave    = (int) params.lfoAmpWave->load();
    const float  ampDepth   = params.lfoAmpDepth->load();
    const double ampRate    = Lfo::rateInBeats ((int) params.lfoAmpRate->load());
    const int    pitchWave  = (int) params.lfoPitchWave->load();
    const float  pitchDepth = params.lfoPitchDepth->load();
    const double pitchRate  = Lfo::rateInBeats ((int) params.lfoPitchRate->load());
    bool synced = false;
    if (auto* playHead = getPlayHead()) {
        const auto position = playHead->getPosition();
        if (position.hasValue() && position->getIsPlaying()) {
            if (const auto ppq = position->getPpqPosition()) {
                lfoAmpPhase   = std::fmod (*ppq, ampRate)   / ampRate;
                lfoPitchPhase = std::fmod (*ppq, pitchRate) / pitchRate;
                synced = true;
            }
        }
    }
    if (!synced) {
        const double beatsPerSecond = 120.0 / 60.0;
        const double blockBeats = (numSamples / getSampleRate()) * beatsPerSecond;
        lfoAmpPhase   = std::fmod (lfoAmpPhase   + blockBeats / ampRate,   1.0);
        lfoPitchPhase = std::fmod (lfoPitchPhase + blockBeats / pitchRate, 1.0);
    }
    const float lfoAmpMod    = 1.0f - ampDepth * (1.0f - (Lfo::shape (lfoAmpPhase, ampWave) + 1.0f) * 0.5f);
    const float lfoPitchMult = (float) std::pow (2.0, Lfo::shape (lfoPitchPhase, pitchWave) * pitchDepth / 12.0);
    // Filters (applied per voice). The HP cutoff never goes above the LP cutoff.
    FilterParams lpParams, hpParams;
    lpParams.enabled   = params.lowPass.enabled->load() > 0.5f;
    lpParams.cutoff    = params.lowPass.cutoff->load();
    lpParams.resonance = params.lowPass.resonance->load();
    lpParams.slope     = (int) params.lowPass.slope->load();
    hpParams.enabled   = params.highPass.enabled->load() > 0.5f;
    hpParams.cutoff    = std::min (params.highPass.cutoff->load(), lpParams.cutoff);
    hpParams.resonance = params.highPass.resonance->load();
    hpParams.slope     = (int) params.highPass.slope->load();
    const float glideTime = monoMode ? params.glide->load() : 0.0f;
    for (int i = 0; i < synthesiser.getNumVoices(); ++i) {
        if (auto* voice = dynamic_cast<SynthVoice*> (synthesiser.getVoice (i))) {
            voice->setEnabled (monoMode ? (i == 0) : true); // mono uses voice 0 only (until phase 4)
            voice->setMonoMode (monoMode);
            voice->setADSRParameters (adsrParams);
            voice->setLFOModulation (lfoAmpMod, lfoPitchMult);
            voice->setFilterParams (lpParams, hpParams);
            voice->setGlideTime (glideTime);
            for (int o = 0; o < Params::numOscillators; ++o)
                voice->setOscParams (o, oscParams[o]);
        }
    }
}

juce::AudioProcessorEditor* AdelieAudioProcessor::createEditor() {
    return new AdelieAudioProcessorEditor (*this);
}

void AdelieAudioProcessor::getStateInformation (juce::MemoryBlock& destData) {
    auto state = apvts.copyState();
    state.setProperty (Params::stateVersionProperty, Params::currentStateVersion, nullptr);
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void AdelieAudioProcessor::setStateInformation (const void* data, int sizeInBytes) {
    std::unique_ptr<juce::XmlElement> xml (getXmlFromBinary (data, sizeInBytes));
    if (xml == nullptr || !xml->hasTagName (apvts.state.getType()))
        return;
    auto state = juce::ValueTree::fromXml (*xml);
    const int version = state.getProperty (Params::stateVersionProperty, 1); // no attribute = Adelie 1.0.0
    migrateState (state, version);
    apvts.replaceState (state);
}

// Brings a saved state up to the current layout before it is loaded.
void AdelieAudioProcessor::migrateState (juce::ValueTree& state, int fromVersion) {
    // Conversions for specific versions go here, oldest first, e.g.
    //   if (fromVersion < 3) { ...convert the old LFO depth values (phase 3)... }
    juce::ignoreUnused (fromVersion);

    // For every version: parameters missing from the state (added after it was saved) get their
    // default value. Otherwise the APVTS would keep whatever value the plugin currently has.
    for (auto* parameter : getParameters()) {
        auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (parameter);
        if (ranged == nullptr)
            continue;
        const auto id = ranged->getParameterID();
        if (state.getChildWithProperty ("id", id).isValid())
            continue;
        juce::ValueTree child ("PARAM");
        child.setProperty ("id", id, nullptr);
        child.setProperty ("value", ranged->convertFrom0to1 (ranged->getDefaultValue()), nullptr);
        state.appendChild (child, nullptr);
    }
    state.setProperty (Params::stateVersionProperty, Params::currentStateVersion, nullptr);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() {
    return new AdelieAudioProcessor();
}
