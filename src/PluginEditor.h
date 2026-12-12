#pragma once
#include "PluginProcessor.h"
#include <juce_audio_utils/juce_audio_utils.h>

// Keyboard display
class NoTextKeyboard : public juce::MidiKeyboardComponent {
    public:
        using juce::MidiKeyboardComponent::MidiKeyboardComponent;
        juce::String getWhiteNoteText (int /*midiNoteNumber*/) override {
            return {};
        }
};

// Waveform buttons
class WaveButton : public juce::Component {
    public:
        std::function<void()> onClick;
        WaveButton (int waveIndex_) : waveIndex (waveIndex_) {}
        void setSelected (bool s) { selected = s; repaint(); }
        bool isSelected()  const  { return selected; }
        void paint (juce::Graphics& g) override;
        void mouseUp (const juce::MouseEvent&) override { if (onClick) onClick(); }
        static void drawWavePreview (juce::Graphics& g, juce::Rectangle<float> bounds, int waveType);
    private:
        int  waveIndex;
        bool selected = false;
        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (WaveButton)
};

// Oscillator strip
class OscillatorStrip : public juce::Component,
                        private juce::AudioProcessorValueTreeState::Listener {
    public:
        OscillatorStrip (int oscIndex, AdelieAudioProcessor& p);
        ~OscillatorStrip() override;
        void paint  (juce::Graphics& g) override;
        void resized() override;
    private:
        void parameterChanged (const juce::String& paramID, float) override;
        void updateWaveButtons();
        int  oscIndex;
        AdelieAudioProcessor& processorRef;
        juce::String idPrefix;
        juce::TextButton enableButton;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> enableAttachment;
        static constexpr int numWaves = 5;
        WaveButton waveButtons[5] = { WaveButton(0), WaveButton(1), WaveButton(2), WaveButton(3), WaveButton(4) };
        juce::Slider volumeKnob, pitchKnob, detuneKnob, voicesKnob, spreadKnob;
        juce::Label  volumeLabel, pitchLabel, detuneLabel, voicesLabel, spreadLabel;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>
            volumeAttachment, pitchAttachment, detuneAttachment, voicesAttachment, spreadAttachment;
        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (OscillatorStrip)
};

// ADSR curve
class ADSRDisplay : public juce::Component,
                    private juce::AudioProcessorValueTreeState::Listener {
    public:
        ADSRDisplay (juce::AudioProcessorValueTreeState& apvts);
        ~ADSRDisplay() override;
        void paint (juce::Graphics& g) override;
    private:
        void parameterChanged (const juce::String&, float) override;
        juce::AudioProcessorValueTreeState& apvts;
        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ADSRDisplay)
};

// LFO section
class LFOSection : public juce::Component,
                   private juce::AudioProcessorValueTreeState::Listener {
    public:
        LFOSection (const juce::String& prefix, const juce::String& title, AdelieAudioProcessor& p);
        ~LFOSection() override;
        void paint  (juce::Graphics& g) override;
        void resized() override;
    private:
        void parameterChanged (const juce::String& paramID, float) override;
        void updateWaveButtons();
        void updateRateButtons();
        juce::String prefix;
        juce::String title;
        AdelieAudioProcessor& processorRef;
        static constexpr int numLFOWaves = 3;
        WaveButton lfoWaveButtons[3] = { WaveButton(0), WaveButton(1), WaveButton(2) };
        juce::Slider depthKnob;
        juce::Label  depthLabel;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> depthAttachment;
        static constexpr int numRateButtons = 5;
        juce::TextButton rateButtons[5];
        const juce::String rateLabels[5] = { "1/4", "1/8", "1/16", "1/32", "1/64" };
        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LFOSection)
};

// Filter frequency display
class FilterDisplay : public juce::Component,
                      private juce::AudioProcessorValueTreeState::Listener {
    public:
        FilterDisplay (juce::AudioProcessorValueTreeState& apvts);
        ~FilterDisplay() override;
        void paint (juce::Graphics& g) override;
    private:
        void parameterChanged (const juce::String&, float) override;
        juce::AudioProcessorValueTreeState& apvts;

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (FilterDisplay)
};

// Main editor
class AdelieAudioProcessorEditor final : public juce::AudioProcessorEditor,
                                          private juce::Timer {
    public:
        explicit AdelieAudioProcessorEditor (AdelieAudioProcessor&);
        ~AdelieAudioProcessorEditor() override;
        void paint  (juce::Graphics&) override;
        void resized() override;
    private:
        void timerCallback() override;
        AdelieAudioProcessor& processorRef;
        // Oscillator strips
        OscillatorStrip osc1Strip, osc2Strip, osc3Strip;
        // ADSR
        ADSRDisplay adsrDisplay;
        juce::Slider attackKnob, decayKnob, sustainKnob, releaseKnob;
        juce::Label  attackLabel, decayLabel, sustainLabel, releaseLabel;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>
            attackAttachment, decayAttachment, sustainAttachment, releaseAttachment;
        // LFOs
        LFOSection lfoAmpSection, lfoPitchSection;
        // Filters
        FilterDisplay filterDisplay;
        juce::TextButton lpEnabledButton, hpEnabledButton;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>
            lpEnabledAttachment, hpEnabledAttachment;
        juce::TextButton lpSlopeButton, hpSlopeButton; // on = 24 dB/oct
        std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>
            lpSlopeAttachment, hpSlopeAttachment;
        juce::Slider lpCutoffKnob, hpCutoffKnob, lpResKnob, hpResKnob;
        juce::Label  lpLabel, hpLabel;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>
            lpCutoffAttachment, hpCutoffAttachment, lpResAttachment, hpResAttachment;
        NoTextKeyboard keyboardComponent;
        // Poly / Mono + Glide
        juce::TextButton polyButton, monoButton;
        juce::Label modeLabel;
        juce::Slider glideSlider;
        juce::Label glideLabel;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> glideAttachment;
        // Master volume slider
        juce::Slider masterVolSlider;
        juce::Label  masterVolLabel;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> masterVolAttachment;
        // logo
        juce::Image logoImage;
    juce::Rectangle<int> logoBounds;
        void updateMonoButtons();
        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AdelieAudioProcessorEditor)
};