#include "LfoTab.h"
#include "Style.h"

LfoTab::LfoTab (const juce::String& prefix, juce::AudioProcessorValueTreeState& state)
    : apvts (state), waveID (prefix + "_wave"), depthID (prefix + "_depth"), rateID (prefix + "_rate") {
    // Shape buttons
    for (int i = 0; i < numWaves; ++i) {
        waveButtons[i].onClick = [this, i] {
            if (auto* param = apvts.getParameter (waveID))
                param->setValueNotifyingHost (param->convertTo0to1 ((float) i));
            updateWaveButtons();
        };
        addAndMakeVisible (waveButtons[i]);
    }
    // Depth
    Style::knob (depthKnob);
    addAndMakeVisible (depthKnob);
    Style::label (depthLabel, "Depth");
    addAndMakeVisible (depthLabel);
    depthAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (apvts, depthID, depthKnob);
    // Rate buttons. Labels are note values; the parameter's choice names (1/1..1/16 in beats)
    // are fixed until the UI rework (see CLAUDE.md).
    const char* rateNames[numRates] = { "1/4", "1/8", "1/16", "1/32", "1/64" };
    Style::label (rateLabel, "Rate");
    addAndMakeVisible (rateLabel);
    for (int i = 0; i < numRates; ++i) {
        Style::rateButton (rateButtons[i], rateNames[i]);
        rateButtons[i].onClick = [this, i] {
            if (auto* param = apvts.getParameter (rateID))
                param->setValueNotifyingHost (param->convertTo0to1 ((float) i));
            updateRateButtons();
        };
        addAndMakeVisible (rateButtons[i]);
    }
    apvts.addParameterListener (waveID, this);
    apvts.addParameterListener (rateID, this);
    updateWaveButtons();
    updateRateButtons();
}

LfoTab::~LfoTab() {
    apvts.removeParameterListener (waveID, this);
    apvts.removeParameterListener (rateID, this);
}

void LfoTab::parameterChanged (const juce::String&, float) {
    juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<LfoTab> (this)] {
        if (safe == nullptr)
            return;
        safe->updateWaveButtons();
        safe->updateRateButtons();
        safe->repaint();
    });
}

void LfoTab::updateWaveButtons() {
    const int current = (int) apvts.getRawParameterValue (waveID)->load();
    for (int i = 0; i < numWaves; ++i)
        waveButtons[i].setSelected (i == current);
    repaint (previewBounds.getSmallestIntegerContainer());
}

void LfoTab::updateRateButtons() {
    const int current = (int) apvts.getRawParameterValue (rateID)->load();
    for (int i = 0; i < numRates; ++i) {
        const bool selected = (i == current);
        rateButtons[i].setColour (juce::TextButton::buttonColourId,  selected ? Style::activeBtn() : Style::darkBtn());
        rateButtons[i].setColour (juce::TextButton::textColourOffId, selected ? Style::grey() : Style::dimGrey());
    }
}

void LfoTab::paint (juce::Graphics& g) {
    // Larger picture of the current shape
    Style::displayBox (g, previewBounds);
    const int wave = juce::jlimit (0, numWaves - 1, (int) apvts.getRawParameterValue (waveID)->load());
    g.setColour (Style::grey());
    WaveButton::drawWavePreview (g, previewBounds.reduced (8.0f, 8.0f), wavePictures[wave]);
}

void LfoTab::resized() {
    auto area = getLocalBounds().reduced (8);
    // Left: shape buttons
    auto waveColumn = area.removeFromLeft (area.getWidth() / 4);
    const int waveH = waveColumn.getHeight() / numWaves;
    for (auto& button : waveButtons)
        button.setBounds (waveColumn.removeFromTop (waveH).reduced (2));
    area.removeFromLeft (8);
    // Right: rate buttons
    auto rateColumn = area.removeFromRight (70);
    rateLabel.setBounds (rateColumn.removeFromTop (16));
    const int rateH = rateColumn.getHeight() / numRates;
    for (auto& button : rateButtons)
        button.setBounds (rateColumn.removeFromTop (rateH).reduced (2));
    area.removeFromRight (8);
    // Middle: shape picture on top, depth knob below
    previewBounds = area.removeFromTop (area.getHeight() / 2).toFloat().reduced (2.0f);
    area.removeFromTop (4);
    depthLabel.setBounds (area.removeFromBottom (16));
    depthKnob.setBounds (area);
}
