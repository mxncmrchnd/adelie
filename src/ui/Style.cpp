#include "Style.h"
#include <BinaryData.h>

juce::Typeface::Ptr Style::typeface (Weight weight) {
    // Inter 18pt static files (the optical size drawn for small text)
    static auto regular  = juce::Typeface::createSystemTypefaceFor (BinaryData::InterRegular_ttf,  BinaryData::InterRegular_ttfSize);
    static auto semiBold = juce::Typeface::createSystemTypefaceFor (BinaryData::InterSemiBold_ttf, BinaryData::InterSemiBold_ttfSize);
    static auto bold     = juce::Typeface::createSystemTypefaceFor (BinaryData::InterBold_ttf,     BinaryData::InterBold_ttfSize);
    switch (weight) {
        case Weight::semiBold: return semiBold;
        case Weight::bold:     return bold;
        default:               return regular;
    }
}

juce::Font Style::font (float size, Weight weight) {
    return juce::Font (juce::FontOptions (typeface (weight))).withHeight (size);
}

void Style::useAsDefaultFont() {
    juce::LookAndFeel::getDefaultLookAndFeel().setDefaultSansSerifTypeface (typeface (Weight::regular));
}

void Style::knob (juce::Slider& s) {
    s.setSliderStyle (juce::Slider::RotaryVerticalDrag);
    s.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 60, 16);
    s.setColour (juce::Slider::textBoxTextColourId,        grey());
    s.setColour (juce::Slider::textBoxOutlineColourId,     juce::Colours::transparentBlack);
    s.setColour (juce::Slider::rotarySliderFillColourId,   grey());
    s.setColour (juce::Slider::rotarySliderOutlineColourId, juce::Colour (0xff333333));
}

void Style::label (juce::Label& l, const juce::String& text) {
    l.setText (text, juce::dontSendNotification);
    l.setJustificationType (juce::Justification::centred);
    l.setFont (font (11.0f));
    l.setColour (juce::Label::textColourId, grey());
}

void Style::rateButton (juce::TextButton& button, const juce::String& text) {
    button.setButtonText (text);
    button.setClickingTogglesState (false);
    button.setColour (juce::TextButton::buttonColourId,  darkBtn());
    button.setColour (juce::TextButton::textColourOffId, dimGrey());
}

void Style::toggleButton (juce::TextButton& button, const juce::String& text) {
    button.setButtonText (text);
    button.setClickingTogglesState (true);
    button.setColour (juce::TextButton::buttonOnColourId, activeBtn());
    button.setColour (juce::TextButton::buttonColourId,   darkBtn());
    button.setColour (juce::TextButton::textColourOnId,   grey());
    button.setColour (juce::TextButton::textColourOffId,  dimGrey());
}

void Style::comboBox (juce::ComboBox& box) {
    box.setColour (juce::ComboBox::backgroundColourId, darkBtn());
    box.setColour (juce::ComboBox::textColourId,       grey());
    box.setColour (juce::ComboBox::outlineColourId,    border());
    box.setColour (juce::ComboBox::arrowColourId,      grey());
}

void Style::horizontalSlider (juce::Slider& s) {
    s.setSliderStyle (juce::Slider::LinearHorizontal);
    s.setTextBoxStyle (juce::Slider::TextBoxRight, false, 50, 18);
    s.setColour (juce::Slider::textBoxTextColourId,    grey());
    s.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    s.setColour (juce::Slider::trackColourId,          dimGrey());
    s.setColour (juce::Slider::backgroundColourId,     juce::Colour (0xff333333));
    s.setColour (juce::Slider::thumbColourId,          grey());
}

void Style::tabs (juce::TabbedComponent& t) {
    t.setTabBarDepth (26);
    t.setOutline (1);
    t.setColour (juce::TabbedComponent::backgroundColourId, panelBg());
    t.setColour (juce::TabbedComponent::outlineColourId,    border());
    auto& bar = t.getTabbedButtonBar();
    bar.setColour (juce::TabbedButtonBar::tabOutlineColourId,   border());
    bar.setColour (juce::TabbedButtonBar::frontOutlineColourId, border());
    bar.setColour (juce::TabbedButtonBar::tabTextColourId,      dimGrey());
    bar.setColour (juce::TabbedButtonBar::frontTextColourId,    juce::Colours::lightgrey);
}

void Style::displayBox (juce::Graphics& g, juce::Rectangle<float> bounds) {
    g.setColour (displayBg());
    g.fillRoundedRectangle (bounds, 6.0f);
    g.setColour (border());
    g.drawRoundedRectangle (bounds, 6.0f, 0.5f);
}

void Style::titledPanel (juce::Graphics& g, juce::Rectangle<int> bounds, const juce::String& title) {
    const auto box = bounds.toFloat().reduced (1.0f);
    g.setColour (panelBg());
    g.fillRoundedRectangle (box, 4.0f);
    g.setColour (border());
    g.drawRoundedRectangle (box, 4.0f, 1.0f);
    g.setFont (font (12.0f, Weight::bold));
    g.setColour (grey());
    g.drawText (title, bounds.reduced (10, 6).removeFromTop (18), juce::Justification::centredLeft);
}
