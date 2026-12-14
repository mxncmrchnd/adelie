#include "ui/ArpTab.h"
#include "Parameters.h"

ArpTab::ArpTab (juce::AudioProcessorValueTreeState& state)
    : onSwitch    (state, ParamIDs::arpOn,      { "OFF", "ON" }),
      latchSwitch (state, ParamIDs::arpLatch,   { "LATCH" }),
      modeSwitch  (state, ParamIDs::arpMode,    { "UP", "DOWN", "UP/DOWN", "RANDOM", "PLAYED" }),
      rateSwitch  (state, ParamIDs::arpRate),   // labels: the choice names, 1/4 ... 1/32
      octavesKnob (state, ParamIDs::arpOctaves, "Octaves"),
      gateKnob    (state, ParamIDs::arpGate,    "Gate") {
    onSwitch.setTooltip ("Arpeggiator on/off. Held keys are played one at a time, in time with the host.");
    latchSwitch.setTooltip ("On: the pattern keeps playing after the keys are released. "
                            "A new chord replaces it.");
    modeSwitch.setTooltip ("Order of the notes: up, down, up and down, random, or the order they were played");
    rateSwitch.setTooltip ("Length of a step (T = triplet), at the host tempo");
    octavesKnob.setTextFormat ([] (double v) { return juce::String (juce::roundToInt (v)); },
                               [] (const juce::String& text) { return text.getDoubleValue(); });
    octavesKnob.slider.setTooltip ("Number of octaves the pattern spans, going up from the keys played");
    gateKnob.setTextFormat ([] (double v) { return v >= 0.995 ? juce::String ("Tied")
                                                              : juce::String (juce::roundToInt (v * 100.0)) + " %"; },
                            [] (const juce::String& text) { return text.getDoubleValue() / 100.0; });
    gateKnob.slider.setTooltip ("Note length as a part of the step. 100 % = tied: each note lasts until the next one, "
                                "so mono legato glides between them.");
    Style::label (modeLabel, "Mode");
    Style::label (rateLabel, "Rate");
    modeLabel.setJustificationType (juce::Justification::centredLeft);
    rateLabel.setJustificationType (juce::Justification::centredLeft);
    for (auto* c : std::initializer_list<juce::Component*> { &onSwitch, &latchSwitch, &modeSwitch, &rateSwitch,
                                                             &modeLabel, &rateLabel, &octavesKnob, &gateKnob })
        addAndMakeVisible (c);
}

void ArpTab::resized() {
    auto area = getLocalBounds().reduced (12, 10);
    constexpr int rowH = 24, labelW = 56;
    // rows: switches, mode, rate, knobs; the free height is spread evenly between them and below
    const int freeH = juce::jmax (0, area.getHeight() - 3 * rowH - LabelledKnob::preferredHeight);
    const int space = freeH / 4;

    auto header = area.removeFromTop (rowH);
    onSwitch.setBounds (header.removeFromLeft (90));
    header.removeFromLeft (8);
    latchSwitch.setBounds (header.removeFromLeft (80));
    area.removeFromTop (space);

    auto modeRow = area.removeFromTop (rowH);
    modeLabel.setBounds (modeRow.removeFromLeft (labelW));
    modeSwitch.setBounds (modeRow);
    area.removeFromTop (space / 2);

    auto rateRow = area.removeFromTop (rowH);
    rateLabel.setBounds (rateRow.removeFromLeft (labelW));
    rateSwitch.setBounds (rateRow);
    area.removeFromTop (space);

    // knobs under the switches, from the switches' left edge
    auto knobs = area.removeFromTop (LabelledKnob::preferredHeight).withTrimmedLeft (labelW);
    constexpr int knobCellW = 100;
    octavesKnob.setBounds (knobs.removeFromLeft (knobCellW));
    knobs.removeFromLeft (12);
    gateKnob.setBounds (knobs.removeFromLeft (knobCellW));
}
