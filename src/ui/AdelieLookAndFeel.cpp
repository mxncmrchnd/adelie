#include "ui/AdelieLookAndFeel.h"
#include "ui/Style.h"

namespace
{
    // A slider is drawn bipolar (arc from the centre) when its range spans zero: pan, fine, slot amounts...
    bool isBipolar (const juce::Slider& slider) {
        return slider.getMinimum() < 0.0 && slider.getMaximum() > 0.0;
    }
}

AdelieLookAndFeel::AdelieLookAndFeel() {
    setDefaultSansSerifTypeface (Style::typeface (Style::Weight::regular));
    applyPalette();
}

void AdelieLookAndFeel::applyPalette() {
    const auto& c = Theme::colours();
    // base scheme: window, widget, menu, outline, text, fill, highlighted text, highlighted fill, menu text
    setColourScheme ({ c.bg, c.surface, c.surface, c.border, c.text, c.bg, c.onAccent, c.accent, c.text });

    setColour (juce::ResizableWindow::backgroundColourId, c.bg);
    setColour (juce::Label::textColourId, c.textMuted);
    setColour (juce::Label::outlineWhenEditingColourId, c.accent);
    setColour (juce::Slider::textBoxTextColourId, c.textMuted);
    setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::textBoxHighlightColourId, c.accent.withAlpha (0.35f));
    setColour (juce::ComboBox::backgroundColourId, c.bg);
    setColour (juce::ComboBox::textColourId, c.text);
    setColour (juce::ComboBox::outlineColourId, c.border);
    setColour (juce::ComboBox::arrowColourId, c.textMuted);
    setColour (juce::ComboBox::focusedOutlineColourId, c.accent);
    setColour (juce::TextButton::buttonColourId, c.surface);
    setColour (juce::TextButton::buttonOnColourId, c.accent);
    setColour (juce::TextButton::textColourOffId, c.text);
    setColour (juce::TextButton::textColourOnId, c.onAccent);
    setColour (juce::TextEditor::backgroundColourId, c.bg);
    setColour (juce::TextEditor::textColourId, c.text);
    setColour (juce::TextEditor::outlineColourId, c.border);
    setColour (juce::TextEditor::focusedOutlineColourId, c.accent);
    setColour (juce::TextEditor::highlightColourId, c.accent.withAlpha (0.35f));
    setColour (juce::TextEditor::highlightedTextColourId, c.text);
    setColour (juce::CaretComponent::caretColourId, c.text);
    setColour (juce::PopupMenu::backgroundColourId, c.surface);
    setColour (juce::PopupMenu::textColourId, c.text);
    setColour (juce::PopupMenu::headerTextColourId, c.textMuted);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, c.accent);
    setColour (juce::PopupMenu::highlightedTextColourId, c.onAccent);
    setColour (juce::TooltipWindow::backgroundColourId, c.surface);
    setColour (juce::TooltipWindow::textColourId, c.text);
    setColour (juce::TooltipWindow::outlineColourId, c.border);
    setColour (juce::AlertWindow::backgroundColourId, c.surface);
    setColour (juce::AlertWindow::textColourId, c.text);
    setColour (juce::AlertWindow::outlineColourId, c.border);
    setColour (juce::BubbleComponent::backgroundColourId, c.surface);
    setColour (juce::BubbleComponent::outlineColourId, c.border);
    setColour (juce::ScrollBar::thumbColourId, c.border);
    setColour (juce::TabbedButtonBar::tabTextColourId, c.textMuted);
    setColour (juce::TabbedButtonBar::frontTextColourId, c.text);
}

// Fonts ---------------------------------------------------------------------------------------------

juce::Font AdelieLookAndFeel::getLabelFont (juce::Label& label) {
    return label.getFont();
}

juce::Font AdelieLookAndFeel::getTextButtonFont (juce::TextButton&, int buttonHeight) {
    return Style::font (juce::jmin (13.0f, (float) buttonHeight * 0.56f), Style::Weight::semiBold);
}

juce::Font AdelieLookAndFeel::getComboBoxFont (juce::ComboBox& box) {
    return Style::font (juce::jmin (13.0f, (float) box.getHeight() * 0.56f));
}

juce::Font AdelieLookAndFeel::getPopupMenuFont() {
    return Style::font (14.0f);
}

juce::Font AdelieLookAndFeel::getTabButtonFont (juce::TabBarButton&, float) {
    return Style::font (13.0f, Style::Weight::bold).withExtraKerningFactor (0.06f);
}

// Sliders -------------------------------------------------------------------------------------------

// Knob, designed at 40x40 and scaled: track arc (r 16, stroke 3), value arc in accent
// (from the start, or from the centre when bipolar), body (r 11), pointer (r 4 to 10, stroke 2)
void AdelieLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height, float sliderPos,
                                          float rotaryStartAngle, float rotaryEndAngle, juce::Slider& slider) {
    const auto& c = Theme::colours();
    const float size  = (float) juce::jmin (width, height);
    const float scale = size / 40.0f;
    const auto  centre = juce::Rectangle<float> ((float) x, (float) y, (float) width, (float) height).getCentre();
    const float alpha = slider.isEnabled() ? 1.0f : 0.4f;

    const float arcRadius = 16.0f * scale;
    const float stroke    = 3.0f * scale;
    const juce::PathStrokeType arcStroke (stroke, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);
    juce::Path track;
    track.addCentredArc (centre.x, centre.y, arcRadius, arcRadius, 0.0f, rotaryStartAngle, rotaryEndAngle, true);
    g.setColour (c.border.withMultipliedAlpha (alpha));
    g.strokePath (track, arcStroke);

    const float angle = rotaryStartAngle + sliderPos * (rotaryEndAngle - rotaryStartAngle);
    const float fromAngle = isBipolar (slider)
        ? rotaryStartAngle + (float) slider.valueToProportionOfLength (0.0) * (rotaryEndAngle - rotaryStartAngle)
        : rotaryStartAngle;
    if (std::abs (angle - fromAngle) > 0.001f) {
        juce::Path value;
        value.addCentredArc (centre.x, centre.y, arcRadius, arcRadius, 0.0f,
                             juce::jmin (fromAngle, angle), juce::jmax (fromAngle, angle), true);
        g.setColour (c.accent.withMultipliedAlpha (alpha));
        g.strokePath (value, arcStroke);
    }

    const float bodyRadius = 11.0f * scale;
    g.setColour (c.bg);
    g.fillEllipse (juce::Rectangle<float> (bodyRadius * 2.0f, bodyRadius * 2.0f).withCentre (centre));
    g.setColour ((slider.isMouseOverOrDragging() && slider.isEnabled() ? c.accent : c.border).withMultipliedAlpha (alpha));
    g.drawEllipse (juce::Rectangle<float> (bodyRadius * 2.0f, bodyRadius * 2.0f).withCentre (centre), 1.0f);

    const auto direction = juce::Point<float> (std::sin (angle), -std::cos (angle));
    juce::Path pointer;
    pointer.startNewSubPath (centre + direction * (4.0f * scale));
    pointer.lineTo (centre + direction * (10.0f * scale));
    g.setColour (c.text.withMultipliedAlpha (alpha));
    g.strokePath (pointer, juce::PathStrokeType (2.0f * scale, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

// Linear slider: thin track, accent fill from the start (or from zero when bipolar), round thumb
void AdelieLookAndFeel::drawLinearSlider (juce::Graphics& g, int x, int y, int width, int height, float sliderPos,
                                          float minSliderPos, float maxSliderPos,
                                          juce::Slider::SliderStyle style, juce::Slider& slider) {
    if (style != juce::Slider::LinearHorizontal && style != juce::Slider::LinearVertical) {
        LookAndFeel_V4::drawLinearSlider (g, x, y, width, height, sliderPos, minSliderPos, maxSliderPos, style, slider);
        return;
    }
    const auto& c = Theme::colours();
    const bool horizontal = style == juce::Slider::LinearHorizontal;
    const float alpha = slider.isEnabled() ? 1.0f : 0.4f;
    const auto bounds = juce::Rectangle<float> ((float) x, (float) y, (float) width, (float) height);
    constexpr float thickness = 3.0f;
    const auto track = horizontal ? bounds.withSizeKeepingCentre (bounds.getWidth(), thickness)
                                  : bounds.withSizeKeepingCentre (thickness, bounds.getHeight());
    g.setColour (c.border.withMultipliedAlpha (alpha));
    g.fillRoundedRectangle (track, thickness * 0.5f);

    const float from = isBipolar (slider) ? (float) slider.getPositionOfValue (0.0)
                                          : (horizontal ? track.getX() : track.getBottom());
    juce::Rectangle<float> fill = horizontal
        ? juce::Rectangle<float>::leftTopRightBottom (juce::jmin (from, sliderPos), track.getY(), juce::jmax (from, sliderPos), track.getBottom())
        : juce::Rectangle<float>::leftTopRightBottom (track.getX(), juce::jmin (from, sliderPos), track.getRight(), juce::jmax (from, sliderPos));
    g.setColour (c.accent.withMultipliedAlpha (alpha));
    g.fillRoundedRectangle (fill, thickness * 0.5f);

    const float thumbRadius = slider.isMouseOverOrDragging() ? 6.0f : 5.0f;
    const auto thumbCentre = horizontal ? juce::Point<float> (sliderPos, bounds.getCentreY())
                                        : juce::Point<float> (bounds.getCentreX(), sliderPos);
    const auto thumb = juce::Rectangle<float> (thumbRadius * 2.0f, thumbRadius * 2.0f).withCentre (thumbCentre);
    g.setColour (c.text.withMultipliedAlpha (alpha));
    g.fillEllipse (thumb);
    g.setColour (c.bg);
    g.drawEllipse (thumb, 1.0f);
}

juce::Label* AdelieLookAndFeel::createSliderTextBox (juce::Slider& slider) {
    auto* label = LookAndFeel_V4::createSliderTextBox (slider);
    label->setFont (Style::font (12.0f));
    label->setColour (juce::Label::backgroundColourId, juce::Colours::transparentBlack);
    label->setColour (juce::Label::outlineColourId, juce::Colours::transparentBlack);
    return label;
}

// Buttons -------------------------------------------------------------------------------------------

// surface fill, border outline (accent on hover), radius 6; toggle state (selected): accent fill
void AdelieLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& button, const juce::Colour&,
                                              bool isHighlighted, bool isDown) {
    const auto& c = Theme::colours();
    const auto bounds = button.getLocalBounds().toFloat().reduced (1.0f);
    const bool selected = button.getToggleState();
    const float alpha = button.isEnabled() ? 1.0f : 0.4f;
    g.setColour ((selected ? c.accent : (isDown ? c.border : c.surface)).withMultipliedAlpha (alpha));
    g.fillRoundedRectangle (bounds, 6.0f);
    if (!selected) {
        g.setColour ((isHighlighted && button.isEnabled() ? c.accent : c.border).withMultipliedAlpha (alpha));
        g.drawRoundedRectangle (bounds, 6.0f, 1.5f);
    }
}

void AdelieLookAndFeel::drawButtonText (juce::Graphics& g, juce::TextButton& button, bool, bool) {
    const auto& c = Theme::colours();
    const bool selected = button.getToggleState();
    const float alpha = button.isEnabled() ? 1.0f : 0.4f;
    auto area = button.getLocalBounds().reduced (6, 0);
    if (button.getProperties()["lit"]) {
        // effect on: a dot before the name
        const auto dot = juce::Rectangle<float> (5.0f, 5.0f).withCentre ({ (float) area.getX() + 3.0f, (float) area.getCentreY() });
        g.setColour (selected ? c.onAccent : c.accent);
        g.fillEllipse (dot);
        area.removeFromLeft (8);
    }
    g.setFont (getTextButtonFont (button, button.getHeight()));
    g.setColour ((selected ? c.onAccent : c.text).withMultipliedAlpha (alpha));
    g.drawFittedText (button.getButtonText(), area, juce::Justification::centred, 1, 0.8f);
}

void AdelieLookAndFeel::drawComboBox (juce::Graphics& g, int width, int height, bool, int, int, int, int,
                                      juce::ComboBox& box) {
    const auto& c = Theme::colours();
    const auto bounds = juce::Rectangle<float> (0.0f, 0.0f, (float) width, (float) height).reduced (0.5f);
    g.setColour (c.bg);
    g.fillRoundedRectangle (bounds, 4.0f);
    g.setColour (box.hasKeyboardFocus (true) || box.isMouseOver (true) ? c.accent : c.border);
    g.drawRoundedRectangle (bounds, 4.0f, 1.0f);
    // chevron
    const float cx = (float) width - 12.0f, cy = (float) height * 0.5f;
    juce::Path arrow;
    arrow.startNewSubPath (cx - 4.0f, cy - 2.0f);
    arrow.lineTo (cx, cy + 2.0f);
    arrow.lineTo (cx + 4.0f, cy - 2.0f);
    g.setColour (c.textMuted.withMultipliedAlpha (box.isEnabled() ? 1.0f : 0.4f));
    g.strokePath (arrow, juce::PathStrokeType (1.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

void AdelieLookAndFeel::positionComboBoxText (juce::ComboBox& box, juce::Label& label) {
    label.setBounds (6, 1, box.getWidth() - 26, box.getHeight() - 2);
    label.setFont (getComboBoxFont (box));
}

void AdelieLookAndFeel::drawPopupMenuBackground (juce::Graphics& g, int width, int height) {
    const auto& c = Theme::colours();
    g.fillAll (c.surface);
    g.setColour (c.border);
    g.drawRect (0, 0, width, height, 1);
}

// Tabs ----------------------------------------------------------------------------------------------

int AdelieLookAndFeel::getTabButtonBestWidth (juce::TabBarButton& button, int tabDepth) {
    const auto font = getTabButtonFont (button, (float) tabDepth);
    return juce::roundToInt (juce::GlyphArrangement::getStringWidth (font, button.getButtonText())) + 24;
}

// Tab name in bold; the front tab is in the main text colour, underlined in accent
void AdelieLookAndFeel::drawTabButton (juce::TabBarButton& button, juce::Graphics& g, bool isMouseOver, bool) {
    const auto& c = Theme::colours();
    const auto area = button.getActiveArea();
    const bool front = button.isFrontTab();
    g.setFont (getTabButtonFont (button, (float) area.getHeight()));
    g.setColour (front || isMouseOver ? c.text : c.textMuted);
    g.drawText (button.getButtonText(), area, juce::Justification::centred);
    if (front) {
        g.setColour (c.accent);
        g.fillRect (area.reduced (8, 0).removeFromBottom (2));
    }
}

void AdelieLookAndFeel::drawTabAreaBehindFrontButton (juce::TabbedButtonBar&, juce::Graphics& g, int w, int h) {
    g.setColour (Theme::colours().border);
    g.fillRect (0, h - 1, w, 1);
}

// Tooltips ------------------------------------------------------------------------------------------

juce::TextLayout AdelieLookAndFeel::layoutTooltip (const juce::String& text) const {
    juce::AttributedString string;
    string.setJustification (juce::Justification::centredLeft);
    string.append (text, Style::font (13.0f), Theme::colours().text);
    juce::TextLayout layout;
    layout.createLayoutWithBalancedLineLengths (string, 280.0f);
    return layout;
}

juce::Rectangle<int> AdelieLookAndFeel::getTooltipBounds (const juce::String& tipText, juce::Point<int> screenPos,
                                                          juce::Rectangle<int> parentArea) {
    const auto layout = layoutTooltip (tipText);
    const int w = (int) (layout.getWidth() + 16.0f);
    const int h = (int) (layout.getHeight() + 10.0f);
    return juce::Rectangle<int> (screenPos.x > parentArea.getCentreX() ? screenPos.x - (w + 12) : screenPos.x + 24,
                                 screenPos.y > parentArea.getCentreY() ? screenPos.y - (h + 6)  : screenPos.y + 6,
                                 w, h).constrainedWithin (parentArea);
}

void AdelieLookAndFeel::drawTooltip (juce::Graphics& g, const juce::String& text, int width, int height) {
    const auto& c = Theme::colours();
    const auto bounds = juce::Rectangle<float> ((float) width, (float) height);
    g.setColour (c.surface);
    g.fillRoundedRectangle (bounds, 4.0f);
    g.setColour (c.border);
    g.drawRoundedRectangle (bounds.reduced (0.5f), 4.0f, 1.0f);
    layoutTooltip (text).draw (g, bounds.reduced (8.0f, 5.0f));
}
