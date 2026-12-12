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
    juce::Path fill = path;
    fill.closeSubPath();
    g.setColour (juce::Colour (0x33808080));
    g.fillPath (fill);
    g.setColour (Style::grey());
    g.strokePath (path, juce::PathStrokeType (1.5f));
}

// EnvelopeTab
EnvelopeTab::EnvelopeTab (juce::AudioProcessorValueTreeState& state, const EnvelopeIDs& envelopeIDs, int slotSource)
    : display (state, envelopeIDs) {
    addAndMakeVisible (display);
    for (int s = 0; s < ModSlots::count; ++s) {
        if (ModSlots::table[s].source != slotSource)
            continue;
        const auto title = "SLOT " + juce::String (ModSlots::table[s].indexInSource + 1);
        slots.push_back (std::make_unique<ModSlotControl> (state, s, title));
        addAndMakeVisible (*slots.back());
    }
    auto setup = [&] (juce::Slider& knob, juce::Label& label, const char* name, const juce::String& id,
                      std::unique_ptr<SliderAttachment>& attachment, bool isTime) {
        Style::knob (knob);
        Style::label (label, name);
        addAndMakeVisible (knob);
        addAndMakeVisible (label);
        attachment = std::make_unique<SliderAttachment> (state, id, knob);
        // after the attachment, which sets its own text functions
        if (isTime)
            knob.textFromValueFunction = [] (double v) { return juce::String (v, 3) + " s"; };
        else
            knob.textFromValueFunction = [] (double v) { return juce::String (v, 3); };
        knob.updateText();
    };
    setup (attackKnob,  attackLabel,  "Attack",  envelopeIDs.attack,  attackAttachment,  true);
    setup (decayKnob,   decayLabel,   "Decay",   envelopeIDs.decay,   decayAttachment,   true);
    setup (sustainKnob, sustainLabel, "Sustain", envelopeIDs.sustain, sustainAttachment, false);
    setup (releaseKnob, releaseLabel, "Release", envelopeIDs.release, releaseAttachment, true);
}

void EnvelopeTab::resized() {
    auto area = getLocalBounds().reduced (8);
    if (!slots.empty()) {
        auto slotColumn = area.removeFromRight (180);
        area.removeFromRight (10);
        for (auto& slot : slots) {
            slot->setBounds (slotColumn.removeFromTop (ModSlotControl::preferredHeight));
            slotColumn.removeFromTop (8);
        }
    }
    display.setBounds (area.removeFromTop (area.getHeight() / 2));
    area.removeFromTop (6);
    const int knobW = area.getWidth() / 4;
    auto place = [] (juce::Rectangle<int> column, juce::Slider& knob, juce::Label& label) {
        label.setBounds (column.removeFromBottom (16));
        knob.setBounds (column);
    };
    place (area.removeFromLeft (knobW), attackKnob,  attackLabel);
    place (area.removeFromLeft (knobW), decayKnob,   decayLabel);
    place (area.removeFromLeft (knobW), sustainKnob, sustainLabel);
    place (area,                        releaseKnob, releaseLabel);
}
