#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "ui/Style.h"
#include <BinaryData.h>

namespace
{
    constexpr int editorWidth  = 1100;
    constexpr int editorHeight = 720;
    constexpr int lowestKey  = 24;  // C1
    constexpr int highestKey = 96;  // C7
    constexpr int numWhiteKeys = 43; // white keys from C1 to C7
}

AdelieAudioProcessorEditor::AdelieAudioProcessorEditor (AdelieAudioProcessor& p)
    : AudioProcessorEditor (&p),
      osc1Tab (0, p.apvts),
      osc2Tab (1, p.apvts),
      osc3Tab (2, p.apvts),
      hpTab (false, p.apvts),
      lpTab (true,  p.apvts),
      voiceTab (p.apvts),
      arpTab (p.apvts),
      ampEnvTab (p.apvts, EnvelopeIDs { ParamIDs::attack, ParamIDs::decay, ParamIDs::sustain, ParamIDs::release }),
      modEnvTab (p.apvts, EnvelopeIDs { ParamIDs::modEnvAttack, ParamIDs::modEnvDecay,
                                        ParamIDs::modEnvSustain, ParamIDs::modEnvRelease }, ModSource::modEnv),
      lfo1Tab (0, p.apvts),
      lfo2Tab (1, p.apvts),
      midiTab (p.apvts),
      effectsPanel (p.apvts),
      scopePanel (p.scope),
      presetPanel (p.presetManager),
      keyboardComponent (p.keyboardState, juce::MidiKeyboardComponent::horizontalKeyboard) {
    setOpaque (true);
    // Panels and their tabs
    const auto tabColour = Style::panelBg();
    oscillatorPanel.addTab ("OSC 1", tabColour, &osc1Tab, false);
    oscillatorPanel.addTab ("OSC 2", tabColour, &osc2Tab, false);
    oscillatorPanel.addTab ("OSC 3", tabColour, &osc3Tab, false);
    filterPanel.addTab ("HIGH-PASS", tabColour, &hpTab, false);
    filterPanel.addTab ("LOW-PASS",  tabColour, &lpTab, false);
    filterPanel.addTab ("VOICE",     tabColour, &voiceTab, false);
    filterPanel.addTab ("ARP",       tabColour, &arpTab,   false);
    modulatorPanel.addTab ("AMP ENV", tabColour, &ampEnvTab, false);
    modulatorPanel.addTab ("MOD ENV", tabColour, &modEnvTab, false);
    modulatorPanel.addTab ("LFO 1",   tabColour, &lfo1Tab,   false);
    modulatorPanel.addTab ("LFO 2",   tabColour, &lfo2Tab,   false);
    modulatorPanel.addTab ("MIDI",    tabColour, &midiTab,   false);
    for (auto* panel : { &oscillatorPanel, &filterPanel, &modulatorPanel }) {
        Style::tabs (*panel);
        addAndMakeVisible (panel);
    }
    addAndMakeVisible (effectsPanel);
    addAndMakeVisible (scopePanel);
    addAndMakeVisible (presetPanel);
    // Keyboard
    addAndMakeVisible (keyboardComponent);
    keyboardComponent.setAvailableRange (lowestKey, highestKey);
    keyboardComponent.setScrollButtonsVisible (false);
    // Master volume
    masterVolSlider.setSliderStyle (juce::Slider::LinearVertical);
    masterVolSlider.setColour (juce::Slider::trackColourId, Style::grey());
    masterVolSlider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    addAndMakeVisible (masterVolSlider);
    Style::label (masterVolLabel, "VOL");
    addAndMakeVisible (masterVolLabel);
    masterVolAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
        p.apvts, ParamIDs::masterVol, masterVolSlider);
    // Logo
    logoImage = juce::ImageCache::getFromMemory (BinaryData::logo_png, BinaryData::logo_pngSize);

    setResizable (false, false);
    setSize (editorWidth, editorHeight);
}

void AdelieAudioProcessorEditor::paint (juce::Graphics& g) {
    g.fillAll (Style::darkBg());
    if (!logoImage.isNull())
        g.drawImage (logoImage, logoBounds.toFloat(),
                     juce::RectanglePlacement::centred | juce::RectanglePlacement::onlyReduceInSize);
}

void AdelieAudioProcessorEditor::resized() {
    constexpr int gap = 10;
    auto area = getLocalBounds().reduced (gap);

    // Bottom strip, from the right: logo, volume, then the keyboard
    auto bottom = area.removeFromBottom (90);
    logoBounds = bottom.removeFromRight (70).reduced (4);
    auto volumeArea = bottom.removeFromRight (50);
    masterVolLabel.setBounds (volumeArea.removeFromTop (18));
    masterVolSlider.setBounds (volumeArea);
    bottom.removeFromRight (gap);
    keyboardComponent.setBounds (bottom);
    keyboardComponent.setKeyWidth ((float) bottom.getWidth() / (float) numWhiteKeys);
    area.removeFromBottom (gap);

    // Four panels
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
