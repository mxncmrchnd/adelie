#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "Style.h"

// A rotary knob with its label underneath, attached to one parameter
class LabelledKnob : public juce::Component {
    public:
        LabelledKnob (juce::AudioProcessorValueTreeState& state, const juce::String& paramID, const juce::String& labelText) {
            Style::knob (slider);
            Style::label (label, labelText);
            addAndMakeVisible (slider);
            addAndMakeVisible (label);
            attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (state, paramID, slider);
        }
        // Custom value text. Call after construction (the attachment sets its own text functions).
        void setTextFormat (std::function<juce::String (double)> toText,
                            std::function<double (const juce::String&)> fromText = nullptr) {
            slider.textFromValueFunction = std::move (toText);
            if (fromText != nullptr)
                slider.valueFromTextFunction = std::move (fromText);
            slider.updateText();
        }
        void resized() override {
            auto area = getLocalBounds();
            label.setBounds (area.removeFromBottom (16));
            slider.setBounds (area);
        }
        juce::Slider slider;
        juce::Label  label;
    private:
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LabelledKnob)
};

// A dropdown with its label underneath, attached to a choice parameter (items come from the parameter)
class LabelledChoice : public juce::Component {
    public:
        LabelledChoice (juce::AudioProcessorValueTreeState& state, const juce::String& paramID, const juce::String& labelText) {
            if (auto* choice = dynamic_cast<juce::AudioParameterChoice*> (state.getParameter (paramID)))
                box.addItemList (choice->choices, 1); // items must exist before the attachment
            box.setColour (juce::ComboBox::backgroundColourId, Style::darkBtn());
            box.setColour (juce::ComboBox::textColourId,       Style::grey());
            box.setColour (juce::ComboBox::outlineColourId,    Style::border());
            box.setColour (juce::ComboBox::arrowColourId,      Style::grey());
            Style::label (label, labelText);
            addAndMakeVisible (box);
            addAndMakeVisible (label);
            attachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (state, paramID, box);
        }
        void resized() override {
            auto area = getLocalBounds();
            label.setBounds (area.removeFromBottom (16));
            box.setBounds (area.withSizeKeepingCentre (area.getWidth(), juce::jmin (area.getHeight(), 24)));
        }
        juce::ComboBox box;
        juce::Label    label;
    private:
        std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> attachment;
        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LabelledChoice)
};

// An on/off button attached to a bool parameter
class AttachedToggle : public juce::Component {
    public:
        AttachedToggle (juce::AudioProcessorValueTreeState& state, const juce::String& paramID, const juce::String& text) {
            Style::toggleButton (button, text);
            addAndMakeVisible (button);
            attachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (state, paramID, button);
        }
        void resized() override { button.setBounds (getLocalBounds()); }
        juce::TextButton button;
    private:
        std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> attachment;
        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AttachedToggle)
};
