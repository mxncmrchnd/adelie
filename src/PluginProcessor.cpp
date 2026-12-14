#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "dsp/Lfo.h"
#include <optional>

namespace
{
    const juce::Identifier editorWidthProperty { "editorWidth" }; // in the saved state, not a parameter

    // Output soft clipper: untouched up to -3 dBFS, then a tanh knee that never exceeds 0 dBFS
    void softClip (juce::AudioBuffer<float>& buffer) {
        constexpr float threshold = 0.7079f; // -3 dBFS
        constexpr float headroom  = 1.0f - threshold;
        for (int ch = 0; ch < buffer.getNumChannels(); ++ch) {
            auto* data = buffer.getWritePointer (ch);
            for (int s = 0; s < buffer.getNumSamples(); ++s) {
                const float x = data[s];
                const float magnitude = std::abs (x);
                if (magnitude > threshold)
                    data[s] = std::copysign (threshold + headroom * std::tanh ((magnitude - threshold) / headroom), x);
            }
        }
    }
}

AdelieAudioProcessor::AdelieAudioProcessor()
    : AudioProcessor (BusesProperties()
                      .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "Parameters", Params::createLayout()),
      params (apvts) {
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
    // Oversamplers for 2x and 4x (polyphase IIR: low latency). Blocks are rendered in chunks of at most
    // samplesPerBlock, the size they are prepared for.
    maxChunkSize = juce::jmax (1, samplesPerBlock);
    const auto numChannels = (size_t) juce::jmax (1, getTotalNumOutputChannels());
    for (size_t i = 0; i < oversamplers.size(); ++i) {
        oversamplers[i] = std::make_unique<juce::dsp::Oversampling<float>> (
            numChannels, i + 1, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, false);
        oversamplers[i]->initProcessing ((size_t) maxChunkSize);
    }
    oversampledMidi.ensureSize (4096);
    oversamplingFactor = readOversamplingFactor();
    updateLatency();
    synthesiser.setCurrentPlaybackSampleRate (sampleRate * oversamplingFactor); // also prepares each voice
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

    // Oversampling change: the synth runs at the new rate (this cuts the notes that sound)
    const int factor = readOversamplingFactor();
    if (factor != oversamplingFactor) {
        oversamplingFactor = factor;
        synthesiser.setCurrentPlaybackSampleRate (getSampleRate() * factor);
        for (auto& oversampler : oversamplers)
            if (oversampler != nullptr)
                oversampler->reset();
        updateLatency();
    }

    // The synth, in chunks no longer than the prepared block size (one chunk for most hosts)
    const double beatsPerSample = lastBpm / 60.0 / getSampleRate();
    for (int start = 0; start < numSamples; start += maxChunkSize) {
        const int length = juce::jmin (maxChunkSize, numSamples - start);
        auto ramp = [numSamples] (float from, float to, int position) {
            return from + (to - from) * (float) position / (float) numSamples;
        };
        Chunk chunk;
        chunk.numSamples      = length;
        chunk.modWheelStart   = ramp (modWheelStart, modWheel, start);
        chunk.modWheelEnd     = ramp (modWheelStart, modWheel, start + length);
        chunk.aftertouchStart = ramp (aftertouchStart, aftertouch, start);
        chunk.aftertouchEnd   = ramp (aftertouchStart, aftertouch, start + length);
        if (hostPpq.has_value())
            chunk.ppq = *hostPpq + start * beatsPerSample;
        updateVoices (chunk);
        renderSynth (buffer, midiMessages, start, length);
    }
    effects.process (buffer, readFxParams());
    masterGain.setTargetValue (params.masterVol->load());
    masterGain.applyGain (buffer, numSamples);
    if (params.outputClip->load() > 0.5f)
        softClip (buffer);
    scope.push (buffer);
}

int AdelieAudioProcessor::readOversamplingFactor() const {
    return 1 << juce::jlimit (0, 2, (int) params.oversampling->load()); // Off, 2x, 4x
}

// The oversampling filters delay the output by a few samples: the host compensates for it
void AdelieAudioProcessor::updateLatency() {
    int latency = 0;
    if (oversamplingFactor > 1)
        if (auto* oversampler = oversamplers[oversamplingFactor == 2 ? 0 : 1].get())
            latency = juce::roundToInt (oversampler->getLatencyInSamples());
    if (latency != getLatencySamples())
        setLatencySamples (latency);
}

// Renders the synth into [start, start + length) of the buffer (silent there), with the MIDI of that range.
// Oversampled: the voices render into the oversampler's buffer at the higher rate, which is then
// filtered and brought back down into the buffer.
void AdelieAudioProcessor::renderSynth (juce::AudioBuffer<float>& buffer, const juce::MidiBuffer& midi,
                                        int start, int length) {
    auto* oversamplerPtr = oversamplingFactor == 1 ? nullptr : oversamplers[oversamplingFactor == 2 ? 0 : 1].get();
    if (oversamplerPtr == nullptr) {
        synthesiser.renderNextBlock (buffer, midi, start, length);
        return;
    }
    auto& oversampler = *oversamplerPtr;
    auto block = juce::dsp::AudioBlock<float> (buffer).getSubBlock ((size_t) start, (size_t) length);
    auto upBlock = oversampler.processSamplesUp (block); // silent input: an empty block at the higher rate
    std::array<float*, 2> channels {};
    const int numChannels = juce::jmin ((int) channels.size(), (int) upBlock.getNumChannels());
    for (int ch = 0; ch < numChannels; ++ch)
        channels[(size_t) ch] = upBlock.getChannelPointer ((size_t) ch);
    juce::AudioBuffer<float> upBuffer (channels.data(), numChannels, (int) upBlock.getNumSamples()); // no copy
    upBuffer.clear();
    oversampledMidi.clear();
    for (const auto metadata : midi)
        if (metadata.samplePosition >= start && metadata.samplePosition < start + length)
            oversampledMidi.addEvent (metadata.getMessage(), (metadata.samplePosition - start) * oversamplingFactor);
    synthesiser.renderNextBlock (upBuffer, oversampledMidi, 0, upBuffer.getNumSamples());
    oversampler.processSamplesDown (block);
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

// Reads the parameters and passes them to every voice, once per chunk (usually the whole block)
void AdelieAudioProcessor::updateVoices (const Chunk& chunk) {
    // the voices count in samples at the synth's (possibly oversampled) rate
    const int    numSamples = chunk.numSamples * oversamplingFactor;
    const double sr = (getSampleRate() > 0.0 ? getSampleRate() : 44100.0) * oversamplingFactor;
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
    modulation.modWheelStart   = chunk.modWheelStart;
    modulation.modWheelEnd     = chunk.modWheelEnd;
    modulation.aftertouchStart = chunk.aftertouchStart;
    modulation.aftertouchEnd   = chunk.aftertouchEnd;
    modulation.velocityToAmp   = params.velocityToAmp->load();
    modulation.bendRange       = params.bendRange->load();
    modulation.lpKeytrack      = params.lowPass.keytrack->load();
    modulation.hpKeytrack      = params.highPass.keytrack->load();
    modulation.filterDrive     = params.filterDrive->load();
    modulation.drift           = params.drift->load();

    // LFOs. Synced: host tempo (last known, else 120 BPM), locked to the host position while it plays.
    // Free: rate in Hz. Retriggered LFOs keep their own phase in each voice.
    const auto& ppq = chunk.ppq; // host position at the start of the chunk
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
    state.setProperty (editorWidthProperty, editorWidth.load(), nullptr);
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void AdelieAudioProcessor::setStateInformation (const void* data, int sizeInBytes) {
    std::unique_ptr<juce::XmlElement> xml (getXmlFromBinary (data, sizeInBytes));
    if (xml == nullptr || !xml->hasTagName (apvts.state.getType()))
        return;
    auto state = juce::ValueTree::fromXml (*xml);
    const int version = state.getProperty (Params::stateVersionProperty, 1); // no attribute = Adelie 1.0.0
    // window size: kept out of the parameter state (presets don't carry it)
    if (state.hasProperty (editorWidthProperty))
        editorWidth = (int) state.getProperty (editorWidthProperty);
    state.removeProperty (editorWidthProperty, nullptr);
    // Projects saved before version 5 had quieter voices: lower their master volume by the same ratio
    // so they sound as they did. Projects only, not presets (a preset keeps the current master volume).
    if (version < 5) {
        auto volume = state.getChildWithProperty ("id", ParamIDs::masterVol);
        if (volume.isValid()) {
            const float old = (float) volume.getProperty ("value", 0.8f);
            volume.setProperty ("value", old * Params::oldVoiceLevel / Params::voiceLevel, nullptr);
        }
    }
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
