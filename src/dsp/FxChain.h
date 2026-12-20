#pragma once
#include <juce_dsp/juce_dsp.h>
#include "dsp/FdnReverb.h"
#include "dsp/StereoCompressor.h"

// Effect settings, read from the parameters once per block
struct FxParams
{
    bool  distOn = false;    float distDrive = 0.5f, distTone = 0.7f, distMix = 1.0f;          // 0..1
    bool  chorusOn = false;  float chorusRate = 0.8f, chorusDepth = 0.4f, chorusMix = 0.5f;    // Hz, 0..1
    bool  phaserOn = false;  float phaserRate = 0.5f, phaserDepth = 0.6f, phaserFeedback = 0.4f, phaserMix = 0.5f;
    bool  delayOn = false;   bool delaySync = true; int delayRate = 5; float delayTimeMs = 375.0f;
                             float delayFeedback = 0.4f; bool delayPingPong = false; float delayMix = 0.3f;
    bool  reverbOn = false;  float reverbSize = 0.5f, reverbDamping = 0.5f, reverbWidth = 1.0f, reverbMix = 0.25f;
    bool  eqOn = false;      float eqLowDb = 0.0f, eqMidDb = 0.0f, eqMidFreq = 1000.0f, eqHighDb = 0.0f;
    bool  compOn = false;    float compThresholdDb = -12.0f, compRatio = 3.0f, compAttackMs = 10.0f,
                                   compReleaseMs = 150.0f, compMakeupDb = 0.0f;
    double bpm = 120.0;      // for the synced delay
};

namespace Delay
{
    // Synced times of the delay_rate choices, in beats: 1/32, 1/16T, 1/16, 1/16D, 1/8T, 1/8, 1/8D, 1/4T, 1/4, 1/4D, 1/2, 1/1
    inline double rateInBeats (int index)
    {
        constexpr double beats[] = { 0.125, 1.0 / 6.0, 0.25, 0.375, 1.0 / 3.0, 0.5, 0.75, 2.0 / 3.0, 1.0, 1.5, 2.0, 4.0 };
        return beats[juce::jlimit (0, 11, index)];
    }
    constexpr double maxSeconds = 4.0;
}

// A second-order filter section (RBJ cookbook), stereo
struct Biquad
{
    enum class Type { lowShelf, peak, highShelf };
    void setCoefficients (Type type, double sampleRate, double freq, double q, double gainDb);
    void reset() { for (auto& s : state) s[0] = s[1] = 0.0; }
    float process (int channel, float x)
    {
        auto& s = state[channel];
        const double y = b0 * x + s[0];
        s[0] = b1 * x - a1 * y + s[1];
        s[1] = b2 * x - a2 * y;
        return (float) y;
    }
    double b0 = 1.0, b1 = 0.0, b2 = 0.0, a1 = 0.0, a2 = 0.0;
    double state[2][2] = {};
};

// The effects after the synth, in a fixed order:
// distortion -> chorus -> phaser -> delay -> reverb -> EQ -> compressor.
// Each effect fades in and out over 20 ms when switched, and is skipped entirely while off.
class FxChain {
    public:
        static constexpr int numEffects = 7;
        void prepare (double sampleRate, int maxBlockSize, int numChannels);
        void reset();
        void process (juce::AudioBuffer<float>& buffer, const FxParams& params);

    private:
        enum { dist, chorus, phaser, delay, reverb, eq, comp };
        void processChunk (juce::AudioBuffer<float>& buffer, int start, int numSamples, const FxParams& p);
        void updateSettings (const FxParams& p);
        void runEffect (int effect, juce::dsp::AudioBlock<float>& block, int numSamples);
        void processDistortion (juce::dsp::AudioBlock<float>& block);
        void processDelay (juce::dsp::AudioBlock<float>& block);
        void processEq (juce::dsp::AudioBlock<float>& block);

        double sampleRate = 44100.0;
        int    maxBlock   = 512;
        int    channels   = 2;
        juce::AudioBuffer<float> wet;   // scratch copy for the effect being faded
        juce::SmoothedValue<float> enable[numEffects]; // 0 = bypassed, 1 = fully on
        bool   wasActive[numEffects] = {};

        // Distortion
        juce::SmoothedValue<float> distGain, distMixSmoothed;
        float  distToneCoeff = 0.0f;
        float  distToneState[2] = {};
        // Chorus, phaser: JUCE's. Reverb and compressor: our own (FdnReverb, StereoCompressor).
        juce::dsp::Chorus<float>     chorusFx;
        juce::dsp::Phaser<float>     phaserFx;
        FdnReverb                    reverbFx;
        StereoCompressor             compFx;
        juce::SmoothedValue<float>   compMakeup;
        // Delay
        juce::dsp::DelayLine<float, juce::dsp::DelayLineInterpolationTypes::Linear> delayLine;
        juce::SmoothedValue<float> delaySamples, delayMixSmoothed;
        float  delayFeedback = 0.0f;
        bool   delayPingPong = false;
        float  delayDampState[2] = {};
        float  delayDampCoeff = 0.0f;
        // EQ
        Biquad eqLow, eqMid, eqHigh;
        float  eqLowDb = 1000.0f, eqMidDb = 1000.0f, eqMidFreq = 0.0f, eqHighDb = 1000.0f; // last values (force update)
};
