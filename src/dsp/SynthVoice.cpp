#include "SynthVoice.h"
#include <algorithm>

SynthVoice::SynthVoice() {
    heldNotes.reserve (128); // no allocation on the audio thread while notes are held
    oscillators[0].setIsModulator (true); // osc 1 drives sync, FM and ring mod of osc 2 and 3
}

bool SynthVoice::canPlaySound (juce::SynthesiserSound* sound) {
    if (!isEnabled) return false;
    return dynamic_cast<SynthSound*> (sound) != nullptr;
}

void SynthVoice::setCurrentPlaybackSampleRate (double newRate) {
    juce::SynthesiserVoice::setCurrentPlaybackSampleRate (newRate);
    if (newRate <= 0.0) return;
    adsr.setSampleRate (newRate); // without this, juce::ADSR assumes 44.1 kHz
    modEnv.setSampleRate (newRate);
    for (auto& osc : oscillators)
        osc.prepare (newRate);
    lowPassFilter.prepare  (newRate, juce::dsp::StateVariableTPTFilterType::lowpass);
    highPassFilter.prepare (newRate, juce::dsp::StateVariableTPTFilterType::highpass);
    ampMod.reset (newRate, 0.005); // 5 ms
    setGlideTime (glideSeconds);
}

void SynthVoice::setGlideTime (float seconds) {
    glideSeconds = seconds;
    const double sr = getSampleRate();
    glideActive = seconds > 0.001f;
    if (glideActive && sr > 0.0)
        glideCoeff = (float) std::exp (-10.0 / (seconds * sr));
    else
        glideCoeff = 0.0f;
}

float SynthVoice::bendFromWheel (int wheelValue) {
    // 14-bit wheel, 8192 = centre
    return juce::jlimit (-1.0f, 1.0f, (float) (wheelValue - 8192) / 8191.0f);
}

void SynthVoice::pitchWheelMoved (int newPitchWheelValue) {
    bend = bendFromWheel (newPitchWheelValue);
}

void SynthVoice::startNote (int midiNoteNumber, float velocity, juce::SynthesiserSound*, int pitchWheelPosition) {
    const bool isLegato = isMonoMode && isVoiceActive() && adsr.isActive(); // mono, already playing
    targetNotePitch = (float) midiNoteNumber;
    bend = bendFromWheel (pitchWheelPosition);
    if (!isLegato) {
        currentNotePitch = (float) midiNoteNumber; // no glide on the first note
        noteVelocity = velocity;
        adsr.reset();
        modEnv.reset();
        modEnvValue = 0.0f;
        for (auto& phase : retrigPhase)
            phase = 0.0;
        retrigSeed = noiseRandom.nextInt (1 << 20);
        // modulation is computed at the first sample, then oscillators, filters and amp snap to it
        samplesToTick = 0;
        noteStartPending = true;
    }
    adsr.noteOn();
    modEnv.noteOn();
    if (isMonoMode)
        heldNotes.erase (std::remove (heldNotes.begin(), heldNotes.end(), midiNoteNumber), heldNotes.end());
    heldNotes.push_back (midiNoteNumber);
}

void SynthVoice::stopNote (float, bool allowTailOff) {
    if (isMonoMode) {
        heldNotes.erase (std::remove (heldNotes.begin(), heldNotes.end(), getCurrentlyPlayingNote()), heldNotes.end());
        if (!heldNotes.empty()) {
            targetNotePitch = (float) heldNotes.back(); // return to the previous held note
            return;
        }
        adsr.noteOff();
        modEnv.noteOff();
        return;
    }
    heldNotes.clear();
    if (allowTailOff) {
        adsr.noteOff();
        modEnv.noteOff();
    } else {
        adsr.reset();
        modEnv.reset();
        clearCurrentNote();
    }
}

void SynthVoice::setADSRParameters (const juce::ADSR::Parameters& params) {
    adsr.setParameters (params);
}

void SynthVoice::setModEnvParameters (const juce::ADSR::Parameters& params) {
    modEnv.setParameters (params);
}

void SynthVoice::setOscParams (int oscIndex, const OscParams& params) {
    oscillators[oscIndex].setParams (params);
}

void SynthVoice::setFilterParams (const FilterParams& lowPass, const FilterParams& highPass) {
    lowPassFilter.setParams (lowPass);
    highPassFilter.setParams (highPass);
}

void SynthVoice::updateOscillatorPitch() {
    for (int o = 0; o < numOscillators; ++o)
        if (oscillators[o].isEnabled())
            oscillators[o].updatePitch (currentNotePitch + oscPitchOffset[o]);
}

// One control tick: reads the sources, runs the matrix and applies the result.
// bufferIndex: position in the processor's block (for the shared LFO phase and the MIDI ramps).
void SynthVoice::updateModulation (int bufferIndex) {
    const auto& mod = modulation;
    const float blockPos = juce::jlimit (0.0f, 1.0f, (float) bufferIndex / (float) juce::jmax (1, mod.blockSize));

    float sources[ModSource::count] = {};
    sources[ModSource::modEnv] = modEnvValue;
    for (int i = 0; i < 2; ++i) {
        const auto& lfo = mod.lfo[i];
        const double phase = lfo.retrigger ? retrigPhase[i]
                                           : lfo.blockStartPhase + lfo.cyclesPerSample * bufferIndex;
        const int seed = lfo.retrigger ? retrigSeed * 2 + i : i;
        sources[ModSource::lfo1 + i] = Lfo::value (lfo.shape, phase, seed);
    }
    sources[ModSource::velocity]   = noteVelocity;
    sources[ModSource::modWheel]   = mod.modWheelStart   + (mod.modWheelEnd   - mod.modWheelStart)   * blockPos;
    sources[ModSource::aftertouch] = mod.aftertouchStart + (mod.aftertouchEnd - mod.aftertouchStart) * blockPos;

    ModValues values;
    ModMatrix::compute (mod.routing, sources, values);
    const float* dest = values.dest;

    // Pitch: global modulation and bend, plus each oscillator's own
    const float commonPitch = ModDest::pitchSemitones * dest[ModDest::pitch] + bend * mod.bendRange;
    for (int o = 0; o < numOscillators; ++o) {
        oscPitchOffset[o] = commonPitch + ModDest::pitchSemitones * dest[ModDest::osc1Pitch + o];
        oscillators[o].setModulation (dest[ModDest::osc1Volume + o],
                                      dest[ModDest::osc1PulseWidth + o] * ModDest::pulseWidthRange,
                                      o > 0 ? dest[ModDest::fm] : 0.0f,
                                      dest[ModDest::pan]);
    }
    updateOscillatorPitch();

    // Filters: cutoff modulation in octaves, plus key tracking around middle C
    const float keyOctaves = (currentNotePitch - 60.0f) / 12.0f;
    const float hpMultiplier = std::exp2 (ModDest::cutoffOctaves * dest[ModDest::hpCutoff] + mod.hpKeytrack * keyOctaves);
    const float lpMultiplier = std::exp2 (ModDest::cutoffOctaves * dest[ModDest::lpCutoff] + mod.lpKeytrack * keyOctaves);
    highPassFilter.advance (controlInterval, hpMultiplier, 0.0f);
    lowPassFilter.advance  (controlInterval, lpMultiplier, dest[ModDest::lpResonance]);

    ampMod.setTargetValue (values.ampMultiplier);

    if (noteStartPending) {
        noteStartPending = false;
        for (auto& osc : oscillators)
            osc.startNote (noiseRandom);
        lowPassFilter.snapToTarget();
        highPassFilter.snapToTarget();
        ampMod.setCurrentAndTargetValue (values.ampMultiplier);
    }
}

void SynthVoice::renderNextBlock (juce::AudioBuffer<float>& outputBuffer, int startSample, int numSamples) {
    if (!adsr.isActive()) {
        clearCurrentNote();
        return;
    }
    const bool  isStereo    = outputBuffer.getNumChannels() >= 2;
    const bool  gliding     = isMonoMode && glideActive;
    const int   blockOffset = startSample;
    const float va          = modulation.velocityToAmp;
    const float level       = 0.15f * (1.0f - va + va * noteVelocity);
    if (!gliding)
        currentNotePitch = targetNotePitch;

    for (int s = 0; s < numSamples; ++s) {
        if (gliding) {
            currentNotePitch = targetNotePitch + glideCoeff * (currentNotePitch - targetNotePitch);
            if (std::abs (currentNotePitch - targetNotePitch) < 0.01f)
                currentNotePitch = targetNotePitch;
            updateOscillatorPitch();
        }
        if (samplesToTick <= 0) {
            updateModulation (blockOffset + s);
            samplesToTick = controlInterval;
        }
        --samplesToTick;
        modEnvValue = modEnv.getNextSample();
        for (int i = 0; i < 2; ++i)
            retrigPhase[i] += modulation.lfo[i].cyclesPerSample;

        float left = 0.0f, right = 0.0f;
        // osc 1 first: its signal modulates osc 2 and 3 (no modulation at all while osc 1 is off)
        ModSignal osc1Signal;
        if (oscillators[0].isEnabled())
            osc1Signal = oscillators[0].renderSample (left, right, noiseRandom, osc1Signal);
        for (int o = 1; o < numOscillators; ++o)
            if (oscillators[o].isEnabled())
                oscillators[o].renderSample (left, right, noiseRandom, osc1Signal);
        // filters before the amp envelope, like a VCF -> VCA chain
        if (highPassFilter.isEnabled()) {
            left  = highPassFilter.processSample (0, left);
            right = highPassFilter.processSample (1, right);
        }
        if (lowPassFilter.isEnabled()) {
            left  = lowPassFilter.processSample (0, left);
            right = lowPassFilter.processSample (1, right);
        }
        const float gain = level * adsr.getNextSample() * ampMod.getNextValue();
        if (isStereo) {
            outputBuffer.addSample (0, startSample, left  * gain);
            outputBuffer.addSample (1, startSample, right * gain);
        } else {
            outputBuffer.addSample (0, startSample, (left + right) * 0.5f * gain);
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
