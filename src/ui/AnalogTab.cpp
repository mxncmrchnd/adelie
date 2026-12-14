#include "ui/AnalogTab.h"
#include "Parameters.h"

AnalogTab::AnalogTab (juce::AudioProcessorValueTreeState& state)
    : driveKnob          (state, ParamIDs::filterDrive,  "Amount"),
      driftKnob          (state, ParamIDs::drift,        "Amount"),
      oversamplingSwitch (state, ParamIDs::oversampling, { "OFF", "2X", "4X" }),
      driveCaption   ("Saturation around the filters. It changes the tone, not the loudness."),
      driftCaption   ("Slow random wander of each voice's pitch and filter cutoff."),
      qualityCaption ("Cleaner highs, sync and drive, for 2x or 4x the CPU. Changing it cuts the notes playing.") {
    auto percent = [] (double v) { return juce::String (juce::roundToInt (v * 100.0)) + " %"; };
    auto fromPercent = [] (const juce::String& text) { return text.getDoubleValue() / 100.0; };
    driveKnob.setTextFormat (percent, fromPercent);
    driftKnob.setTextFormat (percent, fromPercent);
    driveKnob.slider.setTooltip ("Saturation before the filters and, more gently, after them (resonance). "
                                 "0 = clean; changes the tone, not the loudness.");
    driftKnob.slider.setTooltip ("Random wander of each voice: pitch per oscillator (up to ±25 cents) "
                                 "and filter cutoff (up to ±1/2 octave, heard with a filter on)");
    oversamplingSwitch.setTooltip ("Runs the voices at 2x or 4x the sample rate: cleaner high notes, sync "
                                   "and drive, at 2x or 4x the CPU. Changing it cuts the notes playing.");
    Style::groupTitle (driveTitle,   "Filter Drive");
    Style::groupTitle (driftTitle,   "Drift");
    Style::groupTitle (qualityTitle, "Oversampling");
    Style::label (qualityLabel, "Factor");
    for (auto* c : std::initializer_list<juce::Component*> { &driveKnob, &driftKnob, &oversamplingSwitch,
                                                             &driveTitle, &driftTitle, &qualityTitle, &qualityLabel,
                                                             &driveCaption, &driftCaption, &qualityCaption })
        addAndMakeVisible (c);
}

void AnalogTab::paint (juce::Graphics& g) {
    for (const auto& area : { driveArea, driftArea, qualityArea })
        Style::groupBox (g, area);
}

void AnalogTab::resized() {
    auto area = getLocalBounds().reduced (10, 8);
    constexpr int gap = 8;
    const int groupW = (area.getWidth() - 2 * gap) / 3;
    driveArea = area.removeFromLeft (groupW);
    area.removeFromLeft (gap);
    driftArea = area.removeFromLeft (groupW);
    area.removeFromLeft (gap);
    qualityArea = area;

    // Each group: title, the control (on the same line in every group), then the caption.
    // Control and caption are centred together in the space under the title.
    constexpr int controlH = LabelledKnob::preferredHeight, captionGap = 10, captionH = 5 * 15; // up to 5 lines
    auto layoutGroup = [&] (juce::Rectangle<int> group, juce::Label& title, Caption& caption) {
        auto inner = group.reduced (10, 10);
        title.setBounds (inner.removeFromTop (24));
        inner = inner.withSizeKeepingCentre (inner.getWidth(), controlH + captionGap + captionH);
        auto control = inner.removeFromTop (controlH);
        inner.removeFromTop (captionGap);
        caption.setBounds (inner);
        return control;
    };
    driveKnob.setBounds (layoutGroup (driveArea, driveTitle, driveCaption));
    driftKnob.setBounds (layoutGroup (driftArea, driftTitle, driftCaption));
    // the oversampling switch sits where a knob would: label at the knob label's height, switch on the knob's centre
    auto quality = layoutGroup (qualityArea, qualityTitle, qualityCaption);
    qualityLabel.setBounds (quality.removeFromTop (LabelledKnob::labelHeight));
    quality.removeFromTop (LabelledKnob::labelGap);
    auto knobRow = quality.removeFromTop (Style::knobSize);
    oversamplingSwitch.setBounds (knobRow.withSizeKeepingCentre (juce::jmin (knobRow.getWidth(), 130), 24));
}
