#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "Controls.h"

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

// One filter (one tab of the Filters panel): on/off, slope (12 / 24 dB), cutoff, resonance, key tracking
class FilterTab : public juce::Component {
    public:
        FilterTab (bool isLowPass, juce::AudioProcessorValueTreeState& state);
        ~FilterTab() override;
        void resized() override;
    private:
        void keepHighPassBelowLowPass();

        const bool lowPass;
        juce::AudioProcessorValueTreeState& apvts;
        FilterDisplay display;
        SegmentedControl enableSwitch, slopeSwitch;
        LabelledKnob cutoffKnob, resonanceKnob, keytrackKnob;
        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (FilterTab)
};
