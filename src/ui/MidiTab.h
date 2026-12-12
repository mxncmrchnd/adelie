#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "Controls.h"
#include "ModSlotControl.h"

// MIDI expression (one tab of the Modulators panel): velocity to amp, pitch bend range,
// and the slots of the mod wheel, velocity and aftertouch
class MidiTab : public juce::Component {
    public:
        explicit MidiTab (juce::AudioProcessorValueTreeState& state);
        void resized() override;
    private:
        LabelledKnob velocityKnob, bendKnob;
        std::vector<std::unique_ptr<ModSlotControl>> slots;
        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MidiTab)
};
