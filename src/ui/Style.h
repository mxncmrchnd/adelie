#pragma once
#include <juce_gui_basics/juce_gui_basics.h>

// Shared look of the basic UI (to be replaced by a LookAndFeel in the UI rework)
namespace Style
{
    // Inter, embedded in three weights
    enum class Weight { regular, semiBold, bold };
    juce::Typeface::Ptr typeface (Weight weight);
    juce::Font font (float size, Weight weight = Weight::regular);
    void useAsDefaultFont(); // every JUCE widget (buttons, combo boxes, value boxes) draws with Inter

    inline juce::Colour grey()       { return juce::Colour (128, 128, 128); }
    inline juce::Colour darkBg()     { return juce::Colour (0xff1a1a1a); }
    inline juce::Colour panelBg()    { return juce::Colour (0xff222222); }
    inline juce::Colour displayBg()  { return juce::Colour (0xff0d0d0d); }
    inline juce::Colour border()     { return juce::Colour (0xff444444); }
    inline juce::Colour dimGrey()    { return juce::Colour (0xff555555); }
    inline juce::Colour darkBtn()    { return juce::Colour (0xff2a2a2a); }
    inline juce::Colour activeBtn()  { return juce::Colour (0xff3a3a3a); }

    void knob (juce::Slider& s);
    void label (juce::Label& l, const juce::String& text);
    void rateButton (juce::TextButton& button, const juce::String& text); // momentary, highlighted by code
    void toggleButton (juce::TextButton& button, const juce::String& text); // on/off, attached to a parameter
    void comboBox (juce::ComboBox& box);
    void horizontalSlider (juce::Slider& s); // with its value on the right
    void tabs (juce::TabbedComponent& t);
    // rounded dark box used behind displays (envelope curve, filter response...)
    void displayBox (juce::Graphics& g, juce::Rectangle<float> bounds);
    // panel background with its title in the top-left corner (scope, presets)
    void titledPanel (juce::Graphics& g, juce::Rectangle<int> bounds, const juce::String& title);
    constexpr int panelTitleHeight = 28; // space taken by the title, from the top of the panel
}
