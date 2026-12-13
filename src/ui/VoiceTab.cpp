#include "VoiceTab.h"
#include "Parameters.h"

VoiceTab::VoiceTab (juce::AudioProcessorValueTreeState& state)
    : apvts (state),
      polyphonyKnob   (state, ParamIDs::polyphony,     "Voices"),
      glideKnob       (state, ParamIDs::glide,         "Time"),
      stealChoice     (state, ParamIDs::voiceSteal,    "Steal"),
      priorityChoice  (state, ParamIDs::monoPriority,  "Priority"),
      glideChoice     (state, ParamIDs::glideMode,     "Mode"),
      retriggerToggle (state, ParamIDs::monoRetrigger, "RETRIG") {
    // Mode buttons (group titles)
    Style::rateButton (polyButton, "POLY");
    Style::rateButton (monoButton, "MONO");
    polyButton.setTooltip ("Polyphonic mode");
    monoButton.setTooltip ("Monophonic mode");
    polyButton.onClick = [this] { setMono (false); };
    monoButton.onClick = [this] { setMono (true); };

    polyphonyKnob.setTextFormat ([] (double v) { return juce::String (juce::roundToInt (v)); },
                                 [] (const juce::String& text) { return text.getDoubleValue(); });
    polyphonyKnob.slider.setTooltip ("Maximum number of notes sounding at once in poly mode");
    glideKnob.setTextFormat ([] (double v) { return v < 0.001 ? juce::String ("Off")
                                                              : juce::String (juce::roundToInt (v * 1000.0)) + " ms"; },
                             [] (const juce::String& text) { return text.getDoubleValue() / 1000.0; });
    glideKnob.slider.setTooltip ("Glide time (0 = off)");
    stealChoice.box.setTooltip ("When all voices are busy, the note to cut: oldest, quietest or lowest. "
                                "Notes already released are cut first.");
    priorityChoice.box.setTooltip ("Mono: which held key sounds (last pressed, lowest or highest)");
    retriggerToggle.button.setTooltip ("Mono. Lit: each new key restarts the envelopes. "
                                       "Dim: legato, overlapping keys only change the pitch.");
    glideChoice.box.setTooltip ("Legato: glide only between overlapping notes in mono. "
                                "Always: every note glides from the last one, in mono and poly.");
    Style::label (glideTitle, "GLIDE");
    for (auto* c : std::initializer_list<juce::Component*> { &polyButton, &monoButton, &polyphonyKnob, &glideKnob,
                                                             &stealChoice, &priorityChoice, &glideChoice,
                                                             &retriggerToggle, &glideTitle })
        addAndMakeVisible (c);
    apvts.addParameterListener (ParamIDs::mono, this);
    updateModeButtons();
}

VoiceTab::~VoiceTab() {
    apvts.removeParameterListener (ParamIDs::mono, this);
    polyButton.onClick = nullptr;
    monoButton.onClick = nullptr;
}

void VoiceTab::setMono (bool mono) {
    if (auto* param = apvts.getParameter (ParamIDs::mono))
        param->setValueNotifyingHost (mono ? 1.0f : 0.0f);
    updateModeButtons();
}

void VoiceTab::parameterChanged (const juce::String&, float) {
    juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<VoiceTab> (this)] {
        if (safe != nullptr)
            safe->updateModeButtons();
    });
}

void VoiceTab::updateModeButtons() {
    const bool isMono = apvts.getRawParameterValue (ParamIDs::mono)->load() > 0.5f;
    polyButton.setColour (juce::TextButton::buttonColourId,  !isMono ? Style::activeBtn() : Style::darkBtn());
    polyButton.setColour (juce::TextButton::textColourOffId, !isMono ? juce::Colours::lightgrey : Style::dimGrey());
    monoButton.setColour (juce::TextButton::buttonColourId,   isMono ? Style::activeBtn() : Style::darkBtn());
    monoButton.setColour (juce::TextButton::textColourOffId,  isMono ? juce::Colours::lightgrey : Style::dimGrey());
    repaint();
}

void VoiceTab::paint (juce::Graphics& g) {
    // one box per group; the active mode's box is outlined brighter
    const bool isMono = apvts.getRawParameterValue (ParamIDs::mono)->load() > 0.5f;
    auto drawBox = [&g] (juce::Rectangle<int> area, bool active) {
        g.setColour (active ? Style::grey() : Style::border());
        g.drawRoundedRectangle (area.toFloat().reduced (0.5f), 6.0f, 1.0f);
    };
    drawBox (polyArea, !isMono);
    drawBox (monoArea, isMono);
    drawBox (glideArea, false);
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

    auto inner = [] (juce::Rectangle<int> group) { return group.reduced (8); };
    // Poly: mode button, voice count knob, steal policy
    auto poly = inner (polyArea);
    polyButton.setBounds (poly.removeFromTop (24));
    poly.removeFromTop (6);
    stealChoice.setBounds (poly.removeFromBottom (44));
    poly.removeFromBottom (6);
    polyphonyKnob.setBounds (poly);
    // Mono: mode button, priority, legato / retrigger
    auto mono = inner (monoArea);
    monoButton.setBounds (mono.removeFromTop (24));
    mono.removeFromTop (10);
    priorityChoice.setBounds (mono.removeFromTop (44));
    mono.removeFromTop (12);
    retriggerToggle.setBounds (mono.removeFromTop (28).reduced (8, 0));
    // Glide: title, time knob, mode
    auto glide = inner (glideArea);
    glideTitle.setBounds (glide.removeFromTop (24));
    glide.removeFromTop (6);
    glideChoice.setBounds (glide.removeFromBottom (44));
    glide.removeFromBottom (6);
    glideKnob.setBounds (glide);
}
