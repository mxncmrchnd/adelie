#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "ui/Style.h"

namespace
{
    constexpr double aspectRatio = (double) MainView::designWidth / (double) MainView::designHeight;
    constexpr int minWidth = 660, maxWidth = 1650; // 0.6x to 1.5x the design size

    int heightFor (int width) { return juce::roundToInt (width / aspectRatio); }
}

AdelieAudioProcessorEditor::AdelieAudioProcessorEditor (AdelieAudioProcessor& p)
    : AudioProcessorEditor (&p), processor (p), view (p) {
    setOpaque (true);
    view.onThemeToggle = [this] { toggleTheme(); };
    addAndMakeVisible (view); // before setResizable, so that the resize corner stays on top
    // After the view is a child: setLookAndFeel tells every component below it, and sliders rebuild
    // their value boxes with it. Set earlier, the boxes kept JUCE's default style (outlined).
    setLookAndFeel (&lookAndFeel);

    setResizable (true, true);
    setResizeLimits (minWidth, heightFor (minWidth), maxWidth, heightFor (maxWidth));
    getConstrainer()->setFixedAspectRatio (aspectRatio);
    int width = processor.editorWidth.load();
    if (width <= 0) {
        // never resized: the design size, smaller if the screen can't fit it
        width = MainView::designWidth;
        if (auto* display = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay()) {
            const auto screen = display->userArea;
            width = juce::jmin (width, juce::roundToInt (screen.getWidth() * 0.95),
                                juce::roundToInt (screen.getHeight() * 0.9 * aspectRatio));
        }
    }
    width = juce::jlimit (minWidth, maxWidth, width);
    setSize (width, heightFor (width));
}

AdelieAudioProcessorEditor::~AdelieAudioProcessorEditor() {
    setLookAndFeel (nullptr);
}

void AdelieAudioProcessorEditor::toggleTheme() {
    Theme::setLight (!Theme::isLight());
    lookAndFeel.applyPalette();
    sendLookAndFeelChange(); // every component re-reads its colours
    repaint();
}

void AdelieAudioProcessorEditor::paint (juce::Graphics& g) {
    g.fillAll (Style::colours().bg);
}

void AdelieAudioProcessorEditor::resized() {
    const float scale = (float) getWidth() / (float) MainView::designWidth;
    view.setTransform (juce::AffineTransform::scale (scale));
    view.setBounds (0, 0, MainView::designWidth, MainView::designHeight);
    processor.editorWidth = getWidth();
}
