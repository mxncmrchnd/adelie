#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "Style.h"

// Wraps a text-to-value function so that a decimal comma works like a point ("3,5" = 3.5)
inline std::function<double (const juce::String&)> acceptDecimalComma (std::function<double (const juce::String&)> parser) {
    return [parser = std::move (parser)] (const juce::String& text) { return parser (text.replaceCharacter (',', '.')); };
}

// A slider that ignores right-clicks: no value change, and no empty gesture sent to the host
class LeftClickSlider : public juce::Slider {
    public:
        void mouseDown (const juce::MouseEvent& e) override {
            dragging = !e.mods.isPopupMenu();
            if (dragging)
                juce::Slider::mouseDown (e); // starts the gesture
        }
        void mouseDrag (const juce::MouseEvent& e) override {
            if (dragging)
                juce::Slider::mouseDrag (e);
        }
        void mouseUp (const juce::MouseEvent& e) override {
            if (dragging)
                juce::Slider::mouseUp (e);
            dragging = false;
        }
        void mouseDoubleClick (const juce::MouseEvent& e) override {
            if (!e.mods.isPopupMenu())
                juce::Slider::mouseDoubleClick (e);
        }
    protected:
        bool dragging = false; // between a left press and its release
};

// Rotary knob: vertical drag, about 150 px for the full range, Shift for fine (x10).
// Double-click returns to the default (set by Style::resetOnDoubleClick).
class Knob : public LeftClickSlider {
    public:
        Knob() { Style::knob (*this); }
        void mouseDown (const juce::MouseEvent& e) override {
            LeftClickSlider::mouseDown (e);
            lastDragY = e.position.y;
            dragProportion = valueToProportionOfLength (getValue());
        }
        void mouseDrag (const juce::MouseEvent& e) override {
            if (!isEnabled() || !dragging)
                return;
            const double pixelsForFullRange = e.mods.isShiftDown() ? 1500.0 : 150.0;
            dragProportion = juce::jlimit (0.0, 1.0, dragProportion + (double) (lastDragY - e.position.y) / pixelsForFullRange);
            lastDragY = e.position.y;
            setValue (proportionOfLengthToValue (dragProportion), juce::sendNotificationSync);
        }
    private:
        float  lastDragY = 0.0f;
        double dragProportion = 0.0;
        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Knob)
};

// A knob with its label above and its value below, attached to one parameter.
// The knob is always Style::knobSize, centred in the component (smaller only if the component is too short).
class LabelledKnob : public juce::Component {
    public:
        LabelledKnob (juce::AudioProcessorValueTreeState& state, const juce::String& paramID, const juce::String& labelText) {
            Style::label (label, labelText);
            addAndMakeVisible (slider);
            addAndMakeVisible (label);
            attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (state, paramID, slider);
            slider.valueFromTextFunction = acceptDecimalComma (slider.valueFromTextFunction); // set by the attachment
            Style::resetOnDoubleClick (slider, state.getParameter (paramID));
        }
        // Custom value text. Call after construction (the attachment sets its own text functions).
        void setTextFormat (std::function<juce::String (double)> toText,
                            std::function<double (const juce::String&)> fromText = nullptr) {
            slider.textFromValueFunction = std::move (toText);
            if (fromText != nullptr)
                slider.valueFromTextFunction = acceptDecimalComma (std::move (fromText));
            slider.updateText();
        }
        void resized() override {
            auto area = getLocalBounds().withSizeKeepingCentre (getWidth(), juce::jmin (getHeight(), preferredHeight));
            label.setBounds (area.removeFromTop (labelHeight));
            area.removeFromTop (labelGap);
            slider.setBounds (area); // full width for the value text; the knob is drawn at the height left
        }
        static constexpr int labelHeight = 17, labelGap = 2;
        static constexpr int preferredHeight = labelHeight + labelGap + Style::knobSize + Style::knobValueHeight;
        Knob        slider;
        juce::Label label;
    private:
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LabelledKnob)
};

// A dropdown with its label above, attached to a choice parameter (items come from the parameter)
class LabelledChoice : public juce::Component {
    public:
        LabelledChoice (juce::AudioProcessorValueTreeState& state, const juce::String& paramID, const juce::String& labelText) {
            if (auto* choice = dynamic_cast<juce::AudioParameterChoice*> (state.getParameter (paramID)))
                box.addItemList (choice->choices, 1); // items must exist before the attachment
            Style::comboBox (box);
            Style::label (label, labelText);
            addAndMakeVisible (box);
            addAndMakeVisible (label);
            attachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (state, paramID, box);
        }
        void resized() override {
            auto area = getLocalBounds();
            label.setBounds (area.removeFromTop (16));
            box.setBounds (area.withSizeKeepingCentre (area.getWidth(), juce::jmin (area.getHeight(), 24)));
        }
        static constexpr int preferredHeight = 44;
        juce::ComboBox box;
        juce::Label    label;
    private:
        std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> attachment;
        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LabelledChoice)
};

// A short explanation in the muted colour, wrapped over as many lines as fit
class Caption : public juce::Component {
    public:
        explicit Caption (juce::String captionText = {}) : text (std::move (captionText)) {
            setInterceptsMouseClicks (false, false);
        }
        void paint (juce::Graphics& g) override {
            g.setColour (Style::colours().textMuted);
            g.setFont (Style::font (fontSize));
            g.drawFittedText (text, getLocalBounds(), juce::Justification::centredTop,
                              juce::jmax (1, (int) ((float) getHeight() / lineHeight)), 1.0f);
        }
        static constexpr float fontSize = 12.0f, lineHeight = 15.0f;
    private:
        juce::String text;
        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Caption)
};

// Pill-shaped segmented control attached to a bool or choice parameter.
// - Bool with one label: a single segment, lit (accent) when on; a click toggles it.
// - Bool with two labels: off / on segments.
// - Choice: one segment per choice (labels from the parameter, or given).
class SegmentedControl : public juce::Component,
                         public juce::SettableTooltipClient {
    public:
        SegmentedControl (juce::AudioProcessorValueTreeState& state, const juce::String& paramID,
                          juce::StringArray segmentLabels = {});
        void paint (juce::Graphics& g) override;
        void mouseDown (const juce::MouseEvent& e) override;
        void mouseMove (const juce::MouseEvent& e) override;
        void mouseExit (const juce::MouseEvent&) override;
        int  getSelectedIndex() const { return selected; }
        std::function<void (int)> onChange; // after the parameter changed (index)

    private:
        int  segmentAt (juce::Point<float> position) const;
        bool isSingleToggle() const { return labels.size() == 1; }

        juce::RangedAudioParameter* parameter = nullptr;
        juce::StringArray labels;
        std::unique_ptr<juce::ParameterAttachment> attachment;
        int selected = 0;   // segment index (single toggle: 1 = on)
        int hovered  = -1;
        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SegmentedControl)
};
