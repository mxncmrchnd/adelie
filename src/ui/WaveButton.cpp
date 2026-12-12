#include "WaveButton.h"
#include "Style.h"

void WaveButton::drawWavePreview (juce::Graphics& g, juce::Rectangle<float> bounds, int waveType) {
    juce::Path path;
    const int steps = juce::jmax (2, (int) bounds.getWidth());
    for (int i = 0; i <= steps; ++i) {
        const float t = (float) i / (float) steps;
        const float phase = t * 1.5f;
        float y = 0.5f;
        switch (waveType) {
            case 1: { // Saw
                const float p = std::fmod (phase, 1.0f);
                y = 0.5f - 0.4f * (2.0f * p - 1.0f);
                break;
            }
            case 2: { // Triangle
                const float p = std::fmod (phase, 1.0f);
                const float tri = (p < 0.5f) ? (4.0f * p - 1.0f) : (3.0f - 4.0f * p);
                y = 0.5f - 0.4f * tri;
                break;
            }
            case 3: { // Square
                const float p = std::fmod (phase, 1.0f);
                y = 0.5f - 0.4f * (p < 0.5f ? 1.0f : -1.0f);
                break;
            }
            case 4: { // Noise: fixed pattern so the picture doesn't flicker
                static const float noiseTab[] = {
                    0.3f, 0.75f, 0.2f, 0.85f, 0.45f, 0.6f, 0.15f, 0.9f,
                    0.5f, 0.3f,  0.7f, 0.25f, 0.8f,  0.4f, 0.65f, 0.1f,
                    0.95f, 0.55f, 0.35f, 0.7f
                };
                y = noiseTab[juce::jlimit (0, 19, (int) (t * 19.0f))];
                break;
            }
            case 5: { // Sample & hold: random steps (fixed pattern)
                static const float stepTab[] = { 0.3f, 0.8f, 0.55f, 0.15f, 0.7f, 0.4f };
                y = stepTab[juce::jlimit (0, 5, (int) (t * 6.0f))];
                break;
            }
            default: // Sine
                y = 0.5f - 0.4f * std::sin (phase * juce::MathConstants<float>::twoPi);
        }
        const float x    = bounds.getX() + t * bounds.getWidth();
        const float yPos = bounds.getY() + y * bounds.getHeight();
        if (i == 0) path.startNewSubPath (x, yPos);
        else        path.lineTo (x, yPos);
    }
    g.strokePath (path, juce::PathStrokeType (1.5f));
}

void WaveButton::paint (juce::Graphics& g) {
    auto bounds = getLocalBounds().toFloat().reduced (2.0f);
    g.setColour (selected ? Style::activeBtn() : Style::darkBtn());
    g.fillRoundedRectangle (bounds, 4.0f);
    g.setColour (selected ? Style::border() : juce::Colour (0xff333333));
    g.drawRoundedRectangle (bounds, 4.0f, 1.0f);
    g.setColour (selected ? Style::grey() : Style::dimGrey());
    drawWavePreview (g, bounds.reduced (4.0f, 5.0f), waveIndex);
}
