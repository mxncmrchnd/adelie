#include "SynthVoice.h"
#include "Parameters.h"

namespace
{
    constexpr float maxDriftSemitones = 0.25f; // pitch wander at 100 %: ±25 cents
    constexpr float maxDriftOctaves   = 0.5f;  // cutoff wander at 100 %: ±1/2 octave
    constexpr float maxDriveDb        = 24.0f; // filter drive: input gain at 100 %
    constexpr float maxPostDriveGain  = 2.0f;  // filter drive: extra gain into the saturation after the filters
    constexpr float driveRefLevel     = 0.7f;  // peak of one oscillator at full volume (centre pan)

    // Soft clipper: tanh-like, reaches ±1 at ±3 with a zero slope, cheap (rational)
    inline float softClip (float x) {
        x = juce::jlimit (-3.0f, 3.0f, x);
        const float x2 = x * x;
        return x * (27.0f + x2) / (27.0f + 9.0f * x2);
    }
}

SynthVoice::SynthVoice() {
    oscillators[0].setIsModulator (true); // osc 1 drives sync, FM and ring mod of osc 2 and 3
    // every voice starts its drift at different values
    for (int i = 0; i < numDrifts; ++i)
        driftValue[i] = driftTarget[i] = noiseRandom.nextFloat() * 2.0f - 1.0f;
}

void SynthVoice::updateDrift() {
    if (--driftTicksLeft <= 0) {
        for (auto& target : driftTarget)
            target = noiseRandom.nextFloat() * 2.0f - 1.0f;
        const double seconds = 0.15 + 0.45 * noiseRandom.nextDouble();
        driftTicksLeft = juce::jmax (1, (int) (seconds * getSampleRate() / controlInterval));
    }
    for (int i = 0; i < numDrifts; ++i)
        driftValue[i] = driftTarget[i] + driftCoeff * (driftValue[i] - driftTarget[i]);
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
    declickCoeff = (float) std::exp (-1.0 / (0.003 * newRate)); // 3 ms time constant
    driftCoeff   = (float) std::exp (-(double) controlInterval / (0.25 * newRate)); // 0.25 s glide to each target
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

// A new note, from silence or from a cut note (always restarts the envelopes from zero)
void SynthVoice::startNote (int midiNoteNumber, float velocity, juce::SynthesiserSound*, int pitchWheelPosition) {
    targetNotePitch  = (float) midiNoteNumber;
    currentNotePitch = glideStartPitch >= 0.0f ? glideStartPitch : targetNotePitch;
    glideStartPitch  = -1.0f;
    bend = bendFromWheel (pitchWheelPosition);
    noteVelocity = velocity;
    adsr.reset();
    modEnv.reset();
    modEnvValue = 0.0f;
    restartNoteModulation();
    // modulation is computed at the first sample, then oscillators, filters and amp snap to it
    samplesToTick = 0;
    noteStartPending = true;
    adsr.noteOn();
    modEnv.noteOn();
}

void SynthVoice::changeNote (int midiNoteNumber, float velocity, bool retrigger) {
    targetNotePitch = (float) midiNoteNumber; // glides there if a glide time is set
    if (!retrigger)
        return;
    noteVelocity = velocity;
    restartNoteModulation();
    adsr.noteOn();   // juce::ADSR restarts the attack from the current level: no click
    modEnv.noteOn();
}

void SynthVoice::restartNoteModulation() {
    for (auto& phase : retrigPhase)
        phase = 0.0;
    retrigSeed = noiseRandom.nextInt (1 << 20);
}

void SynthVoice::stopNote (float, bool allowTailOff) {
    if (allowTailOff) {
        adsr.noteOff();
        modEnv.noteOff();
        return;
    }
    // Cut (voice stolen or all notes off): fade out the jump instead of clicking
    declickL += lastOutL;
    declickR += lastOutR;
    lastOutL = lastOutR = 0.0f;
    lastGain = 0.0f;
    adsr.reset();
    modEnv.reset();
    clearCurrentNote();
}

void SynthVoice::renderDeclick (juce::AudioBuffer<float>& outputBuffer, int startSample, int numSamples) {
    if (declickL == 0.0f && declickR == 0.0f)
        return;
    const bool isStereo = outputBuffer.getNumChannels() >= 2;
    for (int s = 0; s < numSamples; ++s) {
        if (isStereo) {
            outputBuffer.addSample (0, startSample + s, declickL);
            outputBuffer.addSample (1, startSample + s, declickR);
        } else {
            outputBuffer.addSample (0, startSample + s, (declickL + declickR) * 0.5f);
        }
        declickL *= declickCoeff;
        declickR *= declickCoeff;
    }
    if (std::abs (declickL) < 1.0e-6f) declickL = 0.0f;
    if (std::abs (declickR) < 1.0e-6f) declickR = 0.0f;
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

    updateDrift();
    const float pitchDrift  = mod.drift * maxDriftSemitones;
    const float cutoffDrift = mod.drift * maxDriftOctaves * driftValue[numOscillators];

    // Pitch: global modulation and bend, plus each oscillator's own (and its drift)
    const float commonPitch = ModDest::pitchSemitones * dest[ModDest::pitch] + bend * mod.bendRange;
    for (int o = 0; o < numOscillators; ++o) {
        oscPitchOffset[o] = commonPitch + ModDest::pitchSemitones * dest[ModDest::osc1Pitch + o]
                          + pitchDrift * driftValue[o];
        oscillators[o].setModulation (dest[ModDest::osc1Volume + o],
                                      dest[ModDest::osc1PulseWidth + o] * ModDest::pulseWidthRange,
                                      o > 0 ? dest[ModDest::fm] : 0.0f,
                                      dest[ModDest::pan]);
    }
    updateOscillatorPitch();

    // Filters: cutoff modulation in octaves, plus key tracking around middle C, plus drift
    const float keyOctaves = (currentNotePitch - 60.0f) / 12.0f;
    const float hpMultiplier = std::exp2 (ModDest::cutoffOctaves * dest[ModDest::hpCutoff] + mod.hpKeytrack * keyOctaves
                                          + cutoffDrift);
    const float lpMultiplier = std::exp2 (ModDest::cutoffOctaves * dest[ModDest::lpCutoff] + mod.lpKeytrack * keyOctaves
                                          + cutoffDrift);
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
        if (getCurrentlyPlayingSound() != nullptr)
            clearCurrentNote();
        lastGain = 0.0f;
        renderDeclick (outputBuffer, startSample, numSamples); // tail of a cut note, if any
        return;
    }
    const bool  isStereo    = outputBuffer.getNumChannels() >= 2;
    const int   blockOffset = startSample;
    const float va          = modulation.velocityToAmp;
    const float level       = Params::voiceLevel * (1.0f - va + va * noteVelocity);
    // Filter drive: a saturation before the filters (up to +24 dB into the clipper) and a gentler one
    // after them (drives resonance peaks). Each is normalised so one full-volume oscillator keeps its peak
    // level: the knob changes the tone, not the loudness. Fades in from clean over the first 10 %.
    const float drive     = modulation.filterDrive;
    const float driveMix  = juce::jmin (1.0f, drive * 10.0f);
    const float preGain   = juce::Decibels::decibelsToGain (drive * maxDriveDb);
    const float preNorm   = driveRefLevel / softClip (driveRefLevel * preGain);
    const float postGain  = 1.0f + drive * maxPostDriveGain;
    const float postNorm  = driveRefLevel / softClip (driveRefLevel * postGain);
    auto saturate = [driveMix] (float x, float gain, float norm) {
        return x + driveMix * (softClip (x * gain) * norm - x);
    };
    if (!glideActive)
        currentNotePitch = targetNotePitch;

    for (int s = 0; s < numSamples; ++s) {
        // glide: exponential approach to the target (a glide start was set, or a mono note change)
        const bool gliding = currentNotePitch != targetNotePitch;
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
        if (driveMix > 0.0f) {
            left  = saturate (left,  preGain, preNorm);
            right = saturate (right, preGain, preNorm);
        }
        // filters before the amp envelope, like a VCF -> VCA chain
        if (highPassFilter.isEnabled()) {
            left  = highPassFilter.processSample (0, left);
            right = highPassFilter.processSample (1, right);
        }
        if (lowPassFilter.isEnabled()) {
            left  = lowPassFilter.processSample (0, left);
            right = lowPassFilter.processSample (1, right);
        }
        if (driveMix > 0.0f) {
            left  = saturate (left,  postGain, postNorm);
            right = saturate (right, postGain, postNorm);
        }
        const float gain = level * adsr.getNextSample() * ampMod.getNextValue();
        lastGain = gain;
        lastOutL = left  * gain;
        lastOutR = right * gain;
        const float outL = lastOutL + declickL;
        const float outR = lastOutR + declickR;
        declickL *= declickCoeff;
        declickR *= declickCoeff;
        if (isStereo) {
            outputBuffer.addSample (0, startSample, outL);
            outputBuffer.addSample (1, startSample, outR);
        } else {
            outputBuffer.addSample (0, startSample, (outL + outR) * 0.5f);
        }
        ++startSample;
        if (!adsr.isActive()) {
            clearCurrentNote();
            lastGain = 0.0f;
            lastOutL = lastOutR = 0.0f;
            renderDeclick (outputBuffer, startSample, numSamples - s - 1);
            break;
        }
    }
    if (std::abs (declickL) < 1.0e-6f) declickL = 0.0f;
    if (std::abs (declickR) < 1.0e-6f) declickR = 0.0f;
    highPassFilter.snapToZero();
    lowPassFilter.snapToZero();
}
