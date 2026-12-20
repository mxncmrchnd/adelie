#include "ui/Controls.h"

SegmentedControl::SegmentedControl (juce::AudioProcessorValueTreeState& state, const juce::String& paramID,
                                    juce::StringArray segmentLabels)
    : parameter (state.getParameter (paramID)), labels (std::move (segmentLabels)) {
    jassert (parameter != nullptr); // unknown parameter ID
    if (labels.isEmpty())
        if (auto* choice = dynamic_cast<juce::AudioParameterChoice*> (parameter))
            labels = choice->choices;
    if (labels.isEmpty())
        labels.add (parameter->getName (16));
    // the value is the plain one: 0/1 for a bool, the index for a choice
    attachment = std::make_unique<juce::ParameterAttachment> (*parameter, [this] (float value) {
        selected = juce::roundToInt (value);
        repaint();
        if (onChange != nullptr)
            onChange (selected);
    }, nullptr);
    attachment->sendInitialUpdate();
}

int SegmentedControl::segmentAt (juce::Point<float> position) const {
    const auto inner = getLocalBounds().toFloat().reduced (2.5f);
    if (!inner.contains (position))
        return -1;
    return juce::jlimit (0, labels.size() - 1, (int) ((position.x - inner.getX()) / (inner.getWidth() / (float) labels.size())));
}

void SegmentedControl::mouseDown (const juce::MouseEvent& e) {
    if (!isEnabled() || e.mods.isPopupMenu())
        return;
    if (isSingleToggle()) {
        attachment->setValueAsCompleteGesture (selected != 0 ? 0.0f : 1.0f);
        return;
    }
    const int index = segmentAt (e.position);
    if (index >= 0 && index != selected)
        attachment->setValueAsCompleteGesture ((float) index);
}

void SegmentedControl::mouseMove (const juce::MouseEvent& e) {
    const int index = segmentAt (e.position);
    if (index != hovered) {
        hovered = index;
        repaint();
    }
}

void SegmentedControl::mouseExit (const juce::MouseEvent&) {
    hovered = -1;
    repaint();
}

// Pill outline; the selected segment is an accent pill with dark text, the others muted text
void SegmentedControl::paint (juce::Graphics& g) {
    const auto& c = Style::colours();
    const float alpha = isEnabled() ? 1.0f : 0.4f;
    const auto bounds = getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (c.border.withMultipliedAlpha (alpha));
    g.drawRoundedRectangle (bounds, bounds.getHeight() * 0.5f, 1.0f);

    const auto inner = bounds.reduced (2.0f);
    const int count = labels.size();
    const float segmentW = inner.getWidth() / (float) count;
    g.setFont (Style::font (juce::jmin (13.0f, inner.getHeight() * 0.6f), Style::Weight::bold).withExtraKerningFactor (0.05f));
    for (int i = 0; i < count; ++i) {
        const auto segment = juce::Rectangle<float> (inner.getX() + segmentW * (float) i, inner.getY(), segmentW, inner.getHeight());
        const bool on = isSingleToggle() ? selected != 0 : i == selected;
        if (on) {
            g.setColour (c.accent.withMultipliedAlpha (alpha));
            g.fillRoundedRectangle (segment, segment.getHeight() * 0.5f);
        }
        g.setColour ((on ? c.onAccent : (i == hovered && isEnabled() ? c.text : c.textMuted)).withMultipliedAlpha (alpha));
        g.drawFittedText (labels[i], segment.toNearestInt().reduced (3, 0), juce::Justification::centred, 1, 0.7f);
    }
}
