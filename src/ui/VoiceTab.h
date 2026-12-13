#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "Controls.h"

// Voice management (one tab of the Filters panel). Three groups:
// - POLY: voice count and stealing; MONO: note priority and legato / retrigger.
//   The group titles are buttons that select the mode; the active one is lit.
// - GLIDE: time and mode
class VoiceTab : public juce::Component,
                 private juce::AudioProcessorValueTreeState::Listener {
    public:
        explicit VoiceTab (juce::AudioProcessorValueTreeState& state);
        ~VoiceTab() override;
        void paint (juce::Graphics& g) override;
        void resized() override;
    private:
        void parameterChanged (const juce::String&, float) override;
        void setMono (bool mono);
        void updateModeButtons();

        juce::AudioProcessorValueTreeState& apvts;
        juce::TextButton polyButton, monoButton;
        LabelledKnob   polyphonyKnob, glideKnob;
        LabelledChoice stealChoice, priorityChoice, glideChoice;
        AttachedToggle retriggerToggle;
        juce::Label    glideTitle;
        juce::Rectangle<int> polyArea, monoArea, glideArea;
        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VoiceTab)
};
