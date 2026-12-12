#pragma once
#include <juce_audio_basics/juce_audio_basics.h>

namespace OscWave      { enum { sine = 0, saw = 1, triangle = 2, pulse = 3, noise = 4 }; }
namespace OscPhaseMode { enum { free = 0, random = 1, reset = 2 }; }

// Oscillator parameters
struct OscParams
{
    bool  enabled         = false;
    int   waveType        = OscWave::sine;
    float volume          = 1.0f;
    int   octave          = 0;      // -3..3
    int   pitchSemitones  = 0;      // -12..12
    float fineCents       = 0.0f;   // -100..100
    float detuneCents     = 0.0f;   // unison detune
    int   numUnisonVoices = 1;
    float spread          = 0.0f;   // unison stereo spread
    float pulseWidth      = 0.5f;   // pulse wave only, 0.05..0.95
    float pan             = 0.0f;   // -1 (left) .. 1 (right)
    int   phaseMode       = OscPhaseMode::free;
    // osc 2 and 3 only
    bool  sync            = false;  // hard sync to osc 1
    float fmAmount        = 0.0f;   // phase modulation by osc 1, 0..1
    bool  ringMod         = false;  // multiplied by osc 1
};

// What osc 1 passes to osc 2 and 3 for each sample
struct ModSignal
{
    float  value        = 0.0f;  // osc 1 waveform (-1..1), without unison detune or volume
    bool   sync         = false; // osc 1 started a new cycle since the previous sample
    double syncFraction = 0.0;   // part of a sample elapsed since that new cycle started (0..1)
};

// One oscillator with up to 8 unison voices, spread across the stereo field.
// Saw and pulse are anti-aliased with PolyBLEP, triangle with PolyBLAMP. Phases are normalized (0..1).
class Oscillator {
    public:
        static constexpr int maxUnisonVoices = 8;

        Oscillator() { updateUnison(); }
        void prepare (double newSampleRate);
        void setParams (const OscParams& newParams);
        bool isEnabled() const { return params.enabled; }
        // osc 1: also runs a reference phase (base pitch, no unison detune) that drives sync, FM and ring mod
        void setIsModulator (bool shouldBeModulator) { isModulator = shouldBeModulator; }
        // Offsets added to the knob values by the modulation matrix (already scaled, clamped here)
        void setModulation (float volumeOffset, float pulseWidthOffset, float fmOffset, float panOffset);
        void startNote (juce::Random& rng);   // phase mode, snap smoothed values
        void updatePitch (float midiNote);    // fractional (glide, bend, pitch modulation)
        // Adds one stereo sample to left/right. `mod` is osc 1's signal (unused by osc 1 itself).
        // Returns this oscillator's signal for the others (only meaningful for the modulator).
        ModSignal renderSample (float& left, float& right, juce::Random& rng, const ModSignal& mod);

    private:
        static float  generateSample (int waveType, double phase, double phaseDelta, float pw, juce::Random& rng);
        static double polyBlep  (double t, double dt);
        static double polyBlamp (double t, double dt);
        void updateUnison();
        void updateTargets();

        static constexpr double maxFmCycles = 1.0; // phase deviation at full FM amount, in cycles

        OscParams params;
        double sampleRate = 44100.0;
        int    numVoices  = 1;
        float  unisonGain = 1.0f;
        double phases      [maxUnisonVoices] = {};
        double phaseDeltas [maxUnisonVoices] = {};
        double detuneRatios[maxUnisonVoices] = {};
        float  unisonPanL  [maxUnisonVoices] = {};
        float  unisonPanR  [maxUnisonVoices] = {};
        // modulator (osc 1) reference phase
        bool   isModulator = false;
        double refPhase = 0.0, refDelta = 0.0;
        bool   pendingSync = false;
        double pendingSyncFraction = 0.0;
        // modulation offsets
        float volumeMod = 0.0f, pulseWidthMod = 0.0f, fmMod = 0.0f, panMod = 0.0f;
        // smoothed controls (knob value + modulation)
        juce::SmoothedValue<float> volume, pulseWidth, fmAmount, panLeft, panRight;
};
