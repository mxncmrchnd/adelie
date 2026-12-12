#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include <vector>
#include "Oscillator.h"
#include "VoiceFilter.h"

class SynthSound : public juce::SynthesiserSound {
    public:
        bool appliesToNote    (int) override { return true; }
        bool appliesToChannel (int) override { return true; }
};

// One voice: 3 oscillators -> HP filter -> LP filter -> amp envelope
class SynthVoice : public juce::SynthesiserVoice {
    public:
        static constexpr int numOscillators = 3;

        SynthVoice();
        bool canPlaySound (juce::SynthesiserSound* sound) override;
        void startNote (int midiNoteNumber, float velocity,
                        juce::SynthesiserSound*, int pitchWheelPosition) override;
        void stopNote (float velocity, bool allowTailOff) override;
        void pitchWheelMoved (int) override {}
        void controllerMoved (int, int) override {}
        void renderNextBlock (juce::AudioBuffer<float>& outputBuffer,
                              int startSample, int numSamples) override;
        void setCurrentPlaybackSampleRate (double newRate) override;

        // Called by the processor every block, before rendering
        void setADSRParameters (const juce::ADSR::Parameters& params);
        void setOscParams (int oscIndex, const OscParams& params);
        void setFilterParams (const FilterParams& lowPass, const FilterParams& highPass);
        void setLFOModulation (float ampMod, float pitchMult);
        void setMonoMode (bool mono) { isMonoMode = mono; }
        void setEnabled (bool shouldBeEnabled) { isEnabled = shouldBeEnabled; }
        void setGlideTime (float seconds);

    private:
        void updateOscillatorPitch();

        static constexpr int filterUpdateInterval = 16; // samples between cutoff coefficient updates

        Oscillator  oscillators[numOscillators];
        VoiceFilter lowPassFilter, highPassFilter;
        juce::ADSR  adsr;
        juce::Random noiseRandom;

        bool  isMonoMode = false;
        bool  isEnabled  = true;
        std::vector<int> heldNotes; // mono note stack (rewritten in phase 4)
        float level      = 0.0f;    // from velocity

        // LFO modulation (global, set every block). Amp is smoothed to avoid steps between blocks.
        juce::SmoothedValue<float> lfoAmp { 1.0f };
        float lfoPitchMult = 1.0f;

        // glide (mono only)
        float currentNotePitch = 60.0f;
        float targetNotePitch  = 60.0f;
        float glideSeconds     = 0.0f;
        float glideCoeff       = 0.0f;
        bool  glideActive      = false;
};
