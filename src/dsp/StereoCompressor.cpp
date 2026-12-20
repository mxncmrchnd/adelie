#include "dsp/StereoCompressor.h"

void StereoCompressor::prepare (double newSampleRate) {
    sampleRate = newSampleRate;
    windowSamples = juce::jmax (1, (int) std::ceil (holdSeconds * sampleRate));
    updateCoefficients();
    reset();
}

void StereoCompressor::reset() {
    windowPos = 0;
    currentPeak = previousPeak = heldPeak = 0.0f;
    targetDb = reductionDb = 0.0f;
}

void StereoCompressor::setParameters (float newThresholdDb, float newRatio, float newAttackMs, float newReleaseMs) {
    newRatio = juce::jmax (1.0f, newRatio);
    if (newThresholdDb == thresholdDb && newRatio == ratio && newAttackMs == attackMs && newReleaseMs == releaseMs)
        return;
    thresholdDb = newThresholdDb;
    ratio       = newRatio;
    attackMs    = newAttackMs;
    releaseMs   = newReleaseMs;
    updateCoefficients();
    targetDb = reductionFor (heldPeak);
}

float StereoCompressor::timeToCoeff (float ms) const {
    return (float) std::exp (-1000.0 / (juce::jmax (0.01, (double) ms) * sampleRate));
}

void StereoCompressor::updateCoefficients() {
    attackCoeff  = timeToCoeff (attackMs);
    releaseCoeff = timeToCoeff (releaseMs);
}

float StereoCompressor::reductionFor (float peak) const {
    const float over = juce::Decibels::gainToDecibels (peak, -120.0f) - thresholdDb;
    float above = 0.0f; // how far past the threshold, with a quadratic knee around it
    if (over >= kneeDb * 0.5f)
        above = over;
    else if (over > -kneeDb * 0.5f)
        above = juce::square (over + kneeDb * 0.5f) / (2.0f * kneeDb);
    return above * (1.0f - 1.0f / ratio);
}

void StereoCompressor::process (juce::dsp::AudioBlock<float>& block) {
    const int numCh = (int) block.getNumChannels();
    for (int s = 0; s < (int) block.getNumSamples(); ++s) {
        float level = 0.0f;
        for (int ch = 0; ch < numCh; ++ch)
            level = juce::jmax (level, std::abs (block.getSample (ch, s)));

        if (windowPos >= windowSamples) {
            previousPeak = currentPeak;
            currentPeak  = 0.0f;
            windowPos    = 0;
        }
        ++windowPos;
        currentPeak = juce::jmax (currentPeak, level);

        const float peak = juce::jmax (currentPeak, previousPeak);
        if (peak != heldPeak) { // the held level rarely changes: skip the logarithm when it doesn't
            heldPeak = peak;
            targetDb = reductionFor (peak);
        }
        const float coeff = targetDb > reductionDb ? attackCoeff : releaseCoeff;
        reductionDb = targetDb + coeff * (reductionDb - targetDb);

        const float gain = juce::Decibels::decibelsToGain (-reductionDb);
        for (int ch = 0; ch < numCh; ++ch)
            block.setSample (ch, s, block.getSample (ch, s) * gain);
    }
}
