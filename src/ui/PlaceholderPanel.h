#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "Style.h"

// Titled empty panel for sections that later phases fill in (see ROADMAP.md)
class PlaceholderPanel : public juce::Component {
    public:
        PlaceholderPanel (const juce::String& panelTitle, const juce::String& panelNote)
            : title (panelTitle), note (panelNote) {}
        void paint (juce::Graphics& g) override {
            auto bounds = getLocalBounds().toFloat().reduced (1.0f);
            g.setColour (Style::panelBg());
            g.fillRoundedRectangle (bounds, 4.0f);
            g.setColour (Style::border());
            g.drawRoundedRectangle (bounds, 4.0f, 1.0f);
            g.setFont (Style::font (12.0f, Style::Weight::bold));
            g.setColour (Style::grey());
            g.drawText (title, getLocalBounds().reduced (10, 6).removeFromTop (18), juce::Justification::centredLeft);
            g.setFont (Style::font (10.0f));
            g.setColour (Style::dimGrey());
            g.drawText (note, getLocalBounds(), juce::Justification::centred);
        }
    private:
        const juce::String title, note;
        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PlaceholderPanel)
};
