#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <BinaryData.h>
#include <juce_gui_extra/juce_gui_extra.h>

// Helpers
// Font loading
static juce::Font getManropeRegularFont (float size) {
    static auto typeface = juce::Typeface::createSystemTypefaceFor (
        BinaryData::ManropeRegular_ttf, BinaryData::ManropeRegular_ttfSize);
    return juce::Font (juce::FontOptions (typeface)).withHeight (size);
}
// Colors
static juce::Colour grey()     { return juce::Colour (128, 128, 128); }
static juce::Colour darkBg()   { return juce::Colour (0xff1a1a1a); }
static juce::Colour panelBg()  { return juce::Colour (0xff222222); }
static juce::Colour border()   { return juce::Colour (0xff444444); }
static juce::Colour dimGrey()  { return juce::Colour (0xff555555); }
static juce::Colour darkBtn()  { return juce::Colour (0xff2a2a2a); }
// Knobs
static void styleKnob (juce::Slider& s) {
    s.setSliderStyle (juce::Slider::RotaryVerticalDrag);
    s.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 50, 16);
    s.setColour (juce::Slider::textBoxTextColourId,    grey());
    s.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    s.setColour (juce::Slider::rotarySliderFillColourId,    grey());
    s.setColour (juce::Slider::rotarySliderOutlineColourId, juce::Colour (0xff333333));
}
// Labels
static void styleLabel (juce::Label& l, const juce::String& text) {
    l.setText (text, juce::dontSendNotification);
    l.setJustificationType (juce::Justification::centred);
    l.setFont (getManropeRegularFont (11.0f));
    l.setColour (juce::Label::textColourId, grey());
}
// Buttons for rates
static void styleRateButton (juce::TextButton& b, const juce::String& text) {
    b.setButtonText (text);
    b.setClickingTogglesState (false);
    b.setColour (juce::TextButton::buttonColourId,  darkBtn());
    b.setColour (juce::TextButton::textColourOffId, dimGrey());
}

// WaveButton
void WaveButton::drawWavePreview (juce::Graphics& g, juce::Rectangle<float> bounds, int waveType) {
    juce::Path path;
    int steps = (int) bounds.getWidth();
    for (int i = 0; i <= steps; ++i) {
        float t = (float) i / (float) steps;
        float phase = t * 1.5f;
        float y = 0.5f;
        switch (waveType){
            case 0: // Sine
                y = 0.5f - 0.4f * std::sin (phase * juce::MathConstants<float>::twoPi);
                break;
            case 1: // Saw
            {
                float p = std::fmod (phase, 1.0f);
                y = 0.5f - 0.4f * (2.0f * p - 1.0f);
                break;
            }
            case 2: // Triangle
            {
                float p = std::fmod (phase, 1.0f);
                float tri = (p < 0.5f) ? (4.0f * p - 1.0f) : (3.0f - 4.0f * p);
                y = 0.5f - 0.4f * tri;
                break;
            }
            case 3: // Square
            {
                float p = std::fmod (phase, 1.0f);
                y = 0.5f - 0.4f * (p < 0.5f ? 1.0f : -1.0f);
                break;
            }
            case 4: // Noise — deterministic display
            {
                static const float noiseTab[] = {
                    0.3f, 0.75f, 0.2f, 0.85f, 0.45f, 0.6f, 0.15f, 0.9f,
                    0.5f, 0.3f,  0.7f, 0.25f, 0.8f,  0.4f, 0.65f, 0.1f,
                    0.95f, 0.55f, 0.35f, 0.7f
                };
                int xi = (int) (t * 19.0f);
                xi = juce::jlimit (0, 19, xi);
                y = noiseTab[xi];
                break;
            }
            default:
                y = 0.5f - 0.4f * std::sin (phase * juce::MathConstants<float>::twoPi);
        }
        float x   = bounds.getX() + t * bounds.getWidth();
        float yPos = bounds.getY() + y * bounds.getHeight();
        if (i == 0) path.startNewSubPath (x, yPos);
        else        path.lineTo (x, yPos);
    }
    g.strokePath (path, juce::PathStrokeType (1.5f));
}

void WaveButton::paint (juce::Graphics& g) {
    auto bounds = getLocalBounds().toFloat().reduced (2.0f);
    g.setColour (selected ? juce::Colour (0xff3a3a3a) : darkBtn());
    g.fillRoundedRectangle (bounds, 4.0f);
    g.setColour (selected ? border() : juce::Colour (0xff333333));
    g.drawRoundedRectangle (bounds, 4.0f, 1.0f);
    auto curveBounds = bounds.reduced (4.0f, 5.0f);
    g.setColour (selected ? grey() : dimGrey());
    drawWavePreview (g, curveBounds, waveIndex);
}

// OscillatorStrip
OscillatorStrip::OscillatorStrip (int i, AdelieAudioProcessor& p)
    : oscIndex (i), processorRef (p), idPrefix ("osc" + juce::String (i + 1) + "_") {
    // Enable button
    enableButton.setButtonText (juce::String(oscIndex + 1));
    enableButton.setClickingTogglesState (true);
    enableButton.setColour (juce::TextButton::buttonOnColourId, juce::Colour (0xff3a3a3a));
    enableButton.setColour (juce::TextButton::buttonColourId, darkBtn());
    enableButton.setColour (juce::TextButton::textColourOnId, grey());
    enableButton.setColour (juce::TextButton::textColourOffId, dimGrey());
    addAndMakeVisible (enableButton);
    enableAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (
        p.apvts, idPrefix + "enabled", enableButton);
    // Wave buttons
    for (int w = 0; w < numWaves; ++w) {
        waveButtons[w].onClick = [this, w]() {
            auto* param = processorRef.apvts.getParameter (idPrefix + "wave");
            if (param) param->setValueNotifyingHost (param->convertTo0to1 ((float) w));
            updateWaveButtons();
        };
        addAndMakeVisible (waveButtons[w]);
    }
    // Knobs
    styleKnob (volumeKnob);  addAndMakeVisible (volumeKnob);
    styleKnob (pitchKnob);   pitchKnob.setSliderStyle (juce::Slider::LinearVertical);
                              pitchKnob.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 40, 16);
                              pitchKnob.setColour (juce::Slider::textBoxTextColourId, grey());
                              pitchKnob.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
                              pitchKnob.setColour (juce::Slider::trackColourId, grey());
                              addAndMakeVisible (pitchKnob);
    styleKnob (detuneKnob);  addAndMakeVisible (detuneKnob);
    styleKnob (voicesKnob);  voicesKnob.setSliderStyle (juce::Slider::LinearHorizontal);
                              voicesKnob.setTextBoxStyle (juce::Slider::TextBoxLeft, false, 20, 16);
                              voicesKnob.setColour (juce::Slider::textBoxTextColourId, grey());
                              voicesKnob.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
                              voicesKnob.setColour (juce::Slider::trackColourId, grey());
                              addAndMakeVisible (voicesKnob);
    styleKnob (spreadKnob);  addAndMakeVisible (spreadKnob);
    // Labels
    styleLabel (volumeLabel,  "Vol");    addAndMakeVisible (volumeLabel);
    styleLabel (pitchLabel,   "Pitch");  addAndMakeVisible (pitchLabel);
    styleLabel (detuneLabel,  "Det");    addAndMakeVisible (detuneLabel);
    styleLabel (voicesLabel,  "Voices"); addAndMakeVisible (voicesLabel);
    styleLabel (spreadLabel,  "Spread"); addAndMakeVisible (spreadLabel);
    // Attachments
    volumeAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
        p.apvts, idPrefix + "volume", volumeKnob);
    pitchAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
        p.apvts, idPrefix + "pitch", pitchKnob);
    detuneAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
        p.apvts, idPrefix + "detune", detuneKnob);
    voicesAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
        p.apvts, idPrefix + "voices", voicesKnob);
    spreadAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
        p.apvts, idPrefix + "spread", spreadKnob);
    processorRef.apvts.addParameterListener (idPrefix + "wave", this);
    updateWaveButtons();
}

OscillatorStrip::~OscillatorStrip() {
    processorRef.apvts.removeParameterListener (idPrefix + "wave", this);
    // Clear callbacks that capture 'this'
    for (int w = 0; w < numWaves; ++w)
        waveButtons[w].onClick = nullptr;
    // Reset all attachments before their components are destroyed
    volumeAttachment.reset();
    pitchAttachment.reset();
    detuneAttachment.reset();
    voicesAttachment.reset();
    spreadAttachment.reset();
    enableAttachment.reset();
}

void OscillatorStrip::parameterChanged (const juce::String&, float) {
    juce::MessageManager::callAsync ([safe = juce::Component::SafePointer(this)]() {
        if (safe != nullptr)
            safe->updateWaveButtons();
    });
}

void OscillatorStrip::updateWaveButtons() {
    int current = (int) processorRef.apvts.getRawParameterValue (idPrefix + "wave")->load();
    for (int i = 0; i < numWaves; ++i)
        waveButtons[i].setSelected (i == current);
}

void OscillatorStrip::paint (juce::Graphics& g) {
    auto bounds = getLocalBounds().toFloat().reduced (2.0f);
    g.setColour (panelBg());
    g.fillRoundedRectangle (bounds, 6.0f);
    g.setColour (border());
    g.drawRoundedRectangle (bounds, 6.0f, 0.5f);
}

void OscillatorStrip::resized() {
    auto area = getLocalBounds().reduced (4);
    // Top row: enable + label space + wave buttons
    auto topRow = area.removeFromTop (32);
    auto btnArea = topRow.removeFromLeft (28);
    enableButton.setBounds (btnArea.withSizeKeepingCentre (24, 24));
    int waveW = topRow.getWidth() / numWaves;
    for (int i = 0; i < numWaves; ++i)
        waveButtons[i].setBounds (topRow.removeFromLeft (waveW).reduced (2));
    area.removeFromTop (4);
    // Bottom row: 5 controls
    int colW = area.getWidth() / 5;
    auto volArea = area.removeFromLeft (colW);
    volumeLabel.setBounds (volArea.removeFromBottom (14));
    volumeKnob.setBounds  (volArea);
    auto pitchArea = area.removeFromLeft (colW);
    pitchLabel.setBounds (pitchArea.removeFromBottom (14));
    pitchKnob.setBounds  (pitchArea);
    auto detArea = area.removeFromLeft (colW);
    detuneLabel.setBounds (detArea.removeFromBottom (14));
    detuneKnob.setBounds  (detArea);
    auto voicesArea = area.removeFromLeft (colW);
    voicesLabel.setBounds (voicesArea.removeFromBottom (14));
    voicesKnob.setBounds  (voicesArea);
    auto spreadArea = area;
    spreadLabel.setBounds (spreadArea.removeFromBottom (14));
    spreadKnob.setBounds  (spreadArea);
}

// ADSRDisplay
ADSRDisplay::ADSRDisplay (juce::AudioProcessorValueTreeState& a) : apvts (a) {
    for (auto* id : { "attack", "decay", "sustain", "release" })
        apvts.addParameterListener (id, this);
}

ADSRDisplay::~ADSRDisplay() {
    for (auto* id : { "attack", "decay", "sustain", "release" })
        apvts.removeParameterListener (id, this);
}

void ADSRDisplay::parameterChanged (const juce::String&, float) {
    juce::MessageManager::callAsync ([safe = juce::Component::SafePointer(this)]() {
        if (safe != nullptr)
            safe->repaint();
    });
}

void ADSRDisplay::paint (juce::Graphics& g) {
    auto bounds = getLocalBounds().toFloat().reduced (2.0f);
    g.setColour (juce::Colour (0xff0d0d0d));
    g.fillRoundedRectangle (bounds, 6.0f);
    g.setColour (border());
    g.drawRoundedRectangle (bounds, 6.0f, 0.5f);
    float attack  = apvts.getRawParameterValue ("attack") ->load();
    float decay   = apvts.getRawParameterValue ("decay")  ->load();
    float sustain = apvts.getRawParameterValue ("sustain")->load();
    float release = apvts.getRawParameterValue ("release")->load();
    float sDuration = std::max (0.3f, (attack + decay) * 0.4f);
    float total     = attack + decay + sDuration + release;
    float w = bounds.getWidth(), h = bounds.getHeight();
    float x0 = bounds.getX(), bot = bounds.getBottom(), top = bounds.getY() + 3.0f;
    float aX = x0 + (attack / total) * w;
    float dX = x0 + ((attack + decay) / total) * w;
    float sX = x0 + ((attack + decay + sDuration) / total) * w;
    float rX = x0 + w;
    float sY = bot - sustain * (bot - top);
    juce::Path path;
    path.startNewSubPath (x0,  bot);
    path.lineTo (aX,  top);
    path.lineTo (dX,  sY);
    path.lineTo (sX,  sY);
    path.lineTo (rX,  bot);
    juce::Path fill = path;
    fill.lineTo (rX, bot);
    fill.lineTo (x0, bot);
    fill.closeSubPath();
    g.setColour (juce::Colour (0x33808080));
    g.fillPath (fill);
    g.setColour (grey());
    g.strokePath (path, juce::PathStrokeType (1.5f));
}

// LFOSection
LFOSection::LFOSection (const juce::String& pfx, const juce::String& ttl, AdelieAudioProcessor& p)
    : prefix (pfx), title (ttl), processorRef (p) {
    // Wave buttons
    for (int i = 0; i < numLFOWaves; ++i) {
        lfoWaveButtons[i].onClick = [this, i]() {
            auto* param = processorRef.apvts.getParameter (prefix + "_wave");
            if (param) param->setValueNotifyingHost (param->convertTo0to1 ((float) i));
            updateWaveButtons();
        };
        addAndMakeVisible (lfoWaveButtons[i]);
    }
    // Depth knob
    styleKnob (depthKnob);
    addAndMakeVisible (depthKnob);
    styleLabel (depthLabel, "Depth");
    addAndMakeVisible (depthLabel);
    depthAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
        p.apvts, prefix + "_depth", depthKnob);
    // Rate buttons
    for (int i = 0; i < numRateButtons; ++i) {
        styleRateButton (rateButtons[i], rateLabels[i]);
        rateButtons[i].onClick = [this, i]() {
            auto* param = processorRef.apvts.getParameter (prefix + "_rate");
            if (param) param->setValueNotifyingHost (param->convertTo0to1 ((float) i));
            updateRateButtons();
        };
        addAndMakeVisible (rateButtons[i]);
    }
    processorRef.apvts.addParameterListener (prefix + "_wave", this);
    processorRef.apvts.addParameterListener (prefix + "_rate", this);
    updateWaveButtons();
    updateRateButtons();
}

LFOSection::~LFOSection() {
    processorRef.apvts.removeParameterListener (prefix + "_wave", this);
    processorRef.apvts.removeParameterListener (prefix + "_rate", this);
    // Clear callbacks that capture 'this'
    for (int i = 0; i < numLFOWaves; ++i)
        lfoWaveButtons[i].onClick = nullptr;
    for (int i = 0; i < numRateButtons; ++i)
        rateButtons[i].onClick = nullptr;
    // Reset attachment before its component is destroyed
    depthAttachment.reset();
}

void LFOSection::parameterChanged (const juce::String& paramID, float) {
    juce::MessageManager::callAsync (
    [safe = juce::Component::SafePointer(this), paramID]() {
        if (safe == nullptr)
            return;
        if (paramID == safe->prefix + "_wave")
            safe->updateWaveButtons();
        if (paramID == safe->prefix + "_rate")
            safe->updateRateButtons();
        safe->repaint();
    });
}

void LFOSection::updateWaveButtons() {
    int current = (int) processorRef.apvts.getRawParameterValue (prefix + "_wave")->load();
    for (int i = 0; i < numLFOWaves; ++i)
        lfoWaveButtons[i].setSelected (i == current);
}

void LFOSection::updateRateButtons() {
    int current = (int) processorRef.apvts.getRawParameterValue (prefix + "_rate")->load();
    for (int i = 0; i < numRateButtons; ++i) {
        bool sel = (i == current);
        rateButtons[i].setColour (juce::TextButton::buttonColourId,  sel ? juce::Colour (0xff3a3a3a) : darkBtn());
        rateButtons[i].setColour (juce::TextButton::textColourOffId, sel ? grey() : dimGrey());
    }
}

void LFOSection::paint (juce::Graphics& g) {
    auto bounds = getLocalBounds().toFloat().reduced (2.0f);
    g.setColour (panelBg());
    g.fillRoundedRectangle (bounds, 6.0f);
    g.setColour (border());
    g.drawRoundedRectangle (bounds, 6.0f, 0.5f);
    // Title
    g.setFont (getManropeRegularFont (11.0f));
    g.setColour (grey());
    g.drawText (title, 8, 4, 100, 14, juce::Justification::centredLeft);
    // LFO wave preview (top right of section)
    int waveType = (int) processorRef.apvts.getRawParameterValue (prefix + "_wave")->load();
    auto previewBounds = juce::Rectangle<float> (
        bounds.getRight() - 80.0f, bounds.getY() + 4.0f, 70.0f, 20.0f);
    g.setColour (juce::Colour (0xff0d0d0d));
    g.fillRoundedRectangle (previewBounds, 3.0f);
    g.setColour (border());
    g.drawRoundedRectangle (previewBounds, 3.0f, 0.5f);
    g.setColour (grey());
    WaveButton::drawWavePreview (g, previewBounds.reduced (4.0f, 4.0f), waveType);
}

void LFOSection::resized() {
    auto area = getLocalBounds().reduced (4);
    area.removeFromTop (22); // space for title row
    // Wave buttons on the left
    auto waveArea = area.removeFromLeft (area.getWidth() / 3);
    int wBtnH = waveArea.getHeight() / numLFOWaves;
    for (int i = 0; i < numLFOWaves; ++i)
        lfoWaveButtons[i].setBounds (waveArea.removeFromTop (wBtnH).reduced (2));
    // Depth knob in the middle
    auto depthArea = area.removeFromLeft (60);
    depthLabel.setBounds (depthArea.removeFromBottom (14));
    depthKnob.setBounds  (depthArea);
    // Rate buttons on the right
    area.removeFromLeft (4);
    int rBtnH = area.getHeight() / numRateButtons;
    for (int i = 0; i < numRateButtons; ++i)
        rateButtons[i].setBounds (area.removeFromTop (rBtnH).reduced (2));
}

// FilterDisplay
static const char* const filterParamIDs[] = {
    "lp_enabled", "lp_cutoff", "lp_resonance", "lp_slope",
    "hp_enabled", "hp_cutoff", "hp_resonance", "hp_slope"
};

FilterDisplay::FilterDisplay (juce::AudioProcessorValueTreeState& a) : apvts (a) {
    for (auto* id : filterParamIDs)
        apvts.addParameterListener (id, this);
}

FilterDisplay::~FilterDisplay() {
    for (auto* id : filterParamIDs)
        apvts.removeParameterListener (id, this);
}

void FilterDisplay::parameterChanged (const juce::String&, float) {
    juce::MessageManager::callAsync ([safe = juce::Component::SafePointer(this)]() {
        if (safe != nullptr)
            safe->repaint();
    });
}

void FilterDisplay::paint (juce::Graphics& g) {
    auto bounds = getLocalBounds().toFloat().reduced (2.0f);
    g.setColour (juce::Colour (0xff0d0d0d));
    g.fillRoundedRectangle (bounds, 6.0f);
    g.setColour (border());
    g.drawRoundedRectangle (bounds, 6.0f, 0.5f);
    auto load = [this] (const char* id) { return apvts.getRawParameterValue (id)->load(); };
    bool  lpEnabled = load ("lp_enabled") > 0.5f;
    bool  hpEnabled = load ("hp_enabled") > 0.5f;
    float lpCutoff  = load ("lp_cutoff");
    float hpCutoff  = std::min (load ("hp_cutoff"), lpCutoff);
    int   lpSlope   = (int) load ("lp_slope");
    int   hpSlope   = (int) load ("hp_slope");
    float lpQ[2], hpQ[2];
    VoiceFilter::getStageQs (lpSlope, load ("lp_resonance"), lpQ[0], lpQ[1]);
    VoiceFilter::getStageQs (hpSlope, load ("hp_resonance"), hpQ[0], hpQ[1]);
    // Magnitude of one 2nd-order stage (analog prototype), w = f / cutoff
    auto stageMag = [] (float w, float q, bool highPass) {
        float re = 1.0f - w * w, im = w / q;
        float num = highPass ? w * w : 1.0f;
        return num / std::sqrt (re * re + im * im);
    };
    auto responseDb = [&] (float freq) {
        float mag = 1.0f;
        if (hpEnabled) {
            float w = freq / hpCutoff;
            mag *= stageMag (w, hpQ[0], true);
            if (hpSlope == 1) mag *= stageMag (w, hpQ[1], true);
        }
        if (lpEnabled) {
            float w = freq / lpCutoff;
            mag *= stageMag (w, lpQ[0], false);
            if (lpSlope == 1) mag *= stageMag (w, lpQ[1], false);
        }
        return juce::Decibels::gainToDecibels (mag, -100.0f);
    };
    // Map frequency (20-20000 Hz) to x using log scale
    auto freqToX = [&] (float freq) -> float{
        return bounds.getX() + bounds.getWidth() *
               std::log10 (freq / 20.0f) / std::log10 (1000.0f);
    };
    float left  = bounds.getX();
    float right = bounds.getRight();
    float top   = bounds.getY() + 4.0f;
    float bot   = bounds.getBottom() - 4.0f;
    // Vertical scale: +18 dB at the top, -30 dB at the bottom (leaves room for resonance peaks)
    constexpr float maxDb = 18.0f, minDb = -30.0f;
    auto dbToY = [&] (float db) {
        return juce::jmap (juce::jlimit (minDb, maxDb, db), maxDb, minDb, top, bot);
    };
    juce::Path response;
    const int steps = juce::jmax (2, (int) (right - left));
    for (int i = 0; i <= steps; ++i) {
        float x    = left + (right - left) * (float) i / (float) steps;
        float freq = 20.0f * std::pow (1000.0f, (float) i / (float) steps);
        float y    = dbToY (responseDb (freq));
        if (i == 0) response.startNewSubPath (x, y);
        else        response.lineTo (x, y);
    }
    juce::Path fill = response;
    fill.lineTo (right, bot);
    fill.lineTo (left,  bot);
    fill.closeSubPath();
    g.setColour (juce::Colour (0x33808080));
    g.fillPath (fill);
    g.setColour (grey());
    g.strokePath (response, juce::PathStrokeType (1.5f));
    // Frequency labels
    g.setFont (getManropeRegularFont (9.0f));
    g.setColour (dimGrey());
    for (float freq : { 100.0f, 1000.0f, 10000.0f }) {
        float x = freqToX (freq);
        juce::String label = freq >= 1000.0f ? juce::String ((int)(freq/1000)) + " kHz" : juce::String ((int)freq) + " Hz";
        g.drawText (label, (int)x - 25, (int)bounds.getBottom() - 14, 50, 12, juce::Justification::centred);
    }
}

// AdelieAudioProcessorEditor
AdelieAudioProcessorEditor::AdelieAudioProcessorEditor (AdelieAudioProcessor& p)
    : AudioProcessorEditor (&p),
      processorRef (p),
      osc1Strip (0, p),
      osc2Strip (1, p),
      osc3Strip (2, p),
      adsrDisplay (p.apvts),
      lfoAmpSection   ("lfoAmp",   "LFO AMP",   p),
      lfoPitchSection ("lfoPitch", "LFO PITCH", p),
      filterDisplay (p.apvts),
      keyboardComponent (p.keyboardState, juce::MidiKeyboardComponent::horizontalKeyboard) {
    setBufferedToImage (true);
    setSize (1000, 520);
    setOpaque (true);
    addAndMakeVisible (osc1Strip);
    addAndMakeVisible (osc2Strip);
    addAndMakeVisible (osc3Strip);
    // ADSR
    addAndMakeVisible (adsrDisplay);
    styleKnob (attackKnob);  attackKnob.setNumDecimalPlacesToDisplay (3);  styleLabel (attackLabel,  "Attack"); addAndMakeVisible (attackKnob);  addAndMakeVisible (attackLabel);
    styleKnob (decayKnob);   decayKnob.setNumDecimalPlacesToDisplay (3);   styleLabel (decayLabel,   "Decay"); addAndMakeVisible (decayKnob);   addAndMakeVisible (decayLabel);
    styleKnob (sustainKnob); sustainKnob.setNumDecimalPlacesToDisplay (3); styleLabel (sustainLabel, "Sustain"); addAndMakeVisible (sustainKnob); addAndMakeVisible (sustainLabel);
    styleKnob (releaseKnob); releaseKnob.setNumDecimalPlacesToDisplay (3); styleLabel (releaseLabel, "Release"); addAndMakeVisible (releaseKnob); addAndMakeVisible (releaseLabel);
    attackAttachment  = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (p.apvts, "attack",  attackKnob);
    decayAttachment   = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (p.apvts, "decay",   decayKnob);
    sustainAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (p.apvts, "sustain", sustainKnob);
    releaseAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (p.apvts, "release", releaseKnob);
    // Set custom text formatters AFTER attachments (SliderAttachment overrides textFromValueFunction)
    attackKnob.textFromValueFunction = [] (double v)  { return juce::String (v, 3) + " s"; };
    decayKnob.textFromValueFunction = [] (double v)   { return juce::String (v, 3) + " s"; };
    releaseKnob.textFromValueFunction = [] (double v) { return juce::String (v, 3) + " s"; };
    sustainKnob.textFromValueFunction = [] (double v) { return juce::String (v, 3); };
    attackKnob.updateText();
    decayKnob.updateText();
    sustainKnob.updateText();
    releaseKnob.updateText();
    addAndMakeVisible (lfoAmpSection);
    addAndMakeVisible (lfoPitchSection);
    // Filters
    addAndMakeVisible (filterDisplay);
    lpEnabledButton.setButtonText ("LP");
    lpEnabledButton.setClickingTogglesState (true);
    lpEnabledButton.setColour (juce::TextButton::buttonOnColourId, juce::Colour (0xff3a3a3a));
    lpEnabledButton.setColour (juce::TextButton::buttonColourId, darkBtn());
    lpEnabledButton.setColour (juce::TextButton::textColourOnId, grey());
    lpEnabledButton.setColour (juce::TextButton::textColourOffId, dimGrey());
    addAndMakeVisible (lpEnabledButton);
    lpEnabledAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (
        p.apvts, "lp_enabled", lpEnabledButton);
    hpEnabledButton.setButtonText ("HP");
    hpEnabledButton.setClickingTogglesState (true);
    hpEnabledButton.setColour (juce::TextButton::buttonOnColourId, juce::Colour (0xff3a3a3a));
    hpEnabledButton.setColour (juce::TextButton::buttonColourId, darkBtn());
    hpEnabledButton.setColour (juce::TextButton::textColourOnId, grey());
    hpEnabledButton.setColour (juce::TextButton::textColourOffId, dimGrey());
    addAndMakeVisible (hpEnabledButton);
    hpEnabledAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (
        p.apvts, "hp_enabled", hpEnabledButton);
    styleKnob (lpCutoffKnob);
    lpCutoffKnob.setColour (juce::Slider::rotarySliderFillColourId, grey());
    lpCutoffKnob.setColour (juce::Slider::rotarySliderOutlineColourId, juce::Colour (0xff333333));
    styleLabel (lpLabel, "LP Cutoff");
    addAndMakeVisible (lpCutoffKnob);
    addAndMakeVisible (lpLabel);
    lpCutoffAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
        p.apvts, "lp_cutoff", lpCutoffKnob);
    styleKnob (hpCutoffKnob);
    hpCutoffKnob.setColour (juce::Slider::rotarySliderFillColourId,    grey());
    hpCutoffKnob.setColour (juce::Slider::rotarySliderOutlineColourId, juce::Colour (0xff333333));
    styleLabel (hpLabel, "HP Cutoff");
    addAndMakeVisible (hpCutoffKnob);
    addAndMakeVisible (hpLabel);
    hpCutoffAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
        p.apvts, "hp_cutoff", hpCutoffKnob);
    // Resonance knobs
    auto setupResKnob = [&] (juce::Slider& knob,
                             std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>& attachment,
                             const char* paramID) {
        styleKnob (knob);
        knob.setTooltip ("Resonance");
        addAndMakeVisible (knob);
        attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (p.apvts, paramID, knob);
        // after the attachment, which overrides textFromValueFunction
        knob.textFromValueFunction = [] (double v) { return "Res " + juce::String (juce::roundToInt (v * 100.0)) + "%"; };
        knob.updateText();
    };
    setupResKnob (lpResKnob, lpResAttachment, "lp_resonance");
    setupResKnob (hpResKnob, hpResAttachment, "hp_resonance");
    // Slope toggles: lit = 24 dB/oct, dim = 12 dB/oct
    auto setupSlopeButton = [&] (juce::TextButton& button,
                                 std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>& attachment,
                                 const char* paramID) {
        button.setButtonText ("24dB");
        button.setTooltip ("Slope: 24 dB/oct when lit, 12 dB/oct when dim");
        button.setClickingTogglesState (true);
        button.setColour (juce::TextButton::buttonOnColourId, juce::Colour (0xff3a3a3a));
        button.setColour (juce::TextButton::buttonColourId,   darkBtn());
        button.setColour (juce::TextButton::textColourOnId,   grey());
        button.setColour (juce::TextButton::textColourOffId,  dimGrey());
        addAndMakeVisible (button);
        attachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (p.apvts, paramID, button);
    };
    setupSlopeButton (lpSlopeButton, lpSlopeAttachment, "lp_slope");
    setupSlopeButton (hpSlopeButton, hpSlopeAttachment, "hp_slope");
    // Filter constraint: HP can't exceed LP
    lpCutoffKnob.onValueChange = [this]() {
        float lp = (float) lpCutoffKnob.getValue();
        float hp = (float) hpCutoffKnob.getValue();
        if (hp > lp) {
            auto* param = processorRef.apvts.getParameter ("hp_cutoff");
            if (param) param->setValueNotifyingHost (param->convertTo0to1 (lp));
        }
    };
    hpCutoffKnob.onValueChange = [this]() {
        float lp = (float) lpCutoffKnob.getValue();
        float hp = (float) hpCutoffKnob.getValue();
        if (hp > lp) {
            auto* param = processorRef.apvts.getParameter ("lp_cutoff");
            if (param) param->setValueNotifyingHost (param->convertTo0to1 (hp));
        }
    };
    // Keyboard
    addAndMakeVisible (keyboardComponent);
    keyboardComponent.setAvailableRange(24, 96);
    keyboardComponent.setLowestVisibleKey(36);
    keyboardComponent.setScrollButtonsVisible (false);
    keyboardComponent.setKeyWidth (25.0f);
    // Poly / Mono mode buttons
    styleLabel (modeLabel, "MODE");
    addAndMakeVisible (modeLabel);
    styleRateButton (polyButton, "POLY");
    polyButton.onClick = [this]() {
        if (auto* param = processorRef.apvts.getParameter ("mono"))
            param->setValueNotifyingHost (0.0f);
        updateMonoButtons();
    };
    addAndMakeVisible (polyButton);
    styleRateButton (monoButton, "MONO");
    monoButton.onClick = [this]() {
        if (auto* param = processorRef.apvts.getParameter ("mono"))
            param->setValueNotifyingHost (1.0f);
        updateMonoButtons();
    };
    addAndMakeVisible (monoButton);
    updateMonoButtons();
    // Glide slider
    glideSlider.setSliderStyle(juce::Slider::LinearVertical);
    glideSlider.setColour(juce::Slider::trackColourId, grey());
    glideSlider.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
    addAndMakeVisible(glideSlider);
    styleLabel(glideLabel, "GLIDE");
    addAndMakeVisible(glideLabel);
    glideAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(p.apvts, "glide", glideSlider);
    // Master volume slider
    masterVolSlider.setSliderStyle (juce::Slider::LinearVertical);
    masterVolSlider.setColour (juce::Slider::trackColourId, grey());
    masterVolSlider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    addAndMakeVisible (masterVolSlider);
    styleLabel (masterVolLabel, "VOL");
    addAndMakeVisible (masterVolLabel);
    masterVolAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
        p.apvts, "master_vol", masterVolSlider);
    // logo
    logoImage = juce::ImageCache::getFromMemory(
        BinaryData::logo_png,
        BinaryData::logo_pngSize
    );
    setResizable (false, false);
    setSize (1000, 520);
    startTimer (100);
}

AdelieAudioProcessorEditor::~AdelieAudioProcessorEditor() {
    stopTimer();
    // Prevent dangling LookAndFeel reference when host destroys the window
    setLookAndFeel (nullptr);
    // Clear lambdas that capture 'this'
    lpCutoffKnob.onValueChange = nullptr;
    hpCutoffKnob.onValueChange = nullptr;
    polyButton.onClick = nullptr;
    monoButton.onClick = nullptr;
    // Reset all attachments before sliders/buttons are destroyed
    lpCutoffAttachment.reset();
    hpCutoffAttachment.reset();
    lpEnabledAttachment.reset();
    hpEnabledAttachment.reset();
    lpResAttachment.reset();
    hpResAttachment.reset();
    lpSlopeAttachment.reset();
    hpSlopeAttachment.reset();
    attackAttachment.reset();
    decayAttachment.reset();
    sustainAttachment.reset();
    releaseAttachment.reset();
    glideAttachment.reset();
}

void AdelieAudioProcessorEditor::timerCallback() {
    stopTimer();
    updateMonoButtons();
    repaint();
    // Force child components to repaint as well
    for (int i = 0; i < getNumChildComponents(); ++i)
        getChildComponent (i)->repaint();
}

void AdelieAudioProcessorEditor::updateMonoButtons() {
    bool isMono = processorRef.apvts.getRawParameterValue ("mono")->load() > 0.5f;
    polyButton.setColour (juce::TextButton::buttonColourId,  !isMono ? juce::Colour (0xff3a3a3a) : darkBtn());
    polyButton.setColour (juce::TextButton::textColourOffId, !isMono ? grey() : dimGrey());
    monoButton.setColour (juce::TextButton::buttonColourId,   isMono ? juce::Colour (0xff3a3a3a) : darkBtn());
    monoButton.setColour (juce::TextButton::textColourOffId,  isMono ? grey() : dimGrey());
}

void AdelieAudioProcessorEditor::paint (juce::Graphics& g) {
    g.fillAll (darkBg());
    if(!logoImage.isNull()){
        g.drawImage (logoImage,
             logoBounds.toFloat(),
             juce::RectanglePlacement::centred | juce::RectanglePlacement::onlyReduceInSize);
    }
}
void AdelieAudioProcessorEditor::resized() {
    auto area = getLocalBounds().reduced (10);
    auto bottomArea = area.removeFromBottom (85); 
    auto logoArea = bottomArea.removeFromRight(60);
    logoBounds = logoArea.reduced (4);
    auto masterArea = bottomArea.removeFromRight (60);
    masterVolLabel.setBounds (masterArea.removeFromTop (18));
    masterVolSlider.setBounds (masterArea);
    bottomArea.removeFromRight (6);
    auto modeGlideArea = bottomArea.removeFromRight(90);
    auto modeArea = modeGlideArea.removeFromLeft (52);
    modeLabel.setBounds (modeArea.removeFromTop (16));
    int btnH = modeArea.getHeight() / 2;
    polyButton.setBounds (modeArea.removeFromTop (btnH).reduced (1, 1));
    monoButton.setBounds (modeArea.reduced (1, 1));
    modeGlideArea.removeFromLeft(4);
    glideLabel.setBounds(modeGlideArea.removeFromTop(16));
    glideSlider.setBounds(modeGlideArea.reduced(3,0));
    bottomArea.removeFromRight (6);
    keyboardComponent.setBounds (bottomArea.reduced (0, 5));
    area.removeFromBottom (10);
    auto leftSide = area.removeFromLeft (area.getWidth() * 0.60f);
    auto rightSide = area;
    rightSide.removeFromLeft (10);
    int oscH = leftSide.getHeight() / 3;
    osc1Strip.setBounds (leftSide.removeFromTop (oscH));
    osc2Strip.setBounds (leftSide.removeFromTop (oscH));
    osc3Strip.setBounds (leftSide);
    adsrDisplay.setBounds (rightSide.removeFromTop (60));
    auto adsrKnobs = rightSide.removeFromTop (90);
    int knobW = adsrKnobs.getWidth() / 4;
    auto layoutKnob = [] (juce::Rectangle<int> area,
                        juce::Slider& knob,
                        juce::Label& label) {
        auto labelArea = area.removeFromBottom (16);
        label.setBounds (labelArea);
        knob.setBounds (area);
    };
    layoutKnob (adsrKnobs.removeFromLeft (knobW), attackKnob, attackLabel);
    layoutKnob (adsrKnobs.removeFromLeft (knobW), decayKnob, decayLabel);
    layoutKnob (adsrKnobs.removeFromLeft (knobW), sustainKnob, sustainLabel);
    layoutKnob (adsrKnobs, releaseKnob, releaseLabel);
    auto lfoRow = rightSide.removeFromTop (130).reduced (0, 5);
    lfoAmpSection.setBounds (lfoRow.removeFromLeft (lfoRow.getWidth() / 2).reduced (2, 0));
    lfoPitchSection.setBounds (lfoRow.reduced (2, 0));
    filterDisplay.setBounds (rightSide.removeFromTop (35));
    auto filterControls = rightSide;
    int fHalf = filterControls.getWidth() / 2;
    // Each half: [enable | 24dB] on top, [cutoff | resonance] knobs below
    auto layoutFilter = [] (juce::Rectangle<int> zone, juce::TextButton& enable, juce::TextButton& slope,
                            juce::Slider& cutoffKnob, juce::Slider& resKnob) {
        auto buttons = zone.removeFromTop (20);
        slope.setBounds  (buttons.removeFromRight (44));
        buttons.removeFromRight (4);
        enable.setBounds (buttons);
        cutoffKnob.setBounds (zone.removeFromLeft (zone.getWidth() / 2));
        resKnob.setBounds    (zone);
    };
    layoutFilter (filterControls.removeFromLeft (fHalf).reduced (2),
                  lpEnabledButton, lpSlopeButton, lpCutoffKnob, lpResKnob);
    layoutFilter (filterControls.reduced (2),
                  hpEnabledButton, hpSlopeButton, hpCutoffKnob, hpResKnob);
}