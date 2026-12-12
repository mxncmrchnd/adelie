#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include <vector>
#include "Oscillator.h"
#include "VoiceFilter.h"
#include "ModMatrix.h"
#include "Lfo.h"

class SynthSound : public juce::SynthesiserSound {
    public:
        bool appliesToNote    (int) override { return true; }
        bool appliesToChannel (int) override { return true; }
};

// Modulation settings shared by every voice, set by the processor once per block
struct VoiceModulation
{
    LfoParams  lfo[2];
    ModRouting routing;
    // Mod wheel and aftertouch (0..1) at the start and end of the block, interpolated across it
    float modWheelStart   = 0.0f, modWheelEnd   = 0.0f;
    float aftertouchStart = 0.0f, aftertouchEnd = 0.0f;
    int   blockSize       = 1;
    float velocityToAmp   = 1.0f;  // 0 = fixed level, 1 = level follows velocity
    float bendRange       = 2.0f;  // semitones
    float lpKeytrack      = 0.0f;  // 0..1: 1 = cutoff follows the note fully
    float hpKeytrack      = 0.0f;
};

// One voice: 3 oscillators -> HP filter -> LP filter -> amp envelope,
// with a mod envelope and LFOs routed through the modulation matrix
class SynthVoice : public juce::SynthesiserVoice {
    public:
        static constexpr int numOscillators = 3;

        SynthVoice();
        bool canPlaySound (juce::SynthesiserSound* sound) override;
        void startNote (int midiNoteNumber, float velocity,
                        juce::SynthesiserSound*, int pitchWheelPosition) override;
        void stopNote (float velocity, bool allowTailOff) override;
        void pitchWheelMoved (int newPitchWheelValue) override;
        void controllerMoved (int, int) override {}
        void renderNextBlock (juce::AudioBuffer<float>& outputBuffer,
                              int startSample, int numSamples) override;
        void setCurrentPlaybackSampleRate (double newRate) override;

        // Called by the processor every block, before rendering
        void setADSRParameters (const juce::ADSR::Parameters& params);
        void setModEnvParameters (const juce::ADSR::Parameters& params);
        void setOscParams (int oscIndex, const OscParams& params);
        void setFilterParams (const FilterParams& lowPass, const FilterParams& highPass);
        void setModulation (const VoiceModulation& newModulation) { modulation = newModulation; }
        void setMonoMode (bool mono) { isMonoMode = mono; }
        void setEnabled (bool shouldBeEnabled) { isEnabled = shouldBeEnabled; }
        void setGlideTime (float seconds);

    private:
        void updateOscillatorPitch();
        void updateModulation (int bufferIndex); // one control tick
        static float bendFromWheel (int wheelValue);

        static constexpr int controlInterval = 16; // samples between modulation updates

        Oscillator  oscillators[numOscillators];
        VoiceFilter lowPassFilter, highPassFilter;
        juce::ADSR  adsr, modEnv;
        juce::Random noiseRandom;

        bool  isMonoMode = false;
        bool  isEnabled  = true;
        std::vector<int> heldNotes; // mono note stack (rewritten in phase 4)
        float noteVelocity = 0.0f;
        float bend         = 0.0f;  // pitch wheel, -1..1

        // modulation
        VoiceModulation modulation;
        float  modEnvValue       = 0.0f;
        double retrigPhase[2]    = {};    // LFO phases of this voice, for LFOs that restart on each note
        int    retrigSeed        = 0;     // sample & hold values differ from note to note
        int    samplesToTick     = 0;     // persists across blocks: ticks stay evenly spaced
        bool   noteStartPending  = false; // snap smoothed values at the first tick of a note
        float  oscPitchOffset[numOscillators] = {}; // semitones, from pitch modulation and bend
        juce::SmoothedValue<float> ampMod { 1.0f };

        // glide (mono only)
        float currentNotePitch = 60.0f;
        float targetNotePitch  = 60.0f;
        float glideSeconds     = 0.0f;
        float glideCoeff       = 0.0f;
        bool  glideActive      = false;
};
