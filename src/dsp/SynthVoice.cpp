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
    for (auto& osc : oscillators)
        osc.prepare (newRate);
    lowPassFilter.prepare  (newRate, juce::dsp::StateVariableTPTFilterType::lowpass);
    highPassFilter.prepare (newRate, juce::dsp::StateVariableTPTFilterType::highpass);
    lfoAmp.reset (newRate, 0.005); // 5 ms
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

void SynthVoice::startNote (int midiNoteNumber, float velocity, juce::SynthesiserSound*, int) {
    const bool isLegato = isMonoMode && isVoiceActive() && adsr.isActive(); // mono, already playing
    targetNotePitch = (float) midiNoteNumber;
    if (!isLegato) {
        currentNotePitch = (float) midiNoteNumber; // no glide on the first note
        level = velocity * 0.15f;
        adsr.reset();
        for (auto& osc : oscillators)
            osc.startNote (noiseRandom);
        lowPassFilter.snapToTarget();
        highPassFilter.snapToTarget();
        lfoAmp.setCurrentAndTargetValue (lfoAmp.getTargetValue());
    }
    adsr.noteOn();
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

void SynthVoice::setADSRParameters (const juce::ADSR::Parameters& params) {
    adsr.setParameters (params);
}

void SynthVoice::setOscParams (int oscIndex, const OscParams& params) {
    oscillators[oscIndex].setParams (params);
}

void SynthVoice::setFilterParams (const FilterParams& lowPass, const FilterParams& highPass) {
    lowPassFilter.setParams (lowPass);
    highPassFilter.setParams (highPass);
}

void SynthVoice::setLFOModulation (float ampMod, float pitchMult) {
    lfoAmp.setTargetValue (ampMod);
    lfoPitchMult = pitchMult;
}

void SynthVoice::updateOscillatorPitch() {
    for (auto& osc : oscillators)
        if (osc.isEnabled())
            osc.updatePitch (currentNotePitch, lfoPitchMult);
}

void SynthVoice::renderNextBlock (juce::AudioBuffer<float>& outputBuffer, int startSample, int numSamples) {
    if (!adsr.isActive()) {
        clearCurrentNote();
        return;
    }
    const bool isStereo = outputBuffer.getNumChannels() >= 2;
    const bool gliding  = isMonoMode && glideActive;
    if (!gliding) {
        currentNotePitch = targetNotePitch;
        updateOscillatorPitch();
    }
    for (int s = 0; s < numSamples; ++s) {
        if (gliding) {
            currentNotePitch = targetNotePitch + glideCoeff * (currentNotePitch - targetNotePitch);
            if (std::abs (currentNotePitch - targetNotePitch) < 0.01f)
                currentNotePitch = targetNotePitch;
            updateOscillatorPitch();
        }
        if (s % filterUpdateInterval == 0) {
            highPassFilter.advance (filterUpdateInterval);
            lowPassFilter.advance  (filterUpdateInterval);
        }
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
        const float gain = level * adsr.getNextSample() * lfoAmp.getNextValue();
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
