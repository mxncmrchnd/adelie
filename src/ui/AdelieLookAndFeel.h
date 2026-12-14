#pragma once
#include <juce_gui_basics/juce_gui_basics.h>

// Draws every JUCE widget in Adelie's flat style (rackhopper), from the current palette (Theme).
// Owned by the editor; after a theme change call applyPalette() and repaint.
// Button property "lit" (bool): a small dot before the text (the effect selector: effect on).
class AdelieLookAndFeel : public juce::LookAndFeel_V4 {
    public:
        AdelieLookAndFeel();
        void applyPalette();

        // Fonts
        juce::Font getLabelFont (juce::Label&) override;
        juce::Font getTextButtonFont (juce::TextButton&, int buttonHeight) override;
        juce::Font getComboBoxFont (juce::ComboBox&) override;
        juce::Font getPopupMenuFont() override;
        juce::Font getTabButtonFont (juce::TabBarButton&, float height) override;

        // Sliders
        void drawRotarySlider (juce::Graphics&, int x, int y, int width, int height, float sliderPos,
                               float rotaryStartAngle, float rotaryEndAngle, juce::Slider&) override;
        void drawLinearSlider (juce::Graphics&, int x, int y, int width, int height, float sliderPos,
                               float minSliderPos, float maxSliderPos, juce::Slider::SliderStyle, juce::Slider&) override;
        juce::Label* createSliderTextBox (juce::Slider&) override;

        // Buttons, combo boxes, menus
        void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour& backgroundColour,
                                   bool isHighlighted, bool isDown) override;
        void drawButtonText (juce::Graphics&, juce::TextButton&, bool isHighlighted, bool isDown) override;
        void drawComboBox (juce::Graphics&, int width, int height, bool isButtonDown,
                           int buttonX, int buttonY, int buttonW, int buttonH, juce::ComboBox&) override;
        void positionComboBoxText (juce::ComboBox&, juce::Label&) override;
        void drawPopupMenuBackground (juce::Graphics&, int width, int height) override;

        // Tabs
        int  getTabButtonBestWidth (juce::TabBarButton&, int tabDepth) override;
        void drawTabButton (juce::TabBarButton&, juce::Graphics&, bool isMouseOver, bool isMouseDown) override;
        void drawTabbedButtonBarBackground (juce::TabbedButtonBar&, juce::Graphics&) override {}
        void drawTabAreaBehindFrontButton (juce::TabbedButtonBar&, juce::Graphics&, int w, int h) override;

        // Tooltips
        juce::Rectangle<int> getTooltipBounds (const juce::String& tipText, juce::Point<int> screenPos,
                                               juce::Rectangle<int> parentArea) override;
        void drawTooltip (juce::Graphics&, const juce::String& text, int width, int height) override;

    private:
        juce::TextLayout layoutTooltip (const juce::String& text) const;
        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AdelieLookAndFeel)
};
