#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "WaveButton.h"

// Controls of one oscillator (one tab of the Oscillators panel)
class OscillatorTab : public juce::Component,
                      private juce::AudioProcessorValueTreeState::Listener {
    public:
        OscillatorTab (int oscIndex, juce::AudioProcessorValueTreeState& state);
        ~OscillatorTab() override;
        void resized() override;
    private:
        using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;
        using ButtonAttachment = juce::AudioProcessorValueTreeState::ButtonAttachment;
        void parameterChanged (const juce::String& paramID, float) override;
        void updateWaveButtons();

        juce::AudioProcessorValueTreeState& apvts;
        const juce::String waveParamID;
        static constexpr int numWaves = 5;
        juce::TextButton enableButton;
        WaveButton waveButtons[numWaves] = { WaveButton (0), WaveButton (1), WaveButton (2), WaveButton (3), WaveButton (4) };
        juce::Slider volumeKnob, pitchKnob, detuneKnob, voicesKnob, spreadKnob;
        juce::Label  volumeLabel, pitchLabel, detuneLabel, voicesLabel, spreadLabel;
        // attachments after the controls, so they are destroyed first
        std::unique_ptr<ButtonAttachment> enableAttachment;
        std::unique_ptr<SliderAttachment> volumeAttachment, pitchAttachment, detuneAttachment,
                                          voicesAttachment, spreadAttachment;
        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (OscillatorTab)
};
