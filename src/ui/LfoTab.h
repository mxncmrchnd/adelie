#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "WaveButton.h"

// One LFO (one tab of the Modulators panel): shape, depth, synced rate.
// prefix is the parameter ID prefix ("lfoAmp" or "lfoPitch").
class LfoTab : public juce::Component,
               private juce::AudioProcessorValueTreeState::Listener {
    public:
        LfoTab (const juce::String& prefix, juce::AudioProcessorValueTreeState& state);
        ~LfoTab() override;
        void paint (juce::Graphics& g) override;
        void resized() override;
    private:
        void parameterChanged (const juce::String& paramID, float) override;
        void updateWaveButtons();
        void updateRateButtons();

        juce::AudioProcessorValueTreeState& apvts;
        const juce::String waveID, depthID, rateID;
        static constexpr int numWaves = 3;
        // LFO shapes 0 sine, 1 saw, 2 square, drawn with the matching WaveButton pictures
        static constexpr int wavePictures[numWaves] = { 0, 1, 3 };
        WaveButton waveButtons[numWaves] = { WaveButton (wavePictures[0]), WaveButton (wavePictures[1]), WaveButton (wavePictures[2]) };
        juce::Rectangle<float> previewBounds;
        juce::Slider depthKnob;
        juce::Label  depthLabel, rateLabel;
        static constexpr int numRates = 5;
        juce::TextButton rateButtons[numRates];
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> depthAttachment;
        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LfoTab)
};
