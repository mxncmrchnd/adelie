#include "ui/ArpTab.h"
#include "Parameters.h"

ArpTab::ArpTab (juce::AudioProcessorValueTreeState& state)
    : onToggle    (state, ParamIDs::arpOn,      "ON"),
      latchToggle (state, ParamIDs::arpLatch,   "LATCH"),
      modeChoice  (state, ParamIDs::arpMode,    "Mode"),
      rateChoice  (state, ParamIDs::arpRate,    "Rate"),
      octavesKnob (state, ParamIDs::arpOctaves, "Octaves"),
      gateKnob    (state, ParamIDs::arpGate,    "Gate") {
    onToggle.button.setTooltip ("Arpeggiator on/off. Held keys are played one at a time, in time with the host.");
    latchToggle.button.setTooltip ("Lit: the pattern keeps playing after the keys are released. "
                                   "A new chord replaces it.");
    modeChoice.box.setTooltip ("Order of the notes: up, down, up and down, random, or the order they were played");
    rateChoice.box.setTooltip ("Length of a step (T = triplet), at the host tempo");
    octavesKnob.setTextFormat ([] (double v) { return juce::String (juce::roundToInt (v)); },
                               [] (const juce::String& text) { return text.getDoubleValue(); });
    octavesKnob.slider.setTooltip ("Number of octaves the pattern spans, going up from the keys played");
    gateKnob.setTextFormat ([] (double v) { return v >= 0.995 ? juce::String ("Tied")
                                                              : juce::String (juce::roundToInt (v * 100.0)) + " %"; },
                            [] (const juce::String& text) { return text.getDoubleValue() / 100.0; });
    gateKnob.slider.setTooltip ("Note length as a part of the step. 100 % = tied: each note lasts until the next one, "
                                "so mono legato glides between them.");
    for (auto* c : std::initializer_list<juce::Component*> { &onToggle, &latchToggle, &modeChoice, &rateChoice,
                                                             &octavesKnob, &gateKnob })
        addAndMakeVisible (c);
}

void ArpTab::resized() {
    auto area = getLocalBounds().reduced (12);
    constexpr int gap = 8;
    // toggles
    auto toggles = area.removeFromTop (28);
    onToggle.setBounds (toggles.removeFromLeft (90));
    toggles.removeFromLeft (gap);
    latchToggle.setBounds (toggles.removeFromLeft (90));
    area.removeFromTop (16);
    // mode, rate, octaves, gate
    const int columnW = area.getWidth() / 4;
    auto column = [&area, columnW] { return area.removeFromLeft (columnW).reduced (4, 0); };
    auto choiceBounds = [] (juce::Rectangle<int> c) { return c.withSizeKeepingCentre (c.getWidth(), 44); };
    auto knobBounds   = [] (juce::Rectangle<int> c) { return c.withSizeKeepingCentre (c.getWidth(), juce::jmin (c.getHeight(), 110)); };
    modeChoice.setBounds (choiceBounds (column()));
    rateChoice.setBounds (choiceBounds (column()));
    octavesKnob.setBounds (knobBounds (column()));
    gateKnob.setBounds (knobBounds (column()));
}
