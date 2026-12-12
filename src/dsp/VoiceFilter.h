#pragma once
#include <juce_dsp/juce_dsp.h>

// Filter parameters (one LP or HP filter)
struct FilterParams
{
    bool  enabled   = false;
    float cutoff    = 1000.0f;
    float resonance = 0.0f;   // 0..1
    int   slope     = 0;      // 0 = 12 dB/oct, 1 = 24 dB/oct
};

// One per-voice filter (LP or HP), stereo.
// 12 dB/oct = one state-variable stage, 24 dB/oct = two cascaded stages.
// Cutoff is smoothed; coefficients are updated every few samples by advance(),
// which also applies the modulation (cutoff multiplier, resonance offset).
class VoiceFilter {
    public:
        void  prepare (double sampleRate, juce::dsp::StateVariableTPTFilterType type);
        void  setParams (const FilterParams& newParams);
        void  snapToTarget();                 // jump to the target cutoff and clear state (new note)
        // move the cutoff smoothing forward and apply the modulation
        void  advance (int numSamples, float cutoffMultiplier, float resonanceOffset);
        float processSample (int channel, float x);
        void  snapToZero();
        bool  isEnabled() const { return params.enabled; }
        // Q of each stage for a given slope and resonance (shared with the UI display)
        static void getStageQs (int slope, float resonance, float& q0, float& q1);
    private:
        void  applyCutoff();
        void  updateResonance();
        float clampCutoff (float hz) const;
        juce::dsp::StateVariableTPTFilter<float> stages[2];
        juce::SmoothedValue<float, juce::ValueSmoothingTypes::Multiplicative> cutoff; // knob value
        FilterParams params;
        float modMultiplier   = 1.0f;  // cutoff modulation and key tracking
        float resonanceMod    = 0.0f;
        float appliedCutoff   = -1.0f; // last value sent to the stages
        float appliedResonance = -1.0f;
        double sampleRate = 0.0;
        bool   prepared   = false;
};
