#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "dsp/ScopeBuffer.h"

// Live oscilloscope of the plugin's output (after the effects and master volume).
// Reads the audio thread's samples 30 times a second and draws the last 25 ms,
// starting on a rising zero crossing so periodic waves stand still.
class ScopePanel : public juce::Component,
                   private juce::Timer {
    public:
        explicit ScopePanel (ScopeBuffer& source);
        ~ScopePanel() override;
        void paint (juce::Graphics& g) override;
        void resized() override;

    private:
        void timerCallback() override;
        int  findTrigger (int windowSize) const;

        static constexpr int historySize = 8192;
        ScopeBuffer& scope;
        std::vector<float> history;  // latest samples, oldest first
        std::vector<float> incoming; // read buffer
        juce::Path trace;
        juce::Rectangle<int> displayArea;
        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ScopePanel)
};
