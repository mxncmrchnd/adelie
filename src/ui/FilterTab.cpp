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
    Style::drawCurve (g, response, bounds, bot);
    // Frequency labels
    g.setFont (Style::font (9.0f));
    g.setColour (Style::colours().textMuted);
    for (float freq : { 100.0f, 1000.0f, 10000.0f }) {
        const int x = (int) freqToX (freq);
        const juce::String text = freq >= 1000.0f ? juce::String ((int) (freq / 1000)) + " kHz"
                                                  : juce::String ((int) freq) + " Hz";
        g.drawText (text, x - 25, (int) bounds.getBottom() - 14, 50, 12, juce::Justification::centred);
    }
}

// FilterTab
FilterTab::FilterTab (bool isLowPass, juce::AudioProcessorValueTreeState& state)
    : lowPass (isLowPass), apvts (state), display (state),
      enableSwitch  (state, isLowPass ? ParamIDs::lpEnabled   : ParamIDs::hpEnabled,   { "OFF", "ON" }),
      slopeSwitch   (state, isLowPass ? ParamIDs::lpSlope     : ParamIDs::hpSlope),
      cutoffKnob    (state, isLowPass ? ParamIDs::lpCutoff    : ParamIDs::hpCutoff,    "Cutoff"),
      resonanceKnob (state, isLowPass ? ParamIDs::lpResonance : ParamIDs::hpResonance, "Resonance"),
      keytrackKnob  (state, isLowPass ? ParamIDs::lpKeytrack  : ParamIDs::hpKeytrack,  "Key Track") {
    slopeSwitch.setTooltip ("Slope: 12 or 24 dB per octave");
    keytrackKnob.slider.setTooltip ("How much the cutoff follows the note (100 %: one octave per octave, centred on middle C)");
    cutoffKnob.setTextFormat ([] (double v) { return v >= 1000.0 ? juce::String (v / 1000.0, v >= 10000.0 ? 1 : 2) + " kHz"
                                                                 : juce::String (juce::roundToInt (v)) + " Hz"; },
                              [] (const juce::String& text) { return text.getDoubleValue() * (text.containsIgnoreCase ("k") ? 1000.0 : 1.0); });
    for (auto* knob : { &resonanceKnob, &keytrackKnob })
        knob->setTextFormat ([] (double v) { return juce::String (juce::roundToInt (v * 100.0)) + " %"; },
                             [] (const juce::String& text) { return text.getDoubleValue() / 100.0; });
    for (auto* c : std::initializer_list<juce::Component*> { &display, &enableSwitch, &slopeSwitch,
                                                             &cutoffKnob, &resonanceKnob, &keytrackKnob })
        addAndMakeVisible (c);
    cutoffKnob.slider.onValueChange = [this] { keepHighPassBelowLowPass(); };
}

FilterTab::~FilterTab() {
    cutoffKnob.slider.onValueChange = nullptr;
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
    auto area = getLocalBounds().reduced (10, 8);
    display.setBounds (area.removeFromTop (area.getHeight() * 9 / 20));
    area.removeFromTop (8);
    // switches on the left, stacked
    auto switches = area.removeFromLeft (100).withSizeKeepingCentre (100, 24 * 2 + 10);
    enableSwitch.setBounds (switches.removeFromTop (24));
    slopeSwitch.setBounds (switches.removeFromBottom (24));
    area.removeFromLeft (10);
    const int knobW = area.getWidth() / 3;
    cutoffKnob.setBounds (area.removeFromLeft (knobW));
    resonanceKnob.setBounds (area.removeFromLeft (knobW));
    keytrackKnob.setBounds (area);
}
