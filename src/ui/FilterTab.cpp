#include "FilterTab.h"
#include "Style.h"
#include "Parameters.h"
#include "dsp/VoiceFilter.h"

// FilterDisplay
static const char* const filterParamIDs[] = {
    ParamIDs::lpEnabled, ParamIDs::lpCutoff, ParamIDs::lpResonance, ParamIDs::lpSlope,
    ParamIDs::hpEnabled, ParamIDs::hpCutoff, ParamIDs::hpResonance, ParamIDs::hpSlope
};

FilterDisplay::FilterDisplay (juce::AudioProcessorValueTreeState& state) : apvts (state) {
    for (auto* id : filterParamIDs)
        apvts.addParameterListener (id, this);
}

FilterDisplay::~FilterDisplay() {
    for (auto* id : filterParamIDs)
        apvts.removeParameterListener (id, this);
}

void FilterDisplay::parameterChanged (const juce::String&, float) {
    juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<FilterDisplay> (this)] {
        if (safe != nullptr)
            safe->repaint();
    });
}

void FilterDisplay::paint (juce::Graphics& g) {
    auto bounds = getLocalBounds().toFloat().reduced (2.0f);
    Style::displayBox (g, bounds);
    auto load = [this] (const char* id) { return apvts.getRawParameterValue (id)->load(); };
    const bool  lpEnabled = load (ParamIDs::lpEnabled) > 0.5f;
    const bool  hpEnabled = load (ParamIDs::hpEnabled) > 0.5f;
    const float lpCutoff  = load (ParamIDs::lpCutoff);
    const float hpCutoff  = std::min (load (ParamIDs::hpCutoff), lpCutoff);
    const int   lpSlope   = (int) load (ParamIDs::lpSlope);
    const int   hpSlope   = (int) load (ParamIDs::hpSlope);
    float lpQ[2], hpQ[2];
    VoiceFilter::getStageQs (lpSlope, load (ParamIDs::lpResonance), lpQ[0], lpQ[1]);
    VoiceFilter::getStageQs (hpSlope, load (ParamIDs::hpResonance), hpQ[0], hpQ[1]);
    // Magnitude of one 2nd-order stage (analog prototype), w = f / cutoff
    auto stageMag = [] (float w, float q, bool highPass) {
        const float re = 1.0f - w * w, im = w / q;
        const float num = highPass ? w * w : 1.0f;
        return num / std::sqrt (re * re + im * im);
    };
    auto responseDb = [&] (float freq) {
        float mag = 1.0f;
        if (hpEnabled) {
            const float w = freq / hpCutoff;
            mag *= stageMag (w, hpQ[0], true);
            if (hpSlope == 1) mag *= stageMag (w, hpQ[1], true);
        }
        if (lpEnabled) {
            const float w = freq / lpCutoff;
            mag *= stageMag (w, lpQ[0], false);
            if (lpSlope == 1) mag *= stageMag (w, lpQ[1], false);
        }
        return juce::Decibels::gainToDecibels (mag, -100.0f);
    };
    // Frequency (20 Hz - 20 kHz) to x, log scale
    auto freqToX = [&] (float freq) {
        return bounds.getX() + bounds.getWidth() * std::log10 (freq / 20.0f) / std::log10 (1000.0f);
    };
    const float left  = bounds.getX();
    const float right = bounds.getRight();
    const float top   = bounds.getY() + 4.0f;
    const float bot   = bounds.getBottom() - 4.0f;
    // Vertical scale: +18 dB at the top, -30 dB at the bottom (leaves room for resonance peaks)
    constexpr float maxDb = 18.0f, minDb = -30.0f;
    auto dbToY = [&] (float db) {
        return juce::jmap (juce::jlimit (minDb, maxDb, db), maxDb, minDb, top, bot);
    };
    juce::Path response;
    const int steps = juce::jmax (2, (int) (right - left));
    for (int i = 0; i <= steps; ++i) {
        const float x    = left + (right - left) * (float) i / (float) steps;
        const float freq = 20.0f * std::pow (1000.0f, (float) i / (float) steps);
        const float y    = dbToY (responseDb (freq));
        if (i == 0) response.startNewSubPath (x, y);
        else        response.lineTo (x, y);
    }
    juce::Path fill = response;
    fill.lineTo (right, bot);
    fill.lineTo (left,  bot);
    fill.closeSubPath();
    g.setColour (juce::Colour (0x33808080));
    g.fillPath (fill);
    g.setColour (Style::grey());
    g.strokePath (response, juce::PathStrokeType (1.5f));
    // Frequency labels
    g.setFont (Style::font (9.0f));
    g.setColour (Style::dimGrey());
    for (float freq : { 100.0f, 1000.0f, 10000.0f }) {
        const int x = (int) freqToX (freq);
        const juce::String text = freq >= 1000.0f ? juce::String ((int) (freq / 1000)) + " kHz"
                                                  : juce::String ((int) freq) + " Hz";
        g.drawText (text, x - 25, (int) bounds.getBottom() - 14, 50, 12, juce::Justification::centred);
    }
}

// FilterTab
FilterTab::FilterTab (bool isLowPass, juce::AudioProcessorValueTreeState& state)
    : lowPass (isLowPass), apvts (state), display (state) {
    using namespace ParamIDs;
    addAndMakeVisible (display);
    Style::toggleButton (enableButton, isLowPass ? "LP ON" : "HP ON");
    Style::toggleButton (slopeButton, "24 dB");
    slopeButton.setTooltip ("Slope: 24 dB/oct when lit, 12 dB/oct when dim");
    addAndMakeVisible (enableButton);
    addAndMakeVisible (slopeButton);
    enableAttachment = std::make_unique<ButtonAttachment> (apvts, isLowPass ? lpEnabled : hpEnabled, enableButton);
    slopeAttachment  = std::make_unique<ButtonAttachment> (apvts, isLowPass ? lpSlope   : hpSlope,   slopeButton);

    Style::knob (cutoffKnob);
    Style::knob (resonanceKnob);
    Style::knob (keytrackKnob);
    Style::label (cutoffLabel, "Cutoff");
    Style::label (resonanceLabel, "Resonance");
    Style::label (keytrackLabel, "Key Track");
    keytrackKnob.setTooltip ("How much the cutoff follows the note (100 %: one octave per octave, centred on middle C)");
    for (auto* c : std::initializer_list<juce::Component*> { &cutoffKnob, &resonanceKnob, &keytrackKnob,
                                                             &cutoffLabel, &resonanceLabel, &keytrackLabel })
        addAndMakeVisible (c);
    cutoffAttachment    = std::make_unique<SliderAttachment> (apvts, isLowPass ? lpCutoff    : hpCutoff,    cutoffKnob);
    resonanceAttachment = std::make_unique<SliderAttachment> (apvts, isLowPass ? lpResonance : hpResonance, resonanceKnob);
    keytrackAttachment  = std::make_unique<SliderAttachment> (apvts, isLowPass ? lpKeytrack  : hpKeytrack,  keytrackKnob);
    // after the attachments, which set their own text functions
    for (auto* knob : { &resonanceKnob, &keytrackKnob }) {
        knob->textFromValueFunction = [] (double v) { return juce::String (juce::roundToInt (v * 100.0)) + " %"; };
        knob->valueFromTextFunction = [] (const juce::String& text) { return text.getDoubleValue() / 100.0; };
        knob->updateText();
    }
    cutoffKnob.onValueChange = [this] { keepHighPassBelowLowPass(); };
}

FilterTab::~FilterTab() {
    cutoffKnob.onValueChange = nullptr;
}

// The HP cutoff can't go above the LP cutoff: moving one past the other drags it along
void FilterTab::keepHighPassBelowLowPass() {
    auto* lp = apvts.getParameter (ParamIDs::lpCutoff);
    auto* hp = apvts.getParameter (ParamIDs::hpCutoff);
    if (lp == nullptr || hp == nullptr)
        return;
    const float lpValue = apvts.getRawParameterValue (ParamIDs::lpCutoff)->load();
    const float hpValue = apvts.getRawParameterValue (ParamIDs::hpCutoff)->load();
    if (hpValue <= lpValue)
        return;
    if (lowPass)
        hp->setValueNotifyingHost (hp->convertTo0to1 (lpValue));
    else
        lp->setValueNotifyingHost (lp->convertTo0to1 (hpValue));
}

void FilterTab::resized() {
    auto area = getLocalBounds().reduced (8);
    display.setBounds (area.removeFromTop (area.getHeight() / 2));
    area.removeFromTop (6);
    auto buttons = area.removeFromLeft (80);
    const int buttonH = juce::jmin (28, buttons.getHeight() / 2);
    enableButton.setBounds (buttons.removeFromTop (buttonH).reduced (2));
    slopeButton.setBounds  (buttons.removeFromTop (buttonH).reduced (2));
    area.removeFromLeft (8);
    auto place = [] (juce::Rectangle<int> column, juce::Slider& knob, juce::Label& label) {
        label.setBounds (column.removeFromBottom (16));
        knob.setBounds (column);
    };
    const int knobW = area.getWidth() / 3;
    place (area.removeFromLeft (knobW), cutoffKnob,    cutoffLabel);
    place (area.removeFromLeft (knobW), resonanceKnob, resonanceLabel);
    place (area,                        keytrackKnob,  keytrackLabel);
}
