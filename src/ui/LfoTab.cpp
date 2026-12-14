#include "LfoTab.h"
#include "Style.h"
#include "Parameters.h"

LfoTab::LfoTab (int lfoIndex, juce::AudioProcessorValueTreeState& state)
    : apvts (state),
      waveID (ParamIDs::lfo (lfoIndex, ParamIDs::lfoWave)),
      syncID (ParamIDs::lfo (lfoIndex, ParamIDs::lfoSync)),
      depthKnob    (state, ParamIDs::lfo (lfoIndex, ParamIDs::lfoDepth),  "Depth"),
      hzKnob       (state, ParamIDs::lfo (lfoIndex, ParamIDs::lfoHz),     "Rate"),
      syncSwitch   (state, syncID, { "FREE", "SYNC" }),
      retrigSwitch (state, ParamIDs::lfo (lfoIndex, ParamIDs::lfoRetrig), { "RETRIG" }),
      rateSwitch   (state, ParamIDs::lfo (lfoIndex, ParamIDs::lfoRate)) { // labels: the choice names, 1/4 ... 1/64
    // Shape buttons: sine, saw, square, triangle, sample & hold
    for (int i = 0; i < numWaves; ++i) {
        waveButtons[i].onClick = [this, i] {
            if (auto* param = apvts.getParameter (waveID))
                param->setValueNotifyingHost (param->convertTo0to1 ((float) i));
            updateWaveButtons();
        };
        addAndMakeVisible (waveButtons[i]);
    }
    depthKnob.slider.setTooltip ("Scales the amount of both slots");
    depthKnob.setTextFormat ([] (double v) { return juce::String (juce::roundToInt (v * 100.0)) + " %"; },
                             [] (const juce::String& text) { return text.getDoubleValue() / 100.0; });
    hzKnob.setTextFormat ([] (double v) { return juce::String (v, v < 1.0 ? 2 : 1) + " Hz"; },
                          [] (const juce::String& text) { return text.getDoubleValue(); });
    syncSwitch.setTooltip ("Free: rate in Hz. Sync: rate in note values, following the host tempo.");
    retrigSwitch.setTooltip ("On: the LFO restarts on each note, separately for each voice");
    rateSwitch.setTooltip ("Rate in note values (1/4 = one beat)");
    Style::label (rateLabel, "Rate");
    for (auto* c : std::initializer_list<juce::Component*> { &depthKnob, &syncSwitch, &retrigSwitch })
        addAndMakeVisible (c);
    for (auto* c : std::initializer_list<juce::Component*> { &hzKnob, &rateSwitch, &rateLabel })
        addChildComponent (c);
    // Slots
    const int source = lfoIndex == 0 ? ModSource::lfo1 : ModSource::lfo2;
    for (int s = 0; s < ModSlots::count; ++s) {
        if (ModSlots::table[s].source != source)
            continue;
        const auto title = "SLOT " + juce::String (ModSlots::table[s].indexInSource + 1);
        slots.push_back (std::make_unique<ModSlotControl> (apvts, s, title));
        addAndMakeVisible (*slots.back());
    }
    syncSwitch.onChange = [this] (int) { updateRateControls(); };
    apvts.addParameterListener (waveID, this);
    updateWaveButtons();
    updateRateControls();
}

LfoTab::~LfoTab() {
    apvts.removeParameterListener (waveID, this);
}

void LfoTab::parameterChanged (const juce::String&, float) {
    juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<LfoTab> (this)] {
        if (safe != nullptr)
            safe->updateWaveButtons();
    });
}

void LfoTab::updateWaveButtons() {
    const int current = (int) apvts.getRawParameterValue (waveID)->load();
    for (int i = 0; i < numWaves; ++i)
        waveButtons[i].setSelected (i == current);
    repaint (previewBounds.getSmallestIntegerContainer());
}

// Synced: note-value segments. Free: Hz knob.
void LfoTab::updateRateControls() {
    const bool synced = syncSwitch.getSelectedIndex() == 1;
    rateSwitch.setVisible (synced);
    rateLabel.setVisible (synced);
    hzKnob.setVisible (!synced);
}

void LfoTab::paint (juce::Graphics& g) {
    // Larger picture of the current shape, with the gradient under the curve
    Style::displayBox (g, previewBounds);
    const int wave = juce::jlimit (0, numWaves - 1, (int) apvts.getRawParameterValue (waveID)->load());
    const auto curveArea = previewBounds.reduced (10.0f, 10.0f);
    Style::drawCurve (g, WaveButton::wavePath (curveArea, wavePictures[wave]), previewBounds.reduced (1.0f),
                      previewBounds.getBottom() - 1.0f);
}

void LfoTab::resized() {
    auto area = getLocalBounds().reduced (10, 8);
    // Left: shape buttons
    auto waveColumn = area.removeFromLeft (48);
    const int waveH = waveColumn.getHeight() / numWaves;
    for (auto& button : waveButtons)
        button.setBounds (waveColumn.removeFromTop (waveH).reduced (0, 2));
    area.removeFromLeft (10);
    // Right: slots
    auto slotColumn = area.removeFromRight (170);
    for (auto& slot : slots) {
        slot->setBounds (slotColumn.removeFromTop (ModSlotControl::preferredHeight));
        slotColumn.removeFromTop (8);
    }
    area.removeFromRight (12);
    // Middle: shape picture, free/sync and retrig, then depth and rate
    previewBounds = area.removeFromTop (area.getHeight() * 2 / 5).toFloat();
    area.removeFromTop (8);
    auto toggles = area.removeFromTop (24);
    syncSwitch.setBounds (toggles.removeFromLeft ((toggles.getWidth() - 8) * 3 / 5));
    toggles.removeFromLeft (8);
    retrigSwitch.setBounds (toggles);
    area.removeFromTop (6);
    depthKnob.setBounds (area.removeFromLeft (area.getWidth() / 3));
    area.removeFromLeft (6);
    // rate: knob (free) or note-value segments (synced), same place
    hzKnob.setBounds (area.withSizeKeepingCentre (juce::jmin (area.getWidth(), area.getHeight() + 16), area.getHeight()));
    auto rateArea = area.withSizeKeepingCentre (area.getWidth(), 16 + 4 + 24);
    rateLabel.setBounds (rateArea.removeFromTop (16));
    rateArea.removeFromTop (4);
    rateSwitch.setBounds (rateArea);
}
