#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "Controls.h"
#include "Style.h"
#include "Parameters.h"

// One modulation slot: a title, a destination dropdown and a bipolar amount (-100..+100 %).
// Double-click the amount to reset it to 0.
class ModSlotControl : public juce::Component {
    public:
        ModSlotControl (juce::AudioProcessorValueTreeState& state, int slotIndex, const juce::String& title) {
            Style::groupTitle (titleLabel, title);
            titleLabel.setJustificationType (juce::Justification::centredLeft);
            addAndMakeVisible (titleLabel);
            if (auto* choice = dynamic_cast<juce::AudioParameterChoice*> (state.getParameter (ParamIDs::slotDest (slotIndex))))
                destBox.addItemList (choice->choices, 1); // items must exist before the attachment
            Style::comboBox (destBox);
            destBox.setTooltip ("Destination of this modulation");
            addAndMakeVisible (destBox);
            Style::horizontalSlider (amountSlider);
            amountSlider.setDoubleClickReturnValue (true, 0.0);
            amountSlider.setTooltip ("Modulation amount (negative inverts it). Double-click to reset.");
            addAndMakeVisible (amountSlider);
            destAttachment   = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (
                state, ParamIDs::slotDest (slotIndex), destBox);
            amountAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
                state, ParamIDs::slotAmount (slotIndex), amountSlider);
            // after the attachment, which sets its own text functions
            amountSlider.textFromValueFunction = [] (double v) {
                const int percent = juce::roundToInt (v * 100.0);
                return (percent > 0 ? "+" : "") + juce::String (percent) + " %";
            };
            amountSlider.valueFromTextFunction = acceptDecimalComma ([] (const juce::String& text) { return text.getDoubleValue() / 100.0; });
            amountSlider.updateText();
        }
        void resized() override {
            auto area = getLocalBounds();
            titleLabel.setBounds (area.removeFromTop (16));
            destBox.setBounds (area.removeFromTop (22));
            area.removeFromTop (2);
            amountSlider.setBounds (area.removeFromTop (22));
        }
        static constexpr int preferredHeight = 62;

    private:
        juce::Label    titleLabel;
        juce::ComboBox destBox;
        LeftClickSlider amountSlider;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> destAttachment;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>   amountAttachment;
        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ModSlotControl)
};
