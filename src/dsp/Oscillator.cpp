#include "Oscillator.h"

namespace
{
    // Constant-power pan with 0 dB in the centre: (1, 1) at pan 0, (sqrt 2, 0) hard left
    void panGains (float pan, float& left, float& right)
    {
        const float angle = (juce::jlimit (-1.0f, 1.0f, pan) + 1.0f) * juce::MathConstants<float>::pi * 0.25f;
        left  = juce::MathConstants<float>::sqrt2 * std::cos (angle);
        right = juce::MathConstants<float>::sqrt2 * std::sin (angle);
    }
}

void Oscillator::prepare (double newSampleRate) {
    sampleRate = newSampleRate;
    // 5 ms: short enough to follow the modulation (updated every 16 samples), long enough to avoid clicks
    for (auto* smoothed : { &volume, &pulseWidth, &fmAmount, &panLeft, &panRight })
        smoothed->reset (newSampleRate, 0.005);
    updateTargets();
    for (auto* smoothed : { &volume, &pulseWidth, &fmAmount, &panLeft, &panRight })
        smoothed->setCurrentAndTargetValue (smoothed->getTargetValue());
    updateUnison();
}

void Oscillator::setParams (const OscParams& newParams) {
    const bool unisonChanged = newParams.numUnisonVoices != params.numUnisonVoices
                            || newParams.detuneCents     != params.detuneCents
                            || newParams.spread          != params.spread;
    params = newParams;
    updateTargets();
    if (unisonChanged)
        updateUnison();
}

void Oscillator::setModulation (float volumeOffset, float pulseWidthOffset, float fmOffset, float panOffset) {
    volumeMod     = volumeOffset;
    pulseWidthMod = pulseWidthOffset;
    fmMod         = fmOffset;
    panMod        = panOffset;
    updateTargets();
}

void Oscillator::updateTargets() {
    volume.setTargetValue     (juce::jlimit (0.0f, 1.0f, params.volume + volumeMod));
    pulseWidth.setTargetValue (juce::jlimit (0.05f, 0.95f, params.pulseWidth + pulseWidthMod));
    fmAmount.setTargetValue   (juce::jlimit (0.0f, 1.0f, params.fmAmount + fmMod));
    float left, right;
    panGains (params.pan + panMod, left, right);
    panLeft.setTargetValue (left);
    panRight.setTargetValue (right);
}

void Oscillator::updateUnison() {
    numVoices  = juce::jlimit (1, maxUnisonVoices, params.numUnisonVoices);
    unisonGain = 1.0f / std::sqrt ((float) numVoices);
    for (int v = 0; v < numVoices; ++v) {
        // voices spaced evenly from -1 to +1
        const double spacing = (numVoices > 1) ? ((double) v / (numVoices - 1) * 2.0 - 1.0) : 0.0;
        detuneRatios[v] = std::pow (2.0, (spacing * params.detuneCents) / 1200.0);
        // equal-power pan across the stereo field
        const float panPos   = juce::jlimit (-1.0f, 1.0f, (float) spacing * params.spread);
        const float panAngle = (panPos + 1.0f) * juce::MathConstants<float>::pi * 0.25f;
        unisonPanL[v] = std::cos (panAngle);
        unisonPanR[v] = std::sin (panAngle);
    }
}

void Oscillator::startNote (juce::Random& rng) {
    for (auto* smoothed : { &volume, &pulseWidth, &fmAmount, &panLeft, &panRight })
        smoothed->setCurrentAndTargetValue (smoothed->getTargetValue());
    switch (params.phaseMode) {
        case OscPhaseMode::random:
            for (auto& phase : phases)
                phase = rng.nextDouble();
            refPhase = rng.nextDouble();
            break;
        case OscPhaseMode::reset:
            for (auto& phase : phases)
                phase = 0.0;
            refPhase = 0.0;
            break;
        default: // free: keep running from where the last note left off
            break;
    }
    pendingSync = false;
}

void Oscillator::updatePitch (float midiNote) {
    const double semitones = (double) midiNote + params.octave * 12 + params.pitchSemitones + params.fineCents / 100.0;
    const double noteHz    = 440.0 * std::pow (2.0, (semitones - 69.0) / 12.0);
    refDelta = noteHz / sampleRate;
    for (int v = 0; v < numVoices; ++v)
        phaseDeltas[v] = refDelta * detuneRatios[v];
}

ModSignal Oscillator::renderSample (float& left, float& right, juce::Random& rng, const ModSignal& mod) {
    const float pw = pulseWidth.getNextValue();
    // Modulator: report the reference waveform and any cycle restart since the previous sample
    ModSignal out;
    if (isModulator) {
        out.value        = generateSample (params.waveType, refPhase, refDelta, pw, rng);
        out.sync         = pendingSync;
        out.syncFraction = pendingSyncFraction;
        refPhase += refDelta;
        pendingSync = refPhase >= 1.0;
        if (pendingSync) {
            refPhase -= std::floor (refPhase);
            pendingSyncFraction = refDelta > 0.0 ? juce::jmin (1.0, refPhase / refDelta) : 0.0;
        }
    }
    // Hard sync: restart every unison voice where osc 1 restarted
    if (params.sync && mod.sync)
        for (int v = 0; v < numVoices; ++v)
            phases[v] = mod.syncFraction * phaseDeltas[v];
    // FM (phase modulation) by osc 1
    const double phaseOffset = (double) fmAmount.getNextValue() * mod.value * maxFmCycles;

    float oscL = 0.0f, oscR = 0.0f;
    for (int v = 0; v < numVoices; ++v) {
        double phase = phases[v];
        if (phaseOffset != 0.0) {
            phase += phaseOffset;
            phase -= std::floor (phase);
        }
        const float sample = generateSample (params.waveType, phase, phaseDeltas[v], pw, rng);
        oscL += sample * unisonPanL[v];
        oscR += sample * unisonPanR[v];
        phases[v] += phaseDeltas[v];
        phases[v] -= std::floor (phases[v]); // wrap to 0..1 (also handles deltas above 1)
    }
    float gain = volume.getNextValue() * unisonGain;
    if (params.ringMod)
        gain *= mod.value;
    left  += oscL * gain * panLeft.getNextValue();
    right += oscR * gain * panRight.getNextValue();
    return out;
}

// PolyBLEP: correction around a step of height 2 at t = 0 (t and dt in cycles)
double Oscillator::polyBlep (double t, double dt) {
    if (t < dt) {
        const double x = t / dt;
        return x + x - x * x - 1.0;
    }
    if (t > 1.0 - dt) {
        const double x = (t - 1.0) / dt;
        return x * x + x + x + 1.0;
    }
    return 0.0;
}

// PolyBLAMP: correction around a slope change of 2 per sample at t = 0
double Oscillator::polyBlamp (double t, double dt) {
    if (t < dt) {
        const double x = t / dt - 1.0;
        return -x * x * x / 3.0;
    }
    if (t > 1.0 - dt) {
        const double x = (t - 1.0) / dt + 1.0;
        return x * x * x / 3.0;
    }
    return 0.0;
}

float Oscillator::generateSample (int waveType, double phase, double phaseDelta, float pw, juce::Random& rng) {
    const double dt = juce::jlimit (0.0, 0.5, phaseDelta);
    switch (waveType) {
        case OscWave::saw: {
            // ramp from -1 to 1, step down at phase 0
            return (float) (2.0 * phase - 1.0 - polyBlep (phase, dt));
        }
        case OscWave::triangle: {
            // 0 at phase 0, peak at 0.25 (same alignment as the sine); corners at q = 0 (min) and q = 0.5 (max)
            double q = phase + 0.25;
            q -= std::floor (q);
            double qHalf = q + 0.5;
            qHalf -= std::floor (qHalf);
            const double naive = 1.0 - 4.0 * std::abs (q - 0.5);
            // slopes are +-4 per cycle: the slope changes by 8 * dt per sample at each corner
            return (float) (naive + 4.0 * dt * (polyBlamp (q, dt) - polyBlamp (qHalf, dt)));
        }
        case OscWave::pulse: {
            // +1 until the pulse width, then -1; step up at phase 0, step down at pw
            double v = phase < pw ? 1.0 : -1.0;
            v += polyBlep (phase, dt);
            double down = phase - pw + 1.0;
            down -= std::floor (down);
            v -= polyBlep (down, dt);
            return (float) (v - (2.0 * pw - 1.0)); // remove the DC offset of narrow pulses
        }
        case OscWave::noise:
            return rng.nextFloat() * 2.0f - 1.0f;
        default:
            return (float) std::sin (phase * juce::MathConstants<double>::twoPi);
    }
}
