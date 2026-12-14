#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "Theme.h"

namespace juce { class AudioProcessorParameter; }

// Fonts, palette access and shared drawing (panels, displays, curves).
// Widgets are drawn by AdelieLookAndFeel; colours always come from the current palette.
namespace Style
{
    // Inter, embedded in three weights
    enum class Weight { regular, semiBold, bold };
    juce::Typeface::Ptr typeface (Weight weight);
    juce::Font font (float size, Weight weight = Weight::regular);
    juce::Font titleFont(); // panel and group titles: 13 px bold, letter-spaced
    void useAsDefaultFont(); // every JUCE widget (buttons, combo boxes, value boxes) draws with Inter

    inline const Palette& colours() { return Theme::colours(); }

    // Design sizes (the whole UI is laid out at 1100x720 and scaled)
    constexpr int panelTitleHeight = 28; // space taken by a panel title, from the top of the panel
    // Every knob is drawn at this size (design pixels, scaled with the window), whatever room its layout gives it
    constexpr int knobSize = 48;
    constexpr int knobValueHeight = 16; // value text under a knob
    constexpr float panelRadius   = 8.0f;
    constexpr float displayRadius = 4.0f;

    void knob (juce::Slider& s);              // rotary, value below
    void label (juce::Label& l, const juce::String& text);
    void groupTitle (juce::Label& l, const juce::String& text); // small uppercase title of a group
    void button (juce::TextButton& b, const juce::String& text); // momentary; toggle state = selected
    void comboBox (juce::ComboBox& box);
    void horizontalSlider (juce::Slider& s);  // with its value on the right
    // Double-click on the slider returns the parameter to its default
    void resetOnDoubleClick (juce::Slider& s, juce::AudioProcessorParameter* parameter);

    // Panel: surface fill, 1 px border, radius 8, with an optional title in the top-left corner
    void panel (juce::Graphics& g, juce::Rectangle<int> bounds, const juce::String& title = {});
    // Group inside a tab: 1 px border, radius 6 (highlighted: muted text colour)
    void groupBox (juce::Graphics& g, juce::Rectangle<int> bounds, bool highlighted = false);
    // Display box behind curves and the scope
    void displayBox (juce::Graphics& g, juce::Rectangle<float> bounds);
    // A curve in a display: a faint accent gradient under it, then the line
    void drawCurve (juce::Graphics& g, const juce::Path& curve, juce::Rectangle<float> display, float baselineY);
}
