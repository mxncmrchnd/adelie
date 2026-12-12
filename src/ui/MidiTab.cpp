#include "MidiTab.h"
#include "Parameters.h"

MidiTab::MidiTab (juce::AudioProcessorValueTreeState& state)
    : velocityKnob (state, ParamIDs::velocityToAmp, "Velocity > Amp"),
      bendKnob     (state, ParamIDs::bendRange,     "Bend Range") {
    velocityKnob.setTextFormat ([] (double v) { return juce::String (juce::roundToInt (v * 100.0)) + " %"; },
                                [] (const juce::String& text) { return text.getDoubleValue() / 100.0; });
    velocityKnob.slider.setTooltip ("How much the velocity sets the level. 0 %: every note at full level.");
    bendKnob.setTextFormat ([] (double v) { return juce::String (juce::roundToInt (v)) + " st"; },
                            [] (const juce::String& text) { return text.getDoubleValue(); });
    bendKnob.slider.setTooltip ("Pitch bend range, in semitones up and down");
    addAndMakeVisible (velocityKnob);
    addAndMakeVisible (bendKnob);
    for (int source : { (int) ModSource::modWheel, (int) ModSource::velocity, (int) ModSource::aftertouch }) {
        const int slot = ModSlots::find (source, 0);
        const char* title = source == ModSource::modWheel ? "MOD WHEEL"
                          : source == ModSource::velocity ? "VELOCITY" : "AFTERTOUCH";
        slots.push_back (std::make_unique<ModSlotControl> (state, slot, title));
        addAndMakeVisible (*slots.back());
    }
}

void MidiTab::resized() {
    auto area = getLocalBounds().reduced (8);
    // Bottom: one slot per source, side by side
    auto slotRow = area.removeFromBottom (ModSlotControl::preferredHeight);
    const int slotW = (slotRow.getWidth() - 2 * 10) / 3;
    for (auto& slot : slots) {
        slot->setBounds (slotRow.removeFromLeft (slotW));
        slotRow.removeFromLeft (10);
    }
    area.removeFromBottom (10);
    // Top: the two knobs
    auto knobs = area.withSizeKeepingCentre (juce::jmin (area.getWidth(), 240), area.getHeight());
    velocityKnob.setBounds (knobs.removeFromLeft (knobs.getWidth() / 2).reduced (6, 0));
    bendKnob.setBounds (knobs.reduced (6, 0));
}
