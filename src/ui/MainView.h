#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"
#include "ui/Controls.h"
#include "ui/OscillatorTab.h"
#include "ui/EnvelopeTab.h"
#include "ui/LfoTab.h"
#include "ui/MidiTab.h"
#include "ui/FilterTab.h"
#include "ui/VoiceTab.h"
#include "ui/ArpTab.h"
#include "ui/AnalogTab.h"
#include "ui/EffectsPanel.h"
#include "ui/ScopePanel.h"
#include "ui/PresetPanel.h"

// A panel with tabs at the top: drawn like the other panels, the tab names along its top edge
class TabPanel : public juce::TabbedComponent {
    public:
        TabPanel();
        void addPage (const juce::String& name, juce::Component& page);
        void paint (juce::Graphics& g) override;
        void resized() override;
};

// On-screen keyboard in the palette's colours, without note names; flat keys, accent when down
class PaletteKeyboard : public juce::MidiKeyboardComponent {
    public:
        explicit PaletteKeyboard (juce::MidiKeyboardState& state);
        juce::String getWhiteNoteText (int) override { return {}; }
        void lookAndFeelChanged() override { applyColours(); }
        void drawWhiteNote (int midiNoteNumber, juce::Graphics& g, juce::Rectangle<float> area,
                            bool isDown, bool isOver, juce::Colour lineColour, juce::Colour textColour) override;
        void drawBlackNote (int midiNoteNumber, juce::Graphics& g, juce::Rectangle<float> area,
                            bool isDown, bool isOver, juce::Colour noteFillColour) override;
    private:
        void applyColours();
};

// Light / dark theme switch: a sun (shown in the dark theme) or a moon (in the light theme)
class ThemeButton : public juce::Button {
    public:
        ThemeButton() : juce::Button ("Theme") { setTooltip ("Light or dark theme"); }
        void paintButton (juce::Graphics& g, bool isHighlighted, bool isDown) override;
};

// Everything in the window, laid out at the design size (1100 x 720). The editor scales it to its own size.
class MainView : public juce::Component {
    public:
        static constexpr int designWidth = 1100, designHeight = 720;
        explicit MainView (AdelieAudioProcessor& processor);
        void paint (juce::Graphics& g) override;
        void resized() override;
        void lookAndFeelChanged() override; // theme change: colours set on components
        std::function<void()> onThemeToggle;

    private:
        // Tab contents (declared before the panels that show them)
        OscillatorTab osc1Tab, osc2Tab, osc3Tab;
        FilterTab     hpTab, lpTab;
        VoiceTab      voiceTab;
        ArpTab        arpTab;
        AnalogTab     analogTab;
        EnvelopeTab   ampEnvTab, modEnvTab;
        LfoTab        lfo1Tab, lfo2Tab;
        MidiTab       midiTab;
        // Panels
        TabPanel     oscillatorPanel, filterPanel, modulatorPanel;
        EffectsPanel effectsPanel;
        ScopePanel   scopePanel;
        PresetPanel  presetPanel;
        // Bottom strip: keyboard, volume, theme switch, logo
        PaletteKeyboard keyboard;
        juce::Label     volumeLabel;
        Knob            volumeKnob;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> volumeAttachment;
        SegmentedControl clipSwitch; // output soft clipper
        ThemeButton     themeButton;
        juce::Image     logoImage;
        juce::Rectangle<int> stripBounds, logoBounds;
        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MainView)
};
