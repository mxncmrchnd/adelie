#include "VoiceTab.h"
#include "Parameters.h"

VoiceTab::VoiceTab (juce::AudioProcessorValueTreeState& state)
    : polyphonyKnob   (state, ParamIDs::polyphony,     "Voices"),
      stealChoice     (state, ParamIDs::voiceSteal,    "Steal"),
      priorityChoice  (state, ParamIDs::monoPriority,  "Priority"),
      glideChoice     (state, ParamIDs::glideMode,     "Glide Mode"),
      retriggerToggle (state, ParamIDs::monoRetrigger, "RETRIG") {
    polyphonyKnob.setTextFormat ([] (double v) { return juce::String (juce::roundToInt (v)); },
                                 [] (const juce::String& text) { return text.getDoubleValue(); });
    polyphonyKnob.slider.setTooltip ("Maximum number of notes sounding at once in poly mode");
    stealChoice.box.setTooltip ("When all voices are busy, the note to cut: oldest, quietest or lowest. "
                                "Notes already released are cut first.");
    priorityChoice.box.setTooltip ("Mono: which held key sounds (last pressed, lowest or highest)");
    retriggerToggle.button.setTooltip ("Mono. Lit: each new key restarts the envelopes. "
                                       "Dim: legato, overlapping keys only change the pitch.");
    glideChoice.box.setTooltip ("Legato: glide only between overlapping notes in mono. "
                                "Always: every note glides from the last one, in mono and poly.");
    Style::label (polyTitle,  "POLY");
    Style::label (monoTitle,  "MONO");
    Style::label (glideTitle, "GLIDE");
    for (auto* c : std::initializer_list<juce::Component*> { &polyphonyKnob, &stealChoice, &priorityChoice,
                                                             &glideChoice, &retriggerToggle,
                                                             &polyTitle, &monoTitle, &glideTitle })
        addAndMakeVisible (c);
}

void VoiceTab::paint (juce::Graphics& g) {
    // one box per group
    for (auto area : { polyArea, monoArea, glideArea }) {
        g.setColour (Style::border());
        g.drawRoundedRectangle (area.toFloat().reduced (0.5f), 6.0f, 1.0f);
    }
}

void VoiceTab::resized() {
    auto area = getLocalBounds().reduced (8);
    const int gap = 8;
    const int groupW = (area.getWidth() - 2 * gap) / 3;
    polyArea  = area.removeFromLeft (groupW);
    area.removeFromLeft (gap);
    monoArea  = area.removeFromLeft (groupW);
    area.removeFromLeft (gap);
    glideArea = area;

    auto layoutGroup = [] (juce::Rectangle<int> group, juce::Label& title) {
        auto inner = group.reduced (8);
        title.setBounds (inner.removeFromTop (16));
        inner.removeFromTop (4);
        return inner;
    };
    // Poly: voice count knob, steal policy below
    auto poly = layoutGroup (polyArea, polyTitle);
    stealChoice.setBounds (poly.removeFromBottom (44));
    poly.removeFromBottom (6);
    polyphonyKnob.setBounds (poly);
    // Mono: priority, legato / retrigger
    auto mono = layoutGroup (monoArea, monoTitle);
    priorityChoice.setBounds (mono.removeFromTop (44));
    mono.removeFromTop (12);
    retriggerToggle.setBounds (mono.removeFromTop (28).reduced (8, 0));
    // Glide: mode (the glide time is the slider in the bottom strip)
    auto glide = layoutGroup (glideArea, glideTitle);
    glideChoice.setBounds (glide.removeFromTop (44));
}
