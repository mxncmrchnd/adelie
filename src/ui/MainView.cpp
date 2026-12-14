#include "ui/MainView.h"
#include <BinaryData.h>

namespace
{
    constexpr int lowestKey  = 24;  // C1
    constexpr int highestKey = 96;  // C7
    constexpr int numWhiteKeys = 43; // white keys from C1 to C7
    constexpr int gap = 10;
    constexpr int stripHeight = 64; // bottom strip (keyboard 48 px high)
}

// TabPanel
TabPanel::TabPanel() : juce::TabbedComponent (juce::TabbedButtonBar::TabsAtTop) {
    setOutline (0);
    setIndent (0);
    setTabBarDepth (30);
}

void TabPanel::addPage (const juce::String& name, juce::Component& page) {
    addTab (name, juce::Colours::transparentBlack, &page, false);
}

void TabPanel::paint (juce::Graphics& g) {
    Style::panel (g, getLocalBounds());
}

void TabPanel::resized() {
    juce::TabbedComponent::resized();
    // tabs inset from the rounded corners
    auto& bar = getTabbedButtonBar();
    bar.setBounds (bar.getBounds().reduced (8, 0));
}

// PaletteKeyboard
PaletteKeyboard::PaletteKeyboard (juce::MidiKeyboardState& state)
    : juce::MidiKeyboardComponent (state, juce::MidiKeyboardComponent::horizontalKeyboard) {
    applyColours();
}

void PaletteKeyboard::applyColours() {
    const auto& c = Style::colours();
    setColour (whiteNoteColourId, c.keyWhite);
    setColour (blackNoteColourId, c.keyBlack);
    setColour (keySeparatorLineColourId, c.keyBlack.withAlpha (0.35f));
    setColour (shadowColourId, juce::Colours::transparentBlack);
    setColour (upDownButtonBackgroundColourId, c.surface);
    setColour (upDownButtonArrowColourId, c.textMuted);
    repaint();
}

void PaletteKeyboard::drawWhiteNote (int, juce::Graphics& g, juce::Rectangle<float> area,
                                     bool isDown, bool isOver, juce::Colour lineColour, juce::Colour) {
    const auto& c = Style::colours();
    if (isDown) {
        g.setColour (c.accent);
        g.fillRect (area);
    } else if (isOver) {
        g.setColour (c.accent.withAlpha (0.3f));
        g.fillRect (area);
    }
    g.setColour (lineColour);
    g.fillRect (area.withWidth (1.0f));
}

void PaletteKeyboard::drawBlackNote (int, juce::Graphics& g, juce::Rectangle<float> area,
                                     bool isDown, bool isOver, juce::Colour noteFillColour) {
    const auto& c = Style::colours();
    auto fill = noteFillColour;
    if (isDown)      fill = c.accent;
    else if (isOver) fill = noteFillColour.interpolatedWith (c.accent, 0.35f);
    g.setColour (fill);
    g.fillRoundedRectangle (area.withTrimmedTop (-2.0f), 2.0f); // rounded at the bottom only (top clipped)
}

// ThemeButton
void ThemeButton::paintButton (juce::Graphics& g, bool isHighlighted, bool) {
    const auto& c = Style::colours();
    const auto colour = isHighlighted ? c.accent : c.headerText;
    const auto centre = getLocalBounds().toFloat().getCentre();
    const float size = (float) juce::jmin (getWidth(), getHeight());
    g.setColour (colour);
    if (Theme::isLight()) {
        // moon: a disc with a disc of the strip's colour taken out of it
        const float r = size * 0.28f;
        g.fillEllipse (juce::Rectangle<float> (2.0f * r, 2.0f * r).withCentre (centre));
        g.setColour (c.headerBg);
        g.fillEllipse (juce::Rectangle<float> (2.0f * r, 2.0f * r).withCentre (centre.translated (r * 0.55f, -r * 0.45f)));
    } else {
        // sun: a disc and eight rays
        const float r = size * 0.16f;
        g.fillEllipse (juce::Rectangle<float> (2.0f * r, 2.0f * r).withCentre (centre));
        for (int i = 0; i < 8; ++i) {
            const float angle = juce::MathConstants<float>::twoPi * (float) i / 8.0f;
            const auto direction = juce::Point<float> (std::sin (angle), -std::cos (angle));
            g.drawLine (juce::Line<float> (centre + direction * (r + size * 0.08f), centre + direction * (r + size * 0.2f)), 1.5f);
        }
    }
}

// MainView
MainView::MainView (AdelieAudioProcessor& p)
    : osc1Tab (0, p.apvts),
      osc2Tab (1, p.apvts),
      osc3Tab (2, p.apvts),
      hpTab (false, p.apvts),
      lpTab (true,  p.apvts),
      voiceTab (p.apvts),
      arpTab (p.apvts),
      analogTab (p.apvts),
      ampEnvTab (p.apvts, EnvelopeIDs { ParamIDs::attack, ParamIDs::decay, ParamIDs::sustain, ParamIDs::release }),
      modEnvTab (p.apvts, EnvelopeIDs { ParamIDs::modEnvAttack, ParamIDs::modEnvDecay,
                                        ParamIDs::modEnvSustain, ParamIDs::modEnvRelease }, ModSource::modEnv),
      lfo1Tab (0, p.apvts),
      lfo2Tab (1, p.apvts),
      midiTab (p.apvts),
      effectsPanel (p.apvts),
      scopePanel (p.scope),
      presetPanel (p.presetManager),
      keyboard (p.keyboardState),
      clipSwitch (p.apvts, ParamIDs::outputClip, { "CLIP" }) {
    setOpaque (true);
    // Panels and their tabs
    oscillatorPanel.addPage ("OSC 1", osc1Tab);
    oscillatorPanel.addPage ("OSC 2", osc2Tab);
    oscillatorPanel.addPage ("OSC 3", osc3Tab);
    filterPanel.addPage ("HIGH-PASS", hpTab);
    filterPanel.addPage ("LOW-PASS",  lpTab);
    filterPanel.addPage ("VOICE",     voiceTab);
    filterPanel.addPage ("ARP",       arpTab);
    filterPanel.addPage ("ANALOG",    analogTab);
    modulatorPanel.addPage ("AMP ENV", ampEnvTab);
    modulatorPanel.addPage ("MOD ENV", modEnvTab);
    modulatorPanel.addPage ("LFO 1",   lfo1Tab);
    modulatorPanel.addPage ("LFO 2",   lfo2Tab);
    modulatorPanel.addPage ("MIDI",    midiTab);
    for (auto* c : std::initializer_list<juce::Component*> { &oscillatorPanel, &filterPanel, &modulatorPanel,
                                                             &effectsPanel, &scopePanel, &presetPanel })
        addAndMakeVisible (c);
    // Keyboard
    keyboard.setAvailableRange (lowestKey, highestKey);
    keyboard.setScrollButtonsVisible (false);
    keyboard.setBlackNoteLengthProportion (0.62f);
    addAndMakeVisible (keyboard);
    // Master volume: a knob without text box, its value shown in a popup while dragging
    volumeKnob.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    volumeKnob.setPopupDisplayEnabled (true, true, this);
    volumeKnob.setTooltip ("Master volume");
    volumeAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
        p.apvts, ParamIDs::masterVol, volumeKnob);
    volumeKnob.textFromValueFunction = [] (double v) {
        return v <= 0.0 ? juce::String ("-inf dB") : juce::String (juce::Decibels::gainToDecibels (v), 1) + " dB";
    };
    Style::resetOnDoubleClick (volumeKnob, p.apvts.getParameter (ParamIDs::masterVol));
    Style::groupTitle (volumeLabel, "Vol");
    addAndMakeVisible (volumeKnob);
    addAndMakeVisible (volumeLabel);
    clipSwitch.setTooltip ("Soft clipper on the output: peaks above -3 dB are rounded off and never pass 0 dB");
    addAndMakeVisible (clipSwitch);
    // Theme switch and logo
    themeButton.onClick = [this] {
        if (onThemeToggle != nullptr)
            onThemeToggle();
    };
    addAndMakeVisible (themeButton);
    logoImage = juce::ImageCache::getFromMemory (BinaryData::logo_png, BinaryData::logo_pngSize);
    lookAndFeelChanged();
}

void MainView::lookAndFeelChanged() {
    volumeLabel.setColour (juce::Label::textColourId, Style::colours().headerText);
    repaint();
}

void MainView::paint (juce::Graphics& g) {
    const auto& c = Style::colours();
    g.fillAll (c.bg);
    g.setColour (c.headerBg);
    g.fillRect (stripBounds);
    if (!logoImage.isNull())
        g.drawImage (logoImage, logoBounds.toFloat(),
                     juce::RectanglePlacement::centred | juce::RectanglePlacement::onlyReduceInSize);
}

void MainView::resized() {
    auto area = getLocalBounds();

    // Bottom strip, from the right: logo, theme switch, volume, then the keyboard
    stripBounds = area.removeFromBottom (stripHeight);
    auto strip = stripBounds.reduced (gap, 8);
    logoBounds = strip.removeFromRight (64).reduced (2);
    strip.removeFromRight (6);
    themeButton.setBounds (strip.removeFromRight (28).withSizeKeepingCentre (28, 28));
    strip.removeFromRight (10);
    // volume: label on the left, the knob at the common knob size
    volumeKnob.setBounds (strip.removeFromRight (Style::knobSize).withSizeKeepingCentre (Style::knobSize, Style::knobSize));
    volumeLabel.setBounds (strip.removeFromRight (34));
    strip.removeFromRight (8);
    clipSwitch.setBounds (strip.removeFromRight (56).withSizeKeepingCentre (56, 22));
    strip.removeFromRight (gap * 2);
    keyboard.setBounds (strip);
    keyboard.setKeyWidth ((float) strip.getWidth() / (float) numWhiteKeys);

    // Four panels
    area.reduce (gap, gap);
    auto left = area.removeFromLeft ((area.getWidth() - gap) / 2);
    area.removeFromLeft (gap);
    auto right = area;
    const int topHeight = (left.getHeight() - gap) / 2;
    oscillatorPanel.setBounds (left.removeFromTop (topHeight));
    left.removeFromTop (gap);
    filterPanel.setBounds (left);
    modulatorPanel.setBounds (right.removeFromTop (topHeight));
    right.removeFromTop (gap);
    // bottom right: effects | scope over presets
    effectsPanel.setBounds (right.removeFromLeft ((right.getWidth() - gap) / 2));
    right.removeFromLeft (gap);
    scopePanel.setBounds (right.removeFromTop (right.getHeight() * 3 / 5));
    right.removeFromTop (gap);
    presetPanel.setBounds (right);
}
