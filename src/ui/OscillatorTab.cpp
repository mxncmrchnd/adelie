#include "OscillatorTab.h"
#include "Style.h"
#include "Parameters.h"
#include "dsp/Oscillator.h"

namespace
{
    juce::String id (int oscIndex, const char* suffix) { return ParamIDs::osc (oscIndex, suffix); }
}

OscillatorTab::OscillatorTab (int oscIndex, juce::AudioProcessorValueTreeState& state)
    : apvts (state),
      waveParamID (id (oscIndex, ParamIDs::oscWave)),
      enableSwitch (state, id (oscIndex, ParamIDs::oscEnabled),    { "OFF", "ON" }),
      volume       (state, id (oscIndex, ParamIDs::oscVolume),     "Volume"),
      octave       (state, id (oscIndex, ParamIDs::oscOctave),     "Octave"),
      semitone     (state, id (oscIndex, ParamIDs::oscPitch),      "Semi"),
      fine         (state, id (oscIndex, ParamIDs::oscFine),       "Fine"),
      pan          (state, id (oscIndex, ParamIDs::oscPan),        "Pan"),
      pulseWidth   (state, id (oscIndex, ParamIDs::oscPulseWidth), "Width"),
      unison       (state, id (oscIndex, ParamIDs::oscVoices),     "Unison"),
      detune       (state, id (oscIndex, ParamIDs::oscDetune),     "Detune"),
      spread       (state, id (oscIndex, ParamIDs::oscSpread),     "Spread"),
      phase        (state, id (oscIndex, ParamIDs::oscPhase),      "Phase") {
    addAndMakeVisible (enableSwitch);
    // Wave buttons
    for (int w = 0; w < numWaves; ++w) {
        waveButtons[w].onClick = [this, w] {
            if (auto* param = apvts.getParameter (waveParamID))
                param->setValueNotifyingHost (param->convertTo0to1 ((float) w));
            updateWaveButtons();
        };
        addAndMakeVisible (waveButtons[w]);
    }
    for (auto* c : std::initializer_list<juce::Component*> { &volume, &octave, &semitone, &fine, &pan, &pulseWidth,
                                                           &unison, &detune, &spread, &phase })
        addAndMakeVisible (c);
    // Value texts
    unison.setTextFormat ([] (double v) { const int n = juce::roundToInt (v); return n == 1 ? juce::String ("Off")
                                                                                          : juce::String (n) + " voices"; },
                          [] (const juce::String& text) { return juce::jmax (1.0, text.getDoubleValue()); });
    octave.setTextFormat ([] (double v) { const int n = juce::roundToInt (v); return (n > 0 ? "+" : "") + juce::String (n) + " oct"; },
                          [] (const juce::String& text) { return text.getDoubleValue(); });
    semitone.setTextFormat ([] (double v) { const int n = juce::roundToInt (v); return (n > 0 ? "+" : "") + juce::String (n) + " st"; },
                            [] (const juce::String& text) { return text.getDoubleValue(); });
    volume.setTextFormat ([] (double v) { return juce::String (juce::roundToInt (v * 100.0)) + " %"; },
                          [] (const juce::String& text) { return text.getDoubleValue() / 100.0; });
    spread.setTextFormat ([] (double v) { return juce::String (juce::roundToInt (v * 100.0)) + " %"; },
                          [] (const juce::String& text) { return text.getDoubleValue() / 100.0; });
    fine.setTextFormat   ([] (double v) { return juce::String (v, 1) + " ct"; });
    detune.setTextFormat ([] (double v) { return juce::String (v, 1) + " ct"; });
    pan.setTextFormat ([] (double v) {
        const int percent = juce::roundToInt (std::abs (v) * 100.0);
        return percent == 0 ? juce::String ("C") : (v < 0.0 ? "L" : "R") + juce::String (percent);
    });
    pulseWidth.setTextFormat ([] (double v) { return juce::String (juce::roundToInt (v * 100.0)) + " %"; },
                              [] (const juce::String& text) { return text.getDoubleValue() / 100.0; });
    pulseWidth.slider.setTooltip ("Pulse width (pulse wave only)");
    phase.box.setTooltip ("Start phase of each note: Free keeps running, Random varies each unison voice, Reset starts at 0");
    // Modulation by osc 1
    if (oscIndex > 0) {
        const juce::String modTip = "Uses osc 1 as modulator. Osc 1 must be on; set its volume to 0 to hear only the result.";
        sync = std::make_unique<SegmentedControl> (state, id (oscIndex, ParamIDs::oscSync), juce::StringArray { "SYNC" });
        ring = std::make_unique<SegmentedControl> (state, id (oscIndex, ParamIDs::oscRing), juce::StringArray { "RING" });
        fm   = std::make_unique<LabelledKnob>     (state, id (oscIndex, ParamIDs::oscFm),   "FM");
        sync->setTooltip ("Hard sync to osc 1. " + modTip);
        ring->setTooltip ("Ring mod with osc 1. " + modTip);
        fm->slider.setTooltip ("FM from osc 1. " + modTip);
        fm->setTextFormat ([] (double v) { return juce::String (juce::roundToInt (v * 100.0)) + " %"; },
                           [] (const juce::String& text) { return text.getDoubleValue() / 100.0; });
        addAndMakeVisible (*sync);
        addAndMakeVisible (*ring);
        addAndMakeVisible (*fm);
    }
    apvts.addParameterListener (waveParamID, this);
    updateWaveButtons();
}

OscillatorTab::~OscillatorTab() {
    apvts.removeParameterListener (waveParamID, this);
}

void OscillatorTab::parameterChanged (const juce::String&, float) {
    // may be called from the audio thread: update the buttons on the message thread
    juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<OscillatorTab> (this)] {
        if (safe != nullptr)
            safe->updateWaveButtons();
    });
}

void OscillatorTab::updateWaveButtons() {
    const int current = (int) apvts.getRawParameterValue (waveParamID)->load();
    for (int i = 0; i < numWaves; ++i)
        waveButtons[i].setSelected (i == current);
    pulseWidth.setEnabled (current == OscWave::pulse);
}

void OscillatorTab::resized() {
    auto area = getLocalBounds().reduced (10, 8);
    // Top row: on/off + wave buttons
    auto topRow = area.removeFromTop (34);
    enableSwitch.setBounds (topRow.removeFromLeft (84).withSizeKeepingCentre (84, 24));
    topRow.removeFromLeft (10);
    const int waveW = topRow.getWidth() / numWaves;
    for (auto& button : waveButtons)
        button.setBounds (topRow.removeFromLeft (waveW).reduced (2, 0));
    area.removeFromTop (6);
    // Two rows of six columns
    const int rowH = area.getHeight() / 2;
    auto row1 = area.removeFromTop (rowH);
    auto row2 = area;
    const int colW = row1.getWidth() / 6;
    for (auto* c : std::initializer_list<juce::Component*> { &volume, &octave, &semitone, &fine, &pan })
        c->setBounds (row1.removeFromLeft (colW));
    pulseWidth.setBounds (row1);
    unison.setBounds (row2.removeFromLeft (colW));
    detune.setBounds (row2.removeFromLeft (colW));
    spread.setBounds (row2.removeFromLeft (colW));
    phase.setBounds  (row2.removeFromLeft (colW).reduced (4, 0).withSizeKeepingCentre (colW - 8, LabelledChoice::preferredHeight));
    if (sync != nullptr) {
        auto toggles = row2.removeFromLeft (colW).reduced (6, 0).withSizeKeepingCentre (colW - 12, 56);
        sync->setBounds (toggles.removeFromTop (24));
        ring->setBounds (toggles.removeFromBottom (24));
        fm->setBounds (row2);
    }
}
