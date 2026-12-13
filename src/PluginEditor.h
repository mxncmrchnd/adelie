#pragma once
#include "PluginProcessor.h"
#include <juce_audio_utils/juce_audio_utils.h>
#include "ui/OscillatorTab.h"
#include "ui/EnvelopeTab.h"
#include "ui/LfoTab.h"
#include "ui/MidiTab.h"
#include "ui/FilterTab.h"
#include "ui/VoiceTab.h"
#include "ui/PlaceholderPanel.h"

// On-screen keyboard without note names
class NoTextKeyboard : public juce::MidiKeyboardComponent {
    public:
        using juce::MidiKeyboardComponent::MidiKeyboardComponent;
        juce::String getWhiteNoteText (int) override { return {}; }
};

// Main window: 4 panels (oscillators, filters, modulators, effects + scope + presets)
// above a strip with the keyboard, poly/mono, glide, master volume and logo.
class AdelieAudioProcessorEditor final : public juce::AudioProcessorEditor,
                                         private juce::Timer {
    public:
        explicit AdelieAudioProcessorEditor (AdelieAudioProcessor&);
        ~AdelieAudioProcessorEditor() override;
        void paint (juce::Graphics&) override;
        void resized() override;
    private:
        void timerCallback() override;
        void updateMonoButtons();
        void setMono (bool mono);

        AdelieAudioProcessor& processorRef;
        // Tab contents (declared before the tabbed components that show them)
        OscillatorTab osc1Tab, osc2Tab, osc3Tab;
        FilterTab     hpTab, lpTab;
        VoiceTab      voiceTab;
        EnvelopeTab   ampEnvTab, modEnvTab;
        LfoTab        lfo1Tab, lfo2Tab;
        MidiTab       midiTab;
        // Panels
        juce::TabbedComponent oscillatorPanel { juce::TabbedButtonBar::TabsAtTop };
        juce::TabbedComponent filterPanel     { juce::TabbedButtonBar::TabsAtTop };
        juce::TabbedComponent modulatorPanel  { juce::TabbedButtonBar::TabsAtTop };
        PlaceholderPanel effectsPanel { "EFFECTS", "Effects: phase 5" };
        PlaceholderPanel scopePanel   { "SCOPE",   "Waveform screen: phase 6" };
        PlaceholderPanel presetPanel  { "PRESETS", "Presets: phase 6" };
        // Bottom strip
        NoTextKeyboard keyboardComponent;
        juce::TextButton polyButton, monoButton;
        juce::Label  modeLabel, glideLabel, masterVolLabel;
        juce::Slider glideSlider, masterVolSlider;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> glideAttachment, masterVolAttachment;
        juce::Image logoImage;
        juce::Rectangle<int> logoBounds;
        juce::TooltipWindow tooltipWindow { this, 600 }; // shows the controls' tooltips
        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AdelieAudioProcessorEditor)
};
