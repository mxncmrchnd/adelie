#include "PluginProcessor.h"
#include "PluginEditor.h"

//==============================================================================
AdelieAudioProcessorEditor::AdelieAudioProcessorEditor (AdelieAudioProcessor& p)
    : AudioProcessorEditor (&p), processorRef (p)
{
    juce::ignoreUnused (processorRef);
    setSize (400, 300);
}

AdelieAudioProcessorEditor::~AdelieAudioProcessorEditor()
{
}

//==============================================================================
void AdelieAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (getLookAndFeel().findColour (juce::ResizableWindow::backgroundColourId));
    g.setColour (juce::Colours::white);
    g.setFont (15.0f);
    g.drawFittedText ("Adelie", getLocalBounds(), juce::Justification::centred, 1);
}

void AdelieAudioProcessorEditor::resized()
{
}