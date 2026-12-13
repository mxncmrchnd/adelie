#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "Controls.h"

// Arpeggiator (one tab of the Filters panel): ON and LATCH, then mode, rate, octaves and gate.
class ArpTab : public juce::Component {
    public:
        explicit ArpTab (juce::AudioProcessorValueTreeState& state);
        void resized() override;
    private:
        AttachedToggle onToggle, latchToggle;
        LabelledChoice modeChoice, rateChoice;
        LabelledKnob   octavesKnob, gateKnob;
        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ArpTab)
};
