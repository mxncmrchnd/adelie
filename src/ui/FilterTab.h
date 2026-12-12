#pragma once
#include <juce_audio_processors/juce_audio_processors.h>

// Combined frequency response of the HP and LP filters
class FilterDisplay : public juce::Component,
                      private juce::AudioProcessorValueTreeState::Listener {
    public:
        explicit FilterDisplay (juce::AudioProcessorValueTreeState& state);
        ~FilterDisplay() override;
        void paint (juce::Graphics& g) override;
    private:
        void parameterChanged (const juce::String&, float) override;
        juce::AudioProcessorValueTreeState& apvts;
        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (FilterDisplay)
};

// One filter (one tab of the Filters panel): on/off, 24 dB, cutoff, resonance, key tracking
class FilterTab : public juce::Component {
    public:
        FilterTab (bool isLowPass, juce::AudioProcessorValueTreeState& state);
        ~FilterTab() override;
        void resized() override;
    private:
        using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;
        using ButtonAttachment = juce::AudioProcessorValueTreeState::ButtonAttachment;
        void keepHighPassBelowLowPass();

        const bool lowPass;
        juce::AudioProcessorValueTreeState& apvts;
        FilterDisplay display;
        juce::TextButton enableButton, slopeButton; // slope lit = 24 dB/oct
        juce::Slider cutoffKnob, resonanceKnob, keytrackKnob;
        juce::Label  cutoffLabel, resonanceLabel, keytrackLabel;
        std::unique_ptr<ButtonAttachment> enableAttachment, slopeAttachment;
        std::unique_ptr<SliderAttachment> cutoffAttachment, resonanceAttachment, keytrackAttachment;
        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (FilterTab)
};
