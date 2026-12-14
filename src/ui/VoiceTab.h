#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "Controls.h"

// Voice management (one tab of the Filters panel). Two groups:
// - VOICES: a POLY | MONO switch, then a poly row (voice count, stealing) and a mono row
//   (note priority, legato / retrigger); the row of the mode not in use is dimmed but stays editable.
// - GLIDE: time and mode
class VoiceTab : public juce::Component {
    public:
        explicit VoiceTab (juce::AudioProcessorValueTreeState& state);
        void paint (juce::Graphics& g) override;
        void resized() override;
    private:
        void updateRows (bool isMono);

        SegmentedControl modeSwitch;
        LabelledKnob     polyphonyKnob, glideKnob;
        LabelledChoice   stealChoice, priorityChoice;
        SegmentedControl retriggerSwitch, glideModeSwitch;
        juce::Label      retriggerLabel, glideModeLabel, voicesTitle, glideTitle;
        juce::Rectangle<int> voicesArea, glideArea;
        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VoiceTab)
};
