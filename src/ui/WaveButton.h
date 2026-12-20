#pragma once
#include <juce_gui_basics/juce_gui_basics.h>

// Button showing a small waveform picture (oscillator and LFO shape selectors)
class WaveButton : public juce::Component {
    public:
        std::function<void()> onClick;
        explicit WaveButton (int waveIndex_) : waveIndex (waveIndex_) {}
        void setSelected (bool s) { selected = s; repaint(); }
        bool isSelected() const   { return selected; }
        void paint (juce::Graphics& g) override;
        void mouseUp (const juce::MouseEvent& e) override {
            if (onClick && !e.mods.isPopupMenu() && contains (e.getPosition()))
                onClick();
        }
        void mouseEnter (const juce::MouseEvent&) override { repaint(); }
        void mouseExit (const juce::MouseEvent&) override { repaint(); }
        // waveType: 0 sine, 1 saw, 2 triangle, 3 square, 4 noise, 5 sample & hold steps
        static void drawWavePreview (juce::Graphics& g, juce::Rectangle<float> bounds, int waveType);
        static juce::Path wavePath (juce::Rectangle<float> bounds, int waveType); // the line drawn by drawWavePreview
    private:
        int  waveIndex;
        bool selected = false;
        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (WaveButton)
};
