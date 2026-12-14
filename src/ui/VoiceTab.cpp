#include "VoiceTab.h"
#include "Parameters.h"

namespace
{
    constexpr float dimmedAlpha = 0.4f;

    // a label above a 24 px switch, centred in the cell
    void placeSwitch (juce::Rectangle<int> cell, juce::Label& label, SegmentedControl& control, int maxWidth) {
        cell = cell.withSizeKeepingCentre (juce::jmin (cell.getWidth(), maxWidth), 17 + 4 + 24);
        label.setBounds (cell.removeFromTop (17));
        cell.removeFromTop (4);
        control.setBounds (cell);
    }
}

VoiceTab::VoiceTab (juce::AudioProcessorValueTreeState& state)
    : modeSwitch      (state, ParamIDs::mono,          { "POLY", "MONO" }),
      polyphonyKnob   (state, ParamIDs::polyphony,     "Voices"),
      glideKnob       (state, ParamIDs::glide,         "Time"),
      stealChoice     (state, ParamIDs::voiceSteal,    "Steal"),
      priorityChoice  (state, ParamIDs::monoPriority,  "Priority"),
      retriggerSwitch (state, ParamIDs::monoRetrigger, { "LEGATO", "RETRIG" }),
      glideModeSwitch (state, ParamIDs::glideMode,     { "LEGATO", "ALWAYS" }) {
    modeSwitch.setTooltip ("Polyphonic or monophonic");
    polyphonyKnob.setTextFormat ([] (double v) { return juce::String (juce::roundToInt (v)); },
                                 [] (const juce::String& text) { return text.getDoubleValue(); });
    polyphonyKnob.slider.setTooltip ("Maximum number of notes sounding at once in poly mode");
    glideKnob.setTextFormat ([] (double v) { return v < 0.001 ? juce::String ("Off")
                                                              : juce::String (juce::roundToInt (v * 1000.0)) + " ms"; },
                             [] (const juce::String& text) { return text.getDoubleValue() / 1000.0; });
    glideKnob.slider.setTooltip ("Glide time (0 = off)");
    stealChoice.box.setTooltip ("Poly: when all voices are busy, the note to cut: oldest, quietest or lowest. "
                                "Notes already released are cut first.");
    priorityChoice.box.setTooltip ("Mono: which held key sounds (last pressed, lowest or highest)");
    retriggerSwitch.setTooltip ("Mono. Legato: overlapping keys only change the pitch. "
                                "Retrig: each new key restarts the envelopes.");
    glideModeSwitch.setTooltip ("Legato: glide only between overlapping notes in mono. "
                                "Always: every note glides from the last one, in mono and poly.");
    Style::label (retriggerLabel, "Keys");
    Style::label (glideModeLabel, "Mode");
    Style::groupTitle (voicesTitle, "Voices");
    Style::groupTitle (glideTitle,  "Glide");
    voicesTitle.setJustificationType (juce::Justification::centredLeft);
    glideTitle.setJustificationType (juce::Justification::centredLeft);
    for (auto* c : std::initializer_list<juce::Component*> { &modeSwitch, &polyphonyKnob, &glideKnob,
                                                             &stealChoice, &priorityChoice, &retriggerSwitch,
                                                             &glideModeSwitch, &retriggerLabel, &glideModeLabel,
                                                             &voicesTitle, &glideTitle })
        addAndMakeVisible (c);
    // called on the message thread, also for host automation and preset loads
    modeSwitch.onChange = [this] (int index) { updateRows (index == 1); };
    updateRows (modeSwitch.getSelectedIndex() == 1);
}

void VoiceTab::updateRows (bool isMono) {
    for (auto* c : std::initializer_list<juce::Component*> { &polyphonyKnob, &stealChoice })
        c->setAlpha (isMono ? dimmedAlpha : 1.0f);
    for (auto* c : std::initializer_list<juce::Component*> { &priorityChoice, &retriggerSwitch, &retriggerLabel })
        c->setAlpha (isMono ? 1.0f : dimmedAlpha);
}

void VoiceTab::paint (juce::Graphics& g) {
    Style::groupBox (g, voicesArea);
    Style::groupBox (g, glideArea);
}

void VoiceTab::resized() {
    auto area = getLocalBounds().reduced (10, 8);
    constexpr int gap = 8;
    voicesArea = area.removeFromLeft ((area.getWidth() - gap) * 62 / 100);
    area.removeFromLeft (gap);
    glideArea = area;

    // Voices: title and POLY | MONO on the header row, then the poly row and the mono row
    auto voices = voicesArea.reduced (12, 10);
    auto header = voices.removeFromTop (24);
    voicesTitle.setBounds (header.removeFromLeft (80));
    modeSwitch.setBounds (header.removeFromRight (140));
    voices.removeFromTop (6);
    const int rowH = voices.getHeight() / 2;
    auto polyRow = voices.removeFromTop (rowH);
    auto monoRow = voices;
    const int colW = polyRow.getWidth() / 2;
    auto choiceCell = [] (juce::Rectangle<int> cell) {
        return cell.withSizeKeepingCentre (juce::jmin (cell.getWidth() - 8, 130), LabelledChoice::preferredHeight);
    };
    polyphonyKnob.setBounds (polyRow.removeFromLeft (colW));
    stealChoice.setBounds (choiceCell (polyRow));
    priorityChoice.setBounds (choiceCell (monoRow.removeFromLeft (colW)));
    placeSwitch (monoRow, retriggerLabel, retriggerSwitch, 140);

    // Glide: title, then the time knob and the mode switch spread over the height
    auto glide = glideArea.reduced (12, 10);
    glideTitle.setBounds (glide.removeFromTop (24));
    glide.removeFromTop (6);
    const int knobH = LabelledKnob::preferredHeight, switchH = 17 + 4 + 24;
    const int space = juce::jmax (0, (glide.getHeight() - knobH - switchH) / 3);
    glide.removeFromTop (space);
    glideKnob.setBounds (glide.removeFromTop (knobH));
    glide.removeFromTop (space);
    placeSwitch (glide.removeFromTop (switchH), glideModeLabel, glideModeSwitch, 150);
}
