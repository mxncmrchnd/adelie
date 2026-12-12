#include "Style.h"
#include <BinaryData.h>

juce::Font Style::font (float size) {
    static auto typeface = juce::Typeface::createSystemTypefaceFor (
        BinaryData::ManropeRegular_ttf, BinaryData::ManropeRegular_ttfSize);
    return juce::Font (juce::FontOptions (typeface)).withHeight (size);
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
