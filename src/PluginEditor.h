#pragma once
#include "PluginProcessor.h"

//==============================================================================
class AdelieAudioProcessorEditor final : public juce::AudioProcessorEditor
{
public:
    explicit AdelieAudioProcessorEditor (AdelieAudioProcessor&);
    ~AdelieAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    AdelieAudioProcessor& processorRef;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AdelieAudioProcessorEditor)
};