#pragma once
#include <juce_gui_basics/juce_gui_basics.h>

// Every colour of the UI, by role (see CLAUDE.md, "Visual reference: rackhopper")
struct Palette {
    juce::Colour bg;         // window background, knob body, displays, combo boxes
    juce::Colour surface;    // panels, buttons
    juce::Colour border;     // panel / button borders, knob track
    juce::Colour text;       // main text, knob pointer
    juce::Colour textMuted;  // labels, values, panel titles
    juce::Colour accent;     // value arcs, selected / on states, hover and focus
    juce::Colour onAccent;   // text on an accent fill
    juce::Colour accentAlt;  // sparingly: warnings, destructive actions, clipping
    juce::Colour headerBg;   // the bottom strip (keyboard, volume, logo)
    juce::Colour headerText; // text and icons on headerBg
    juce::Colour keyWhite, keyBlack; // on-screen keyboard

    static Palette dark();
    static Palette light();
};

// The current theme. The choice is a per-machine setting (not a parameter, not saved in projects).
namespace Theme
{
    const Palette& colours();
    bool isLight();
    void setLight (bool light); // saves the choice; the caller refreshes the UI (AdelieLookAndFeel::applyPalette)
}
