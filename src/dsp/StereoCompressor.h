#pragma once
#include <juce_dsp/juce_dsp.h>

// Downward compressor, adapted from Banquise's DynamicsStage (compression half only).
// - Stereo-linked: the loudest channel sets one gain for all of them, so the image stays put.
// - The detector holds the peak for at least half a cycle at 25 Hz, so the gain doesn't ripple
//   (and distort) on bass.
// - Attack and release are the time constants (63 %) of the gain in dB. 6 dB soft knee.
class StereoCompressor {
    public:
        void prepare (double newSampleRate);
        void reset();
        void setParameters (float newThresholdDb, float newRatio, float newAttackMs, float newReleaseMs);
        void process (juce::dsp::AudioBlock<float>& block);

    private:
        float timeToCoeff (float ms) const;
        void  updateCoefficients();
        float reductionFor (float peak) const; // gain reduction in dB (positive) for a steady peak level

        static constexpr double holdSeconds = 0.02;
        static constexpr float  kneeDb = 6.0f;

        double sampleRate = 44100.0;
        float  thresholdDb = -12.0f, ratio = 3.0f, attackMs = 10.0f, releaseMs = 150.0f;
        float  attackCoeff = 0.0f, releaseCoeff = 0.0f;

        // Peak hold: the maximum of the current window and the previous one
        int    windowSamples = 882, windowPos = 0;
        float  currentPeak = 0.0f, previousPeak = 0.0f;
        float  heldPeak = 0.0f;       // the level targetDb was computed for
        float  targetDb = 0.0f;       // gain reduction to reach
        float  reductionDb = 0.0f;    // gain reduction applied now
};
