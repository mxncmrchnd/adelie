#include "LfoTab.h"
#include "Style.h"
#include "Parameters.h"

LfoTab::LfoTab (int lfoIndex, juce::AudioProcessorValueTreeState& state)
    : apvts (state),
      waveID   (ParamIDs::lfo (lfoIndex, ParamIDs::lfoWave)),
      depthID  (ParamIDs::lfo (lfoIndex, ParamIDs::lfoDepth)),
      rateID   (ParamIDs::lfo (lfoIndex, ParamIDs::lfoRate)),
      syncID   (ParamIDs::lfo (lfoIndex, ParamIDs::lfoSync)),
      hzID     (ParamIDs::lfo (lfoIndex, ParamIDs::lfoHz)),
      retrigID (ParamIDs::lfo (lfoIndex, ParamIDs::lfoRetrig)) {
    // Shape buttons: sine, saw, square, triangle, sample & hold
    for (int i = 0; i < numWaves; ++i) {
        waveButtons[i].onClick = [this, i] {
            if (auto* param = apvts.getParameter (waveID))
                param->setValueNotifyingHost (param->convertTo0to1 ((float) i));
            updateWaveButtons();
        };
        addAndMakeVisible (waveButtons[i]);
    }
    // Depth: scales the amounts of both slots
    Style::knob (depthKnob);
    Style::label (depthLabel, "Depth");
    depthKnob.setTooltip ("Scales the amount of both slots");
    addAndMakeVisible (depthKnob);
    addAndMakeVisible (depthLabel);
    depthAttachment = std::make_unique<SliderAttachment> (apvts, depthID, depthKnob);
    depthKnob.textFromValueFunction = [] (double v) { return juce::String (juce::roundToInt (v * 100.0)) + " %"; };
    depthKnob.valueFromTextFunction = [] (const juce::String& text) { return text.getDoubleValue() / 100.0; };
    depthKnob.updateText();
    // Sync and retrigger
    Style::toggleButton (syncButton, "SYNC");
    syncButton.setTooltip ("Lit: rate in note values, following the host tempo. Dim: free rate in Hz.");
    Style::toggleButton (retrigButton, "RETRIG");
    retrigButton.setTooltip ("Lit: the LFO restarts on each note, separately for each voice");
    addAndMakeVisible (syncButton);
    addAndMakeVisible (retrigButton);
    syncAttachment   = std::make_unique<ButtonAttachment> (apvts, syncID,   syncButton);
    retrigAttachment = std::make_unique<ButtonAttachment> (apvts, retrigID, retrigButton);
    // Synced rate buttons. Labels are note values; the parameter's choice names (1/1..1/16 in beats)
    // are fixed until the UI rework (see CLAUDE.md).
    const char* rateNames[numRates] = { "1/4", "1/8", "1/16", "1/32", "1/64" };
    Style::label (rateLabel, "Rate");
    addAndMakeVisible (rateLabel);
    for (int i = 0; i < numRates; ++i) {
        Style::rateButton (rateButtons[i], rateNames[i]);
        rateButtons[i].onClick = [this, i] {
            if (auto* param = apvts.getParameter (rateID))
                param->setValueNotifyingHost (param->convertTo0to1 ((float) i));
            updateRateControls();
        };
        addChildComponent (rateButtons[i]);
    }
    // Free rate
    Style::knob (hzKnob);
    Style::label (hzLabel, "Rate");
    addChildComponent (hzKnob);
    addChildComponent (hzLabel);
    hzAttachment = std::make_unique<SliderAttachment> (apvts, hzID, hzKnob);
    hzKnob.textFromValueFunction = [] (double v) { return juce::String (v, v < 1.0 ? 2 : 1) + " Hz"; };
    hzKnob.valueFromTextFunction = [] (const juce::String& text) { return text.getDoubleValue(); };
    hzKnob.updateText();
    // Slots
    const int source = lfoIndex == 0 ? ModSource::lfo1 : ModSource::lfo2;
    for (int s = 0; s < ModSlots::count; ++s) {
        if (ModSlots::table[s].source != source)
            continue;
        const auto title = "SLOT " + juce::String (ModSlots::table[s].indexInSource + 1);
        slots.push_back (std::make_unique<ModSlotControl> (apvts, s, title));
        addAndMakeVisible (*slots.back());
    }
    for (auto* id : { &waveID, &rateID, &syncID })
        apvts.addParameterListener (*id, this);
    updateWaveButtons();
    updateRateControls();
}

LfoTab::~LfoTab() {
    for (auto* id : { &waveID, &rateID, &syncID })
        apvts.removeParameterListener (*id, this);
}

void LfoTab::parameterChanged (const juce::String&, float) {
    juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<LfoTab> (this)] {
        if (safe == nullptr)
            return;
        safe->updateWaveButtons();
        safe->updateRateControls();
        safe->repaint();
    });
}

void LfoTab::updateWaveButtons() {
    const int current = (int) apvts.getRawParameterValue (waveID)->load();
    for (int i = 0; i < numWaves; ++i)
        waveButtons[i].setSelected (i == current);
    repaint (previewBounds.getSmallestIntegerContainer());
}

// Synced: rate buttons. Free: Hz knob.
void LfoTab::updateRateControls() {
    const bool synced  = apvts.getRawParameterValue (syncID)->load() > 0.5f;
    const int  current = (int) apvts.getRawParameterValue (rateID)->load();
    for (int i = 0; i < numRates; ++i) {
        const bool selected = (i == current);
        rateButtons[i].setColour (juce::TextButton::buttonColourId,  selected ? Style::activeBtn() : Style::darkBtn());
        rateButtons[i].setColour (juce::TextButton::textColourOffId, selected ? Style::grey() : Style::dimGrey());
        rateButtons[i].setVisible (synced);
    }
    rateLabel.setVisible (synced);
    hzKnob.setVisible (!synced);
    hzLabel.setVisible (!synced);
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
    auto waveColumn = area.removeFromLeft (52);
    const int waveH = waveColumn.getHeight() / numWaves;
    for (auto& button : waveButtons)
        button.setBounds (waveColumn.removeFromTop (waveH).reduced (2));
    area.removeFromLeft (8);
    // Right: slots
    auto slotColumn = area.removeFromRight (170);
    for (auto& slot : slots) {
        slot->setBounds (slotColumn.removeFromTop (ModSlotControl::preferredHeight));
        slotColumn.removeFromTop (8);
    }
    area.removeFromRight (10);
    // Middle: shape picture, sync/retrig, then depth and rate
    previewBounds = area.removeFromTop (area.getHeight() * 2 / 5).toFloat().reduced (2.0f);
    area.removeFromTop (4);
    auto toggles = area.removeFromTop (24);
    syncButton.setBounds (toggles.removeFromLeft (toggles.getWidth() / 2).reduced (2, 0));
    retrigButton.setBounds (toggles.reduced (2, 0));
    area.removeFromTop (4);
    auto depthArea = area.removeFromLeft (area.getWidth() / 2);
    depthLabel.setBounds (depthArea.removeFromBottom (16));
    depthKnob.setBounds (depthArea);
    // rate: buttons in two rows (synced) or a knob (free), same place
    auto rateArea = area;
    hzLabel.setBounds (rateArea.removeFromBottom (16));
    hzKnob.setBounds (rateArea);
    auto buttonsArea = area;
    rateLabel.setBounds (buttonsArea.removeFromBottom (16));
    const int rowH = juce::jmin (26, buttonsArea.getHeight() / 3);
    auto rows = buttonsArea.withSizeKeepingCentre (buttonsArea.getWidth(), rowH * 3);
    for (int i = 0; i < numRates; ++i) {
        // 2 + 2 + 1 layout over three rows
        const int row = i / 2, col = i % 2;
        const int colW = rows.getWidth() / 2;
        juce::Rectangle<int> cell (rows.getX() + col * colW, rows.getY() + row * rowH, colW, rowH);
        if (i == numRates - 1)
            cell = cell.withWidth (rows.getWidth()); // last one spans both columns
        rateButtons[i].setBounds (cell.reduced (2));
    }
}
