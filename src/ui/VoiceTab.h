#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "Controls.h"

// Voice management (one tab of the Filters panel): polyphony and voice stealing for poly mode,
// note priority and legato/retrigger for mono mode, and the glide mode
class VoiceTab : public juce::Component {
    public:
        explicit VoiceTab (juce::AudioProcessorValueTreeState& state);
        void paint (juce::Graphics& g) override;
        void resized() override;
    private:
        LabelledKnob   polyphonyKnob;
        LabelledChoice stealChoice, priorityChoice, glideChoice;
        AttachedToggle retriggerToggle;
        juce::Label    polyTitle, monoTitle, glideTitle;
        juce::Rectangle<int> polyArea, monoArea, glideArea;
        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VoiceTab)
};
