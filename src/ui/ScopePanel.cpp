#include "ui/ScopePanel.h"
#include "ui/Style.h"

namespace
{
    constexpr double windowSeconds = 0.025; // time shown across the display
    constexpr int    refreshRateHz = 30;
}

ScopePanel::ScopePanel (ScopeBuffer& source)
    : scope (source),
      history ((size_t) historySize, 0.0f),
      incoming ((size_t) ScopeBuffer::capacity, 0.0f) {
    setOpaque (false);
    startTimerHz (refreshRateHz);
}

ScopePanel::~ScopePanel() {
    stopTimer();
}

void ScopePanel::resized() {
    displayArea = getLocalBounds().reduced (10);
    displayArea.removeFromTop (Style::panelTitleHeight - 10);
}

void ScopePanel::timerCallback() {
    const int numNew = scope.pull (incoming.data(), (int) incoming.size());
    if (numNew == 0)
        return; // no audio processed since the last frame: keep the last trace
    if (numNew >= historySize) {
        std::copy_n (incoming.begin() + (numNew - historySize), historySize, history.begin());
    } else {
        std::move (history.begin() + numNew, history.end(), history.begin());
        std::copy_n (incoming.begin(), numNew, history.end() - numNew);
    }
    repaint (displayArea);
}

// Start of the window: the latest rising zero crossing that leaves a full window after it,
// searched over two windows back (enough for a 20 Hz wave). Free-running when there is none.
int ScopePanel::findTrigger (int windowSize) const {
    const int latest = historySize - windowSize;
    const int earliest = juce::jmax (1, latest - 2 * windowSize);
    for (int t = latest; t >= earliest; --t)
        if (history[(size_t) (t - 1)] < 0.0f && history[(size_t) t] >= 0.0f)
            return t;
    return latest;
}

void ScopePanel::paint (juce::Graphics& g) {
    Style::panel (g, getLocalBounds(), "Scope");
    const auto area = displayArea.toFloat();
    Style::displayBox (g, area);
    const auto inner = area.reduced (4.0f);
    g.setColour (Style::colours().border);
    g.drawHorizontalLine (juce::roundToInt (inner.getCentreY()), inner.getX(), inner.getRight());

    const int windowSize = juce::jlimit (64, historySize / 3,
                                         juce::roundToInt (scope.getSampleRate() * windowSeconds));
    const int start = findTrigger (windowSize);
    const float halfHeight = inner.getHeight() * 0.5f;
    trace.clear();
    for (int i = 0; i < windowSize; ++i) {
        const float x = inner.getX() + inner.getWidth() * (float) i / (float) (windowSize - 1);
        const float sample = juce::jlimit (-1.0f, 1.0f, history[(size_t) (start + i)]);
        const float y = inner.getCentreY() - sample * halfHeight;
        if (i == 0)
            trace.startNewSubPath (x, y);
        else
            trace.lineTo (x, y);
    }
    // the trace in the accent colour, no gradient under it (a waveform, not a curve display)
    g.setColour (Style::colours().accent);
    g.strokePath (trace, juce::PathStrokeType (1.5f, juce::PathStrokeType::curved));
}
