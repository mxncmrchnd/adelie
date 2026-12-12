#pragma once
#include <juce_audio_basics/juce_audio_basics.h>

// Oscillator parameters
struct OscParams
{
    bool  enabled         = false;
    int   waveType        = 0;      // 0 sine, 1 saw, 2 triangle, 3 square, 4 noise
    float volume          = 1.0f;
    int   pitchSemitones  = 0;
    float detuneCents     = 0.0f;
    int   numUnisonVoices = 1;
    float spread          = 0.0f;
};

// One oscillator with up to 8 unison voices, spread across the stereo field.
// Phases are normalized (0..1).
class Oscillator {
    public:
        static constexpr int maxUnisonVoices = 8;

        Oscillator() { updateUnison(); }
        void prepare (double newSampleRate);
        void setParams (const OscParams& newParams);
        bool isEnabled() const { return params.enabled; }
        void startNote();                                         // snap smoothed values (new note)
        void updatePitch (float midiNote, float pitchMultiplier); // midiNote can be fractional (glide)
        void renderSample (float& left, float& right, juce::Random& rng); // adds one stereo sample

    private:
        static float generateSample (int waveType, double phase, juce::Random& rng);
        void updateUnison();

        OscParams params;
        double sampleRate = 44100.0;
        int    numVoices  = 1;
        float  unisonGain = 1.0f;
        double phases      [maxUnisonVoices] = {};
        double phaseDeltas [maxUnisonVoices] = {};
        double detuneRatios[maxUnisonVoices] = {};
        float  panL        [maxUnisonVoices] = {};
        float  panR        [maxUnisonVoices] = {};
        juce::SmoothedValue<float> volume;
};
