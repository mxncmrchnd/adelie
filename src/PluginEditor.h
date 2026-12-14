#pragma once
#include "PluginProcessor.h"
#include "ui/AdelieLookAndFeel.h"
#include "ui/MainView.h"

// Main window. The content (MainView) is laid out at its design size, 1100 x 720, and scaled to the
// window: resizable with a fixed aspect ratio, 880 x 576 by default, the size saved with the project.
class AdelieAudioProcessorEditor final : public juce::AudioProcessorEditor {
    public:
        explicit AdelieAudioProcessorEditor (AdelieAudioProcessor&);
        ~AdelieAudioProcessorEditor() override;
        void paint (juce::Graphics&) override;
        void resized() override;
    private:
        void toggleTheme();

        AdelieAudioProcessor& processor;
        AdelieLookAndFeel lookAndFeel; // before the components that use it
        MainView view;
        juce::TooltipWindow tooltipWindow { this, 600 }; // shows the controls' tooltips
        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AdelieAudioProcessorEditor)
};
