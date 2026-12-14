#include "EnvelopeTab.h"
#include "Style.h"

// ADSRDisplay
ADSRDisplay::ADSRDisplay (juce::AudioProcessorValueTreeState& state, const EnvelopeIDs& envelopeIDs)
    : apvts (state), ids (envelopeIDs) {
    for (auto* id : { &ids.attack, &ids.decay, &ids.sustain, &ids.release })
        apvts.addParameterListener (*id, this);
}

ADSRDisplay::~ADSRDisplay() {
    for (auto* id : { &ids.attack, &ids.decay, &ids.sustain, &ids.release })
        apvts.removeParameterListener (*id, this);
}

void ADSRDisplay::parameterChanged (const juce::String&, float) {
    juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<ADSRDisplay> (this)] {
        if (safe != nullptr)
            safe->repaint();
    });
}

void ADSRDisplay::paint (juce::Graphics& g) {
    auto bounds = getLocalBounds().toFloat().reduced (2.0f);
    Style::displayBox (g, bounds);
    bounds = bounds.reduced (6.0f, 4.0f);
    const float attack  = apvts.getRawParameterValue (ids.attack) ->load();
    const float decay   = apvts.getRawParameterValue (ids.decay)  ->load();
    const float sustain = apvts.getRawParameterValue (ids.sustain)->load();
    const float release = apvts.getRawParameterValue (ids.release)->load();
    // the sustain segment gets a fixed share so the curve stays readable
    const float sustainDuration = std::max (0.3f, (attack + decay) * 0.4f);
    const float total = attack + decay + sustainDuration + release;
    const float w = bounds.getWidth();
    const float x0 = bounds.getX(), bot = bounds.getBottom(), top = bounds.getY();
    const float aX = x0 + (attack / total) * w;
    const float dX = x0 + ((attack + decay) / total) * w;
    const float sX = x0 + ((attack + decay + sustainDuration) / total) * w;
    const float rX = x0 + w;
    const float sY = bot - sustain * (bot - top);
    juce::Path path;
    path.startNewSubPath (x0, bot);
    path.lineTo (aX, top);
    path.lineTo (dX, sY);
    path.lineTo (sX, sY);
    path.lineTo (rX, bot);
    Style::drawCurve (g, path, bounds, bot);
}

// EnvelopeTab
EnvelopeTab::EnvelopeTab (juce::AudioProcessorValueTreeState& state, const EnvelopeIDs& envelopeIDs, int slotSource)
    : display (state, envelopeIDs),
      attackKnob  (state, envelopeIDs.attack,  "Attack"),
      decayKnob   (state, envelopeIDs.decay,   "Decay"),
      sustainKnob (state, envelopeIDs.sustain, "Sustain"),
      releaseKnob (state, envelopeIDs.release, "Release") {
    addAndMakeVisible (display);
    for (int s = 0; s < ModSlots::count; ++s) {
        if (ModSlots::table[s].source != slotSource)
            continue;
        const auto title = "SLOT " + juce::String (ModSlots::table[s].indexInSource + 1);
        slots.push_back (std::make_unique<ModSlotControl> (state, s, title));
        addAndMakeVisible (*slots.back());
    }
    // times in ms below one second, in s above; sustain in %
    auto timeText = [] (double v) { return v < 1.0 ? juce::String (juce::roundToInt (v * 1000.0)) + " ms"
                                                   : juce::String (v, 2) + " s"; };
    auto timeValue = [] (const juce::String& text) {
        const double v = text.getDoubleValue();
        return text.containsIgnoreCase ("ms") ? v / 1000.0 : v;
    };
    for (auto* knob : { &attackKnob, &decayKnob, &releaseKnob })
        knob->setTextFormat (timeText, timeValue);
    sustainKnob.setTextFormat ([] (double v) { return juce::String (juce::roundToInt (v * 100.0)) + " %"; },
                               [] (const juce::String& text) { return text.getDoubleValue() / 100.0; });
    for (auto* c : { &attackKnob, &decayKnob, &sustainKnob, &releaseKnob })
        addAndMakeVisible (c);
}

void EnvelopeTab::resized() {
    auto area = getLocalBounds().reduced (10, 8);
    if (!slots.empty()) {
        auto slotColumn = area.removeFromRight (180);
        area.removeFromRight (12);
        for (auto& slot : slots) {
            slot->setBounds (slotColumn.removeFromTop (ModSlotControl::preferredHeight));
            slotColumn.removeFromTop (8);
        }
    }
    display.setBounds (area.removeFromTop (area.getHeight() * 9 / 20));
    area.removeFromTop (8);
    const int knobW = area.getWidth() / 4;
    attackKnob.setBounds (area.removeFromLeft (knobW));
    decayKnob.setBounds (area.removeFromLeft (knobW));
    sustainKnob.setBounds (area.removeFromLeft (knobW));
    releaseKnob.setBounds (area);
}
