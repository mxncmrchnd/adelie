#include "OscillatorTab.h"
#include "Style.h"
#include "Parameters.h"

OscillatorTab::OscillatorTab (int oscIndex, juce::AudioProcessorValueTreeState& state)
    : apvts (state), waveParamID (ParamIDs::osc (oscIndex, ParamIDs::oscWave)) {
    using namespace ParamIDs;
    // On/off
    Style::toggleButton (enableButton, "ON");
    addAndMakeVisible (enableButton);
    enableAttachment = std::make_unique<ButtonAttachment> (apvts, osc (oscIndex, oscEnabled), enableButton);
    // Wave buttons
    for (int w = 0; w < numWaves; ++w) {
        waveButtons[w].onClick = [this, w] {
            if (auto* param = apvts.getParameter (waveParamID))
                param->setValueNotifyingHost (param->convertTo0to1 ((float) w));
            updateWaveButtons();
        };
        addAndMakeVisible (waveButtons[w]);
    }
    // Knobs
    Style::knob (volumeKnob);
    Style::knob (pitchKnob);
    Style::knob (detuneKnob);
    Style::knob (spreadKnob);
    Style::knob (voicesKnob);
    voicesKnob.setSliderStyle (juce::Slider::LinearHorizontal);
    voicesKnob.setTextBoxStyle (juce::Slider::TextBoxLeft, false, 24, 16);
    voicesKnob.setColour (juce::Slider::trackColourId, Style::grey());
    for (auto* knob : { &volumeKnob, &pitchKnob, &detuneKnob, &voicesKnob, &spreadKnob })
        addAndMakeVisible (knob);
    Style::label (volumeLabel, "Volume");
    Style::label (pitchLabel,  "Pitch");
    Style::label (detuneLabel, "Detune");
    Style::label (voicesLabel, "Unison");
    Style::label (spreadLabel, "Spread");
    for (auto* label : { &volumeLabel, &pitchLabel, &detuneLabel, &voicesLabel, &spreadLabel })
        addAndMakeVisible (label);
    volumeAttachment = std::make_unique<SliderAttachment> (apvts, osc (oscIndex, oscVolume), volumeKnob);
    pitchAttachment  = std::make_unique<SliderAttachment> (apvts, osc (oscIndex, oscPitch),  pitchKnob);
    detuneAttachment = std::make_unique<SliderAttachment> (apvts, osc (oscIndex, oscDetune), detuneKnob);
    voicesAttachment = std::make_unique<SliderAttachment> (apvts, osc (oscIndex, oscVoices), voicesKnob);
    spreadAttachment = std::make_unique<SliderAttachment> (apvts, osc (oscIndex, oscSpread), spreadKnob);
    apvts.addParameterListener (waveParamID, this);
    updateWaveButtons();
}

OscillatorTab::~OscillatorTab() {
    apvts.removeParameterListener (waveParamID, this);
}

void OscillatorTab::parameterChanged (const juce::String&, float) {
    // may be called from the audio thread: update the buttons on the message thread
    juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<OscillatorTab> (this)] {
        if (safe != nullptr)
            safe->updateWaveButtons();
    });
}

void OscillatorTab::updateWaveButtons() {
    const int current = (int) apvts.getRawParameterValue (waveParamID)->load();
    for (int i = 0; i < numWaves; ++i)
        waveButtons[i].setSelected (i == current);
}

void OscillatorTab::resized() {
    auto area = getLocalBounds().reduced (8);
    // Top row: on/off + wave buttons
    auto topRow = area.removeFromTop (40);
    enableButton.setBounds (topRow.removeFromLeft (44).reduced (2, 6));
    topRow.removeFromLeft (8);
    const int waveW = topRow.getWidth() / numWaves;
    for (auto& button : waveButtons)
        button.setBounds (topRow.removeFromLeft (waveW).reduced (2));
    area.removeFromTop (10);
    // Knob row: volume, pitch, detune, unison, spread
    auto row = area.removeFromTop (juce::jmin (area.getHeight(), 110));
    const int colW = row.getWidth() / 5;
    auto place = [] (juce::Rectangle<int> column, juce::Component& control, juce::Label& label) {
        label.setBounds (column.removeFromBottom (16));
        control.setBounds (column);
    };
    place (row.removeFromLeft (colW), volumeKnob, volumeLabel);
    place (row.removeFromLeft (colW), pitchKnob,  pitchLabel);
    place (row.removeFromLeft (colW), detuneKnob, detuneLabel);
    auto voicesColumn = row.removeFromLeft (colW);
    voicesLabel.setBounds (voicesColumn.removeFromBottom (16));
    voicesKnob.setBounds (voicesColumn.withSizeKeepingCentre (voicesColumn.getWidth(), 24));
    place (row, spreadKnob, spreadLabel);
}
