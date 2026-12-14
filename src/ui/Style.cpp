#include "Style.h"
#include <juce_audio_processors/juce_audio_processors.h>
#include <BinaryData.h>

juce::Typeface::Ptr Style::typeface (Weight weight) {
    // Inter 18pt static files (the optical size drawn for small text)
    static auto regular  = juce::Typeface::createSystemTypefaceFor (BinaryData::InterRegular_ttf,  BinaryData::InterRegular_ttfSize);
    static auto semiBold = juce::Typeface::createSystemTypefaceFor (BinaryData::InterSemiBold_ttf, BinaryData::InterSemiBold_ttfSize);
    static auto bold     = juce::Typeface::createSystemTypefaceFor (BinaryData::InterBold_ttf,     BinaryData::InterBold_ttfSize);
    switch (weight) {
        case Weight::semiBold: return semiBold;
        case Weight::bold:     return bold;
        default:               return regular;
    }
}

juce::Font Style::font (float size, Weight weight) {
    return juce::Font (juce::FontOptions (typeface (weight))).withHeight (size);
}

juce::Font Style::titleFont() {
    return font (14.0f, Weight::bold).withExtraKerningFactor (0.08f);
}

void Style::useAsDefaultFont() {
    juce::LookAndFeel::getDefaultLookAndFeel().setDefaultSansSerifTypeface (typeface (Weight::regular));
}

void Style::knob (juce::Slider& s) {
    s.setSliderStyle (juce::Slider::RotaryVerticalDrag);
    // 270° arc with the gap at the bottom: -135° to +135° from the top
    s.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
    s.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 72, knobValueHeight);
}

void Style::label (juce::Label& l, const juce::String& text) {
    l.setText (text, juce::dontSendNotification);
    l.setJustificationType (juce::Justification::centred);
    l.setFont (font (13.0f));
    l.setInterceptsMouseClicks (false, false);
}

void Style::groupTitle (juce::Label& l, const juce::String& text) {
    label (l, text.toUpperCase());
    l.setFont (font (12.0f, Weight::bold).withExtraKerningFactor (0.08f));
}

void Style::button (juce::TextButton& b, const juce::String& text) {
    b.setButtonText (text);
    b.setClickingTogglesState (false);
}

void Style::comboBox (juce::ComboBox& box) {
    box.setJustificationType (juce::Justification::centredLeft);
}

void Style::horizontalSlider (juce::Slider& s) {
    s.setSliderStyle (juce::Slider::LinearHorizontal);
    s.setTextBoxStyle (juce::Slider::TextBoxRight, false, 50, 18);
}

void Style::resetOnDoubleClick (juce::Slider& s, juce::AudioProcessorParameter* parameter) {
    if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (parameter))
        s.setDoubleClickReturnValue (true, ranged->convertFrom0to1 (ranged->getDefaultValue()));
}

void Style::panel (juce::Graphics& g, juce::Rectangle<int> bounds, const juce::String& title) {
    const auto& c = colours();
    const auto box = bounds.toFloat().reduced (0.5f);
    g.setColour (c.surface);
    g.fillRoundedRectangle (box, panelRadius);
    g.setColour (c.border);
    g.drawRoundedRectangle (box, panelRadius, 1.0f);
    if (title.isNotEmpty()) {
        g.setFont (titleFont());
        g.setColour (c.textMuted);
        g.drawText (title.toUpperCase(), bounds.reduced (12, 6).removeFromTop (18), juce::Justification::centredLeft);
    }
}

void Style::groupBox (juce::Graphics& g, juce::Rectangle<int> bounds, bool highlighted) {
    const auto& c = colours();
    g.setColour (highlighted ? c.textMuted : c.border);
    g.drawRoundedRectangle (bounds.toFloat().reduced (0.5f), 6.0f, 1.0f);
}

void Style::displayBox (juce::Graphics& g, juce::Rectangle<float> bounds) {
    const auto& c = colours();
    g.setColour (c.bg);
    g.fillRoundedRectangle (bounds, displayRadius);
    g.setColour (c.border);
    g.drawRoundedRectangle (bounds.reduced (0.5f), displayRadius, 1.0f);
}

void Style::drawCurve (juce::Graphics& g, const juce::Path& curve, juce::Rectangle<float> display, float baselineY) {
    const auto& c = colours();
    // fill: from the curve down to the baseline, accent fading to transparent towards the bottom
    juce::Path fill (curve);
    const auto curveBounds = curve.getBounds();
    fill.lineTo (curveBounds.getRight(), baselineY);
    fill.lineTo (curveBounds.getX(), baselineY);
    fill.closeSubPath();
    g.setGradientFill (juce::ColourGradient (c.accent.withAlpha (0.25f), 0.0f, display.getY(),
                                             c.accent.withAlpha (0.0f),  0.0f, display.getBottom(), false));
    g.fillPath (fill);
    g.setColour (c.accent);
    g.strokePath (curve, juce::PathStrokeType (1.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}
