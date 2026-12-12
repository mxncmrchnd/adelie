#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "WaveButton.h"
#include "ModSlotControl.h"

// One LFO (one tab of the Modulators panel): shape, depth, synced or free rate,
// retrigger, and its two modulation slots. lfoIndex: 0 = LFO 1, 1 = LFO 2.
class LfoTab : public juce::Component,
               private juce::AudioProcessorValueTreeState::Listener {
    public:
        LfoTab (int lfoIndex, juce::AudioProcessorValueTreeState& state);
        ~LfoTab() override;
        void paint (juce::Graphics& g) override;
        void resized() override;
    private:
        using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;
        using ButtonAttachment = juce::AudioProcessorValueTreeState::ButtonAttachment;
        void parameterChanged (const juce::String& paramID, float) override;
        void updateWaveButtons();
        void updateRateControls();

        juce::AudioProcessorValueTreeState& apvts;
        const juce::String waveID, depthID, rateID, syncID, hzID, retrigID;
        static constexpr int numWaves = 5;
        // LFO shapes (sine, saw, square, triangle, S&H) drawn with the matching WaveButton pictures
        static constexpr int wavePictures[numWaves] = { 0, 1, 3, 2, 5 };
        WaveButton waveButtons[numWaves] = { WaveButton (wavePictures[0]), WaveButton (wavePictures[1]),
                                             WaveButton (wavePictures[2]), WaveButton (wavePictures[3]),
                                             WaveButton (wavePictures[4]) };
        juce::Rectangle<float> previewBounds;
        juce::Slider depthKnob, hzKnob;
        juce::Label  depthLabel, rateLabel, hzLabel;
        juce::TextButton syncButton, retrigButton;
        static constexpr int numRates = 5;
        juce::TextButton rateButtons[numRates];
        std::unique_ptr<SliderAttachment> depthAttachment, hzAttachment;
        std::unique_ptr<ButtonAttachment> syncAttachment, retrigAttachment;
        std::vector<std::unique_ptr<ModSlotControl>> slots;
        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LfoTab)
};
