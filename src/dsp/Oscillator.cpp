#include "Oscillator.h"

void Oscillator::prepare (double newSampleRate) {
    sampleRate = newSampleRate;
    volume.reset (newSampleRate, 0.02); // 20 ms volume smoothing
    volume.setCurrentAndTargetValue (params.volume);
    updateUnison();
}

void Oscillator::setParams (const OscParams& newParams) {
    const bool unisonChanged = newParams.numUnisonVoices != params.numUnisonVoices
                            || newParams.detuneCents     != params.detuneCents
                            || newParams.spread          != params.spread;
    params = newParams;
    volume.setTargetValue (params.volume);
    if (unisonChanged)
        updateUnison();
}

void Oscillator::updateUnison() {
    numVoices  = juce::jlimit (1, maxUnisonVoices, params.numUnisonVoices);
    unisonGain = 1.0f / std::sqrt ((float) numVoices);
    for (int v = 0; v < numVoices; ++v) {
        // voices spaced evenly from -1 to +1
        const double spacing = (numVoices > 1) ? ((double) v / (numVoices - 1) * 2.0 - 1.0) : 0.0;
        detuneRatios[v] = std::pow (2.0, (spacing * params.detuneCents) / 1200.0);
        // equal-power pan
        const float panPos   = juce::jlimit (-1.0f, 1.0f, (float) spacing * params.spread);
        const float panAngle = (panPos + 1.0f) * juce::MathConstants<float>::pi * 0.25f;
        panL[v] = std::cos (panAngle);
        panR[v] = std::sin (panAngle);
    }
}

void Oscillator::startNote() {
    volume.setCurrentAndTargetValue (params.volume);
}

void Oscillator::updatePitch (float midiNote, float pitchMultiplier) {
    const double noteHz = 440.0 * std::pow (2.0, ((double) midiNote + params.pitchSemitones - 69.0) / 12.0);
    const double baseDelta = noteHz * pitchMultiplier / sampleRate;
    for (int v = 0; v < numVoices; ++v)
        phaseDeltas[v] = baseDelta * detuneRatios[v];
}

void Oscillator::renderSample (float& left, float& right, juce::Random& rng) {
    float oscL = 0.0f, oscR = 0.0f;
    for (int v = 0; v < numVoices; ++v) {
        const float sample = generateSample (params.waveType, phases[v], rng);
        oscL += sample * panL[v];
        oscR += sample * panR[v];
        phases[v] += phaseDeltas[v];
        phases[v] -= std::floor (phases[v]); // wrap to 0..1 (also handles deltas above 1)
    }
    const float gain = volume.getNextValue() * unisonGain;
    left  += oscL * gain;
    right += oscR * gain;
}

float Oscillator::generateSample (int waveType, double phase, juce::Random& rng) {
    constexpr double twoPi = juce::MathConstants<double>::twoPi;
    switch (waveType) {
        case 1:  return (float) (2.0 * (phase - std::floor (phase + 0.5)));                          // saw
        case 2:  return (float) (2.0 / juce::MathConstants<double>::pi * std::asin (std::sin (phase * twoPi))); // triangle
        case 3:  return phase < 0.5 ? 1.0f : -1.0f;                                                   // square
        case 4:  return rng.nextFloat() * 2.0f - 1.0f;                                                // noise
        default: return (float) std::sin (phase * twoPi);                                             // sine
    }
}
