#include "VoiceFilter.h"

void VoiceFilter::getStageQs (int slope, float resonance, float& q0, float& q1) {
    constexpr float maxQ = 10.0f;
    // resonance 0 = flat (Butterworth) response, 1 = Q of maxQ on the resonant stage
    auto resonantQ = [&] (float baseQ) { return baseQ * std::pow (maxQ / baseQ, juce::jlimit (0.0f, 1.0f, resonance)); };
    if (slope == 0) {
        q0 = resonantQ (0.7071f);   // 2nd-order Butterworth
        q1 = 0.7071f;               // unused
    } else {
        q0 = 0.5412f;               // 4th-order Butterworth: two stages with these Qs
        q1 = resonantQ (1.3066f);
    }
}

void VoiceFilter::prepare (double newSampleRate, juce::dsp::StateVariableTPTFilterType type) {
    sampleRate = newSampleRate;
    juce::dsp::ProcessSpec spec { newSampleRate, 512, 2 };
    for (auto& stage : stages) {
        stage.prepare (spec);
        stage.setType (type);
    }
    cutoff.reset (newSampleRate, 0.02); // 20 ms cutoff smoothing
    prepared = true;
    cutoff.setCurrentAndTargetValue (clampCutoff (params.cutoff));
    appliedCutoff = appliedResonance = -1.0f;
    applyCutoff();
    updateResonance();
    for (auto& stage : stages)
        stage.reset();
}

float VoiceFilter::clampCutoff (float hz) const {
    return juce::jlimit (20.0f, (float) (sampleRate * 0.45), hz);
}

void VoiceFilter::setParams (const FilterParams& newParams) {
    const auto old = params;
    params = newParams;
    if (!prepared) return;
    cutoff.setTargetValue (clampCutoff (params.cutoff));
    if (params.slope != old.slope || params.resonance != old.resonance) {
        appliedResonance = -1.0f;
        updateResonance();
    }
    if (params.enabled && !old.enabled)
        snapToTarget();          // just switched on: start from a clean state
    else if (params.slope != old.slope)
        stages[1].reset();       // second stage was idle (or is going idle)
}

void VoiceFilter::snapToTarget() {
    if (!prepared) return;
    cutoff.setCurrentAndTargetValue (cutoff.getTargetValue());
    applyCutoff();
    updateResonance();
    for (auto& stage : stages)
        stage.reset();
}

void VoiceFilter::advance (int numSamples, float cutoffMultiplier, float resonanceOffset) {
    modMultiplier = cutoffMultiplier;
    resonanceMod  = resonanceOffset;
    if (cutoff.isSmoothing())
        cutoff.skip (numSamples);
    applyCutoff();
    updateResonance();
}

// Sends the smoothed knob cutoff times the modulation to the stages, if it changed
void VoiceFilter::applyCutoff() {
    const float hz = clampCutoff (cutoff.getCurrentValue() * modMultiplier);
    if (hz == appliedCutoff) return;
    appliedCutoff = hz;
    for (auto& stage : stages)
        stage.setCutoffFrequency (hz);
}

void VoiceFilter::updateResonance() {
    const float res = juce::jlimit (0.0f, 1.0f, params.resonance + resonanceMod);
    if (res == appliedResonance) return;
    appliedResonance = res;
    float q0, q1;
    getStageQs (params.slope, res, q0, q1);
    stages[0].setResonance (q0);
    stages[1].setResonance (q1);
}

float VoiceFilter::processSample (int channel, float x) {
    x = stages[0].processSample (channel, x);
    if (params.slope == 1)
        x = stages[1].processSample (channel, x);
    return x;
}

void VoiceFilter::snapToZero() {
    for (auto& stage : stages)
        stage.snapToZero();
}
