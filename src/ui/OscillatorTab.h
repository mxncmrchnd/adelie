#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "WaveButton.h"
#include "Controls.h"

// Controls of one oscillator (one tab of the Oscillators panel).
// Osc 2 and 3 also get sync / ring / FM, driven by osc 1.
class OscillatorTab : public juce::Component,
                      private juce::AudioProcessorValueTreeState::Listener {
    public:
        OscillatorTab (int oscIndex, juce::AudioProcessorValueTreeState& state);
        ~OscillatorTab() override;
        void resized() override;
    private:
        void parameterChanged (const juce::String& paramID, float) override;
        void updateWaveButtons();

        juce::AudioProcessorValueTreeState& apvts;
        const juce::String waveParamID;
        static constexpr int numWaves = 5;
        SegmentedControl enableSwitch;
        WaveButton waveButtons[numWaves] = { WaveButton (0), WaveButton (1), WaveButton (2), WaveButton (3), WaveButton (4) };
        // first row
        LabelledKnob volume, octave, semitone, fine, pan, pulseWidth;
        // second row
        LabelledKnob unison, detune, spread;
        LabelledChoice phase;
        // osc 2 and 3 only
        std::unique_ptr<SegmentedControl> sync, ring;
        std::unique_ptr<LabelledKnob>     fm;
        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (OscillatorTab)
};
