#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "Controls.h"

// Analog touches and quality (one tab of the Filters panel): filter drive, drift, oversampling.
// Three groups side by side, each with its control and a short caption.
class AnalogTab : public juce::Component {
    public:
        explicit AnalogTab (juce::AudioProcessorValueTreeState& state);
        void paint (juce::Graphics& g) override;
        void resized() override;
    private:
        LabelledKnob     driveKnob, driftKnob;
        SegmentedControl oversamplingSwitch; // Off / 2x / 4x
        juce::Label      driveTitle, driftTitle, qualityTitle, qualityLabel;
        Caption          driveCaption, driftCaption, qualityCaption;
        juce::Rectangle<int> driveArea, driftArea, qualityArea;
        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AnalogTab)
};
