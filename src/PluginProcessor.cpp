#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "dsp/Lfo.h"
#include <optional>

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
    synthesiser.setCurrentPlaybackSampleRate (sampleRate); // also prepares each voice
    effects.prepare (sampleRate, samplesPerBlock, getTotalNumOutputChannels());
    arpeggiator.prepare (sampleRate);
    for (auto& phase : lfoPhase)
        phase = 0.0;
    masterGain.reset (sampleRate, 0.02); // 20 ms
    masterGain.setCurrentAndTargetValue (params.masterVol->load());
    scope.setSampleRate (sampleRate);
}

void AdelieAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages) {
    juce::ScopedNoDenormals noDenormals;
    const int numSamples = buffer.getNumSamples();
    buffer.clear();
    keyboardState.processNextMidiBuffer (midiMessages, 0, numSamples, true);
    readHostTiming();
    arpeggiator.process (midiMessages, numSamples, readArpSettings()); // replaces the notes when on
    // the voices ramp the mod wheel and aftertouch from their previous value to the new one
    const float modWheelStart   = modWheel;
    const float aftertouchStart = aftertouch;
    scanMidiControllers (midiMessages);
    updateVoices (numSamples, modWheelStart, aftertouchStart);
    synthesiser.renderNextBlock (buffer, midiMessages, 0, numSamples);
    effects.process (buffer, readFxParams());
    masterGain.setTargetValue (params.masterVol->load());
    masterGain.applyGain (buffer, numSamples);
    scope.push (buffer);
}

FxParams AdelieAudioProcessor::readFxParams() const {
    const auto& f = params.fx;
    auto on = [] (const std::atomic<float>* v) { return v->load() > 0.5f; };
    FxParams p;
    p.distOn = on (f.distOn);   p.distDrive = f.distDrive->load();  p.distTone = f.distTone->load();
    p.distMix = f.distMix->load();
    p.chorusOn = on (f.chorusOn);   p.chorusRate = f.chorusRate->load();   p.chorusDepth = f.chorusDepth->load();
    p.chorusMix = f.chorusMix->load();
    p.phaserOn = on (f.phaserOn);   p.phaserRate = f.phaserRate->load();   p.phaserDepth = f.phaserDepth->load();
    p.phaserFeedback = f.phaserFeedback->load();   p.phaserMix = f.phaserMix->load();
    p.delayOn = on (f.delayOn);   p.delaySync = on (f.delaySync);   p.delayRate = (int) f.delayRate->load();
    p.delayTimeMs = f.delayTime->load();   p.delayFeedback = f.delayFeedback->load();
    p.delayPingPong = on (f.delayPingPong);   p.delayMix = f.delayMix->load();
    p.reverbOn = on (f.reverbOn);   p.reverbSize = f.reverbSize->load();   p.reverbDamping = f.reverbDamping->load();
    p.reverbWidth = f.reverbWidth->load();   p.reverbMix = f.reverbMix->load();
    p.eqOn = on (f.eqOn);   p.eqLowDb = f.eqLow->load();   p.eqMidDb = f.eqMid->load();
    p.eqMidFreq = f.eqMidFreq->load();   p.eqHighDb = f.eqHigh->load();
    p.compOn = on (f.compOn);   p.compThresholdDb = f.compThreshold->load();   p.compRatio = f.compRatio->load();
    p.compAttackMs = f.compAttack->load();   p.compReleaseMs = f.compRelease->load();
    p.compMakeupDb = f.compMakeup->load();
    p.bpm = lastBpm; // updated by readHostTiming() earlier in the block
    return p;
}

ArpSettings AdelieAudioProcessor::readArpSettings() const {
    const auto& a = params.arp;
    ArpSettings s;
    s.enabled = a.on->load() > 0.5f;
    s.mode    = (int) a.mode->load();
    s.octaves = (int) a.octaves->load();
    s.rate    = (int) a.rate->load();
    s.gate    = a.gate->load();
    s.latch   = a.latch->load() > 0.5f;
    s.bpm     = lastBpm;
    s.ppq     = hostPpq;
    return s;
}

// Tempo (last known, else 120 BPM) and, while the transport plays, the position in beats
void AdelieAudioProcessor::readHostTiming() {
    hostPpq.reset();
    if (auto* playHead = getPlayHead()) {
        const auto position = playHead->getPosition();
        if (position.hasValue()) {
            const auto bpm = position->getBpm();
            if (bpm.hasValue() && *bpm > 0.0)
                lastBpm = *bpm;
            const auto ppq = position->getPpqPosition();
            if (position->getIsPlaying() && ppq.hasValue())
                hostPpq = *ppq;
        }
    }
}

// Keeps the last mod wheel (CC 1) and channel pressure values of the block
void AdelieAudioProcessor::scanMidiControllers (const juce::MidiBuffer& midi) {
    for (const auto metadata : midi) {
        const auto message = metadata.getMessage();
        if (message.isControllerOfType (1))
            modWheel = (float) message.getControllerValue() / 127.0f;
        else if (message.isChannelPressure())
            aftertouch = (float) message.getChannelPressureValue() / 127.0f;
    }
}

// Reads the parameters and passes them to every voice, once per block
void AdelieAudioProcessor::updateVoices (int numSamples, float modWheelStart, float aftertouchStart) {
    // Amp and mod envelopes
    juce::ADSR::Parameters adsrParams;
    adsrParams.attack  = params.attack->load();
    adsrParams.decay   = params.decay->load();
    adsrParams.sustain = params.sustain->load();
    adsrParams.release = params.release->load();
    juce::ADSR::Parameters modEnvParams;
    modEnvParams.attack  = params.modEnvAttack->load();
    modEnvParams.decay   = params.modEnvDecay->load();
    modEnvParams.sustain = params.modEnvSustain->load();
    modEnvParams.release = params.modEnvRelease->load();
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
    // Modulation shared by all voices
    VoiceModulation modulation;
    modulation.blockSize       = numSamples;
    modulation.modWheelStart   = modWheelStart;
    modulation.modWheelEnd     = modWheel;
    modulation.aftertouchStart = aftertouchStart;
    modulation.aftertouchEnd   = aftertouch;
    modulation.velocityToAmp   = params.velocityToAmp->load();
    modulation.bendRange       = params.bendRange->load();
    modulation.lpKeytrack      = params.lowPass.keytrack->load();
    modulation.hpKeytrack      = params.highPass.keytrack->load();

    // LFOs. Synced: host tempo (last known, else 120 BPM), locked to the host position while it plays.
    // Free: rate in Hz. Retriggered LFOs keep their own phase in each voice.
    const auto& ppq = hostPpq; // read by readHostTiming() at the start of the block
    const double sr = getSampleRate() > 0.0 ? getSampleRate() : 44100.0;
    float lfoDepth[Params::numLfos] = {};
    for (int i = 0; i < Params::numLfos; ++i) {
        const auto& p = params.lfo[i];
        auto& lfo = modulation.lfo[i];
        lfo.shape     = (int) p.wave->load();
        lfo.retrigger = p.retrig->load() > 0.5f;
        lfoDepth[i]   = p.depth->load();
        const bool   synced     = p.sync->load() > 0.5f;
        const double rateBeats  = Lfo::rateInBeats ((int) p.rate->load());
        const double cyclesPerSecond = synced ? (lastBpm / 60.0) / rateBeats : (double) p.hz->load();
        lfo.cyclesPerSample = cyclesPerSecond / sr;
        if (synced && ppq.has_value())
            lfoPhase[i] = *ppq / rateBeats;
        lfo.blockStartPhase = lfoPhase[i];
        lfoPhase[i] += lfo.cyclesPerSample * numSamples;
    }

    // Slots. An LFO's depth scales the amounts of its slots.
    for (int s = 0; s < ModSlots::count; ++s) {
        const int source = ModSlots::table[s].source;
        float amount = params.slot[s].amount->load();
        if (source == ModSource::lfo1 || source == ModSource::lfo2)
            amount *= lfoDepth[source - ModSource::lfo1];
        modulation.routing.destination[s] = (int) params.slot[s].destination->load();
        modulation.routing.amount[s]      = amount;
    }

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
    // Voice management (enables the voices within the polyphony, releases all notes on a mode switch)
    VoiceSettings voiceSettings;
    voiceSettings.mono          = params.mono->load() > 0.5f;
    voiceSettings.polyphony     = (int) params.polyphony->load();
    voiceSettings.stealPolicy   = (int) params.voiceSteal->load();
    voiceSettings.notePriority  = (int) params.monoPriority->load();
    voiceSettings.monoRetrigger = params.monoRetrigger->load() > 0.5f;
    voiceSettings.glideMode     = (int) params.glideMode->load();
    synthesiser.setVoiceSettings (voiceSettings);
    // Glide happens only where AdelieSynth asks for it (see the glide mode)
    const float glideTime = params.glide->load();
    for (int i = 0; i < synthesiser.getNumVoices(); ++i) {
        if (auto* voice = dynamic_cast<SynthVoice*> (synthesiser.getVoice (i))) {
            voice->setADSRParameters (adsrParams);
            voice->setModEnvParameters (modEnvParams);
            voice->setModulation (modulation);
            voice->setFilterParams (lpParams, hpParams);
            voice->setGlideTime (glideTime);
            for (int o = 0; o < Params::numOscillators; ++o)
                voice->setOscParams (o, oscParams[o]);
        }
    }
}

juce::AudioProcessorEditor* AdelieAudioProcessor::createEditor() {
    Style::useAsDefaultFont(); // before any widget is built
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
    loadState (state, version);
    presetManager.stateRestored(); // the preset name comes with the state
}

void AdelieAudioProcessor::loadState (juce::ValueTree state, int fromVersion) {
    migrateState (state, fromVersion);
    apvts.replaceState (state);
}

// Brings a saved state up to the current layout before it is loaded.
void AdelieAudioProcessor::migrateState (juce::ValueTree& state, int fromVersion) {
    auto getValue = [&state] (const juce::String& id, float fallback) {
        const auto child = state.getChildWithProperty ("id", id);
        return child.isValid() ? (float) child.getProperty ("value", fallback) : fallback;
    };
    auto setValue = [&state] (const juce::String& id, float value) {
        auto child = state.getChildWithProperty ("id", id);
        if (!child.isValid()) {
            child = juce::ValueTree ("PARAM");
            child.setProperty ("id", id, nullptr);
            state.appendChild (child, nullptr);
        }
        child.setProperty ("value", value, nullptr);
    };

    // Conversions for specific versions, oldest first
    if (fromVersion < 4) {
        // The hard-wired amp and pitch LFOs become LFO 1 and 2, routed through their first slot.
        // Old depth defaults were 0. Pitch depth was in semitones (0..12): now a fraction of the
        // slot's 12-semitone range.
        const float ampDepth   = getValue (ParamIDs::lfo (0, ParamIDs::lfoDepth), 0.0f);
        const float pitchDepth = getValue (ParamIDs::lfo (1, ParamIDs::lfoDepth), 0.0f);
        setValue (ParamIDs::lfo (0, ParamIDs::lfoDepth), ampDepth);
        setValue (ParamIDs::lfo (1, ParamIDs::lfoDepth), juce::jlimit (0.0f, 1.0f, pitchDepth / 12.0f));
        const int ampSlot   = ModSlots::find (ModSource::lfo1, 0);
        const int pitchSlot = ModSlots::find (ModSource::lfo2, 0);
        setValue (ParamIDs::slotDest (ampSlot),     (float) ModDest::amp);
        setValue (ParamIDs::slotAmount (ampSlot),   1.0f);
        setValue (ParamIDs::slotDest (pitchSlot),   (float) ModDest::pitch);
        setValue (ParamIDs::slotAmount (pitchSlot), 1.0f);
        setValue (ParamIDs::lfo (0, ParamIDs::lfoSync), 1.0f); // old LFOs were always synced
        setValue (ParamIDs::lfo (1, ParamIDs::lfoSync), 1.0f);
    }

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
