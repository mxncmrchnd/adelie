#include "EffectsPanel.h"
#include "Parameters.h"

namespace
{
    // Value text of the knobs
    juce::String percent (double v) { return juce::String (juce::roundToInt (v * 100.0)) + " %"; }
    double fromPercent (const juce::String& t) { return t.getDoubleValue() / 100.0; }
    juce::String hertz (double v) { return juce::String (v, v < 1.0 ? 2 : 1) + " Hz"; }
    juce::String kilohertz (double v) { return v >= 1000.0 ? juce::String (v / 1000.0, 1) + " kHz"
                                                           : juce::String (juce::roundToInt (v)) + " Hz"; }
    double fromHertz (const juce::String& t) { return t.getDoubleValue() * (t.containsIgnoreCase ("k") ? 1000.0 : 1.0); }
    juce::String millis (double v) { return v < 10.0 ? juce::String (v, 1) + " ms" : juce::String (juce::roundToInt (v)) + " ms"; }
    juce::String decibels (double v) { return (v > 0.0 ? "+" : "") + juce::String (v, 1) + " dB"; }
    juce::String ratio (double v) { return juce::String (v, 1) + ":1"; }
    double plain (const juce::String& t) { return t.getDoubleValue(); }

    const char* const onIDs[] = { ParamIDs::distOn, ParamIDs::chorusOn, ParamIDs::phaserOn, ParamIDs::delayOn,
                                  ParamIDs::reverbOn, ParamIDs::eqOn, ParamIDs::compOn };
    const char* const effectNames[] = { "DIST", "CHORUS", "PHASER", "DELAY", "REVERB", "EQ", "COMP" };
}

// FxPage
FxPage::FxPage (juce::AudioProcessorValueTreeState& state, const char* onID, const juce::String& onTooltip)
    : apvts (state) {
    addToggle (onID, "ON", onTooltip);
}

FxPage::~FxPage() {
    if (switchParamID.isNotEmpty())
        apvts.removeParameterListener (switchParamID, this);
}

LabelledKnob& FxPage::addKnob (const char* id, const juce::String& label,
                               std::function<juce::String (double)> toText,
                               std::function<double (const juce::String&)> fromText) {
    auto knob = std::make_unique<LabelledKnob> (apvts, id, label);
    knob->setTextFormat (std::move (toText), std::move (fromText));
    auto& ref = *knob;
    addAndMakeVisible (ref);
    cells.push_back (std::move (knob));
    return ref;
}

LabelledChoice& FxPage::addChoice (const char* id, const juce::String& label) {
    auto choice = std::make_unique<LabelledChoice> (apvts, id, label);
    auto& ref = *choice;
    addAndMakeVisible (ref);
    cells.push_back (std::move (choice));
    return ref;
}

void FxPage::addToggle (const char* id, const juce::String& text, const juce::String& tooltip) {
    toggles.push_back (std::make_unique<AttachedToggle> (apvts, id, text));
    toggles.back()->button.setTooltip (tooltip);
    addAndMakeVisible (*toggles.back());
}

void FxPage::showLastCellOnlyWhen (const char* switchID, bool whenOn) {
    if (switchParamID.isEmpty()) {
        switchParamID = switchID;
        apvts.addParameterListener (switchParamID, this);
    }
    jassert (switchParamID == switchID); // one switch per page
    switchedCells.push_back ({ cells.back().get(), whenOn });
    updateSwitchedCells();
}

void FxPage::parameterChanged (const juce::String&, float) {
    juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<FxPage> (this)] {
        if (safe != nullptr)
            safe->updateSwitchedCells();
    });
}

void FxPage::updateSwitchedCells() {
    const bool switchOn = apvts.getRawParameterValue (switchParamID)->load() > 0.5f;
    for (auto& [cell, whenOn] : switchedCells)
        cell->setVisible (switchOn == whenOn);
    resized(); // hidden cells leave no gap
}

void FxPage::resized() {
    auto area = getLocalBounds();
    auto toggleRow = area.removeFromTop (24);
    const int toggleW = toggleRow.getWidth() / 3;
    for (auto& toggle : toggles)
        toggle->setBounds (toggleRow.removeFromLeft (toggleW).reduced (2, 0));
    area.removeFromTop (6);
    // visible cells, 3 per row
    constexpr int columns = 3;
    const int cellW = area.getWidth() / columns;
    const int cellH = area.getHeight() / 2;
    int index = 0;
    for (auto& cell : cells) {
        if (!cell->isVisible())
            continue;
        const int row = index / columns, col = index % columns;
        juce::Rectangle<int> bounds (area.getX() + col * cellW, area.getY() + row * cellH, cellW, cellH);
        if (dynamic_cast<LabelledChoice*> (cell.get()) != nullptr)
            bounds = bounds.withSizeKeepingCentre (cellW, 44); // dropdown + label
        cell->setBounds (bounds.reduced (2, 0));
        ++index;
    }
}

// EffectsPanel
EffectsPanel::EffectsPanel (juce::AudioProcessorValueTreeState& state) : apvts (state) {
    using namespace ParamIDs;
    pages[0] = std::make_unique<FxPage> (state, distOn, "Distortion: soft clipping, then a tone filter");
    pages[0]->addKnob (distDrive, "Drive", [] (double v) { return "+" + juce::String (juce::roundToInt (v * 36.0)) + " dB"; },
                       [] (const juce::String& t) { return t.getDoubleValue() / 36.0; });
    pages[0]->addKnob (distTone, "Tone", percent, fromPercent);
    pages[0]->addKnob (distMix,  "Mix",  percent, fromPercent);

    pages[1] = std::make_unique<FxPage> (state, chorusOn, "Chorus");
    pages[1]->addKnob (chorusRate,  "Rate",  hertz,   plain);
    pages[1]->addKnob (chorusDepth, "Depth", percent, fromPercent);
    pages[1]->addKnob (chorusMix,   "Mix",   percent, fromPercent);

    pages[2] = std::make_unique<FxPage> (state, phaserOn, "Phaser");
    pages[2]->addKnob (phaserRate,     "Rate",     hertz,   plain);
    pages[2]->addKnob (phaserDepth,    "Depth",    percent, fromPercent);
    pages[2]->addKnob (phaserFeedback, "Feedback", percent, fromPercent);
    pages[2]->addKnob (phaserMix,      "Mix",      percent, fromPercent);

    pages[3] = std::make_unique<FxPage> (state, delayOn, "Delay");
    pages[3]->addToggle (delaySync,     "SYNC",      "Lit: time in note values at the host tempo. Dim: time in ms.");
    pages[3]->addToggle (delayPingPong, "PING-PONG", "Echoes alternate between left and right");
    pages[3]->addChoice (delayRate, "Time");
    pages[3]->showLastCellOnlyWhen (delaySync, true);
    pages[3]->addKnob (delayTime, "Time", millis, plain);
    pages[3]->showLastCellOnlyWhen (delaySync, false);
    pages[3]->addKnob (delayFeedback, "Feedback", percent, fromPercent);
    pages[3]->addKnob (delayMix,      "Mix",      percent, fromPercent);

    pages[4] = std::make_unique<FxPage> (state, reverbOn, "Reverb");
    pages[4]->addKnob (reverbSize,    "Size",    percent, fromPercent);
    pages[4]->addKnob (reverbDamping, "Damping", percent, fromPercent);
    pages[4]->addKnob (reverbWidth,   "Width",   percent, fromPercent);
    pages[4]->addKnob (reverbMix,     "Mix",     percent, fromPercent);

    pages[5] = std::make_unique<FxPage> (state, eqOn, "3-band EQ: low shelf at 200 Hz, mid peak, high shelf at 5 kHz");
    pages[5]->addKnob (eqLow,     "Low",      decibels,  plain);
    pages[5]->addKnob (eqMid,     "Mid",      decibels,  plain);
    pages[5]->addKnob (eqHigh,    "High",     decibels,  plain);
    pages[5]->addKnob (eqMidFreq, "Mid Freq", kilohertz, fromHertz);

    pages[6] = std::make_unique<FxPage> (state, compOn, "Compressor, last in the chain");
    pages[6]->addKnob (compThreshold, "Threshold", decibels, plain);
    pages[6]->addKnob (compRatio,     "Ratio",     ratio,    plain);
    pages[6]->addKnob (compAttack,    "Attack",    millis,   plain);
    pages[6]->addKnob (compRelease,   "Release",   millis,   plain);
    pages[6]->addKnob (compMakeup,    "Makeup",    decibels, plain);

    for (int i = 0; i < numEffects; ++i) {
        addChildComponent (*pages[i]);
        Style::rateButton (selectButtons[i], effectNames[i]);
        selectButtons[i].setTooltip ("Show this effect. Lit text: the effect is on.");
        selectButtons[i].onClick = [this, i] { select (i); };
        addAndMakeVisible (selectButtons[i]);
        apvts.addParameterListener (onIDs[i], this);
    }
    select (0);
}

EffectsPanel::~EffectsPanel() {
    for (auto* id : onIDs)
        apvts.removeParameterListener (id, this);
}

void EffectsPanel::select (int index) {
    selected = index;
    for (int i = 0; i < numEffects; ++i)
        pages[i]->setVisible (i == selected);
    updateButtons();
}

void EffectsPanel::parameterChanged (const juce::String&, float) {
    juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<EffectsPanel> (this)] {
        if (safe != nullptr)
            safe->updateButtons();
    });
}

// Selected effect: lighter button. Effect on: light text; off: dim text.
void EffectsPanel::updateButtons() {
    for (int i = 0; i < numEffects; ++i) {
        const bool isOn = apvts.getRawParameterValue (onIDs[i])->load() > 0.5f;
        selectButtons[i].setColour (juce::TextButton::buttonColourId, i == selected ? Style::activeBtn() : Style::darkBtn());
        selectButtons[i].setColour (juce::TextButton::textColourOffId, isOn ? juce::Colours::lightgrey : Style::dimGrey());
    }
}

void EffectsPanel::paint (juce::Graphics& g) {
    auto bounds = getLocalBounds().toFloat().reduced (1.0f);
    g.setColour (Style::panelBg());
    g.fillRoundedRectangle (bounds, 4.0f);
    g.setColour (Style::border());
    g.drawRoundedRectangle (bounds, 4.0f, 1.0f);
    g.setFont (Style::font (12.0f, Style::Weight::bold));
    g.setColour (Style::grey());
    g.drawText ("EFFECTS", getLocalBounds().reduced (10, 6).removeFromTop (18), juce::Justification::centredLeft);
}

void EffectsPanel::resized() {
    auto area = getLocalBounds().reduced (8, 6);
    area.removeFromTop (22); // title
    // selector: 4 buttons, then 3
    const int buttonH = 22;
    auto row1 = area.removeFromTop (buttonH);
    area.removeFromTop (2);
    auto row2 = area.removeFromTop (buttonH);
    const int buttonW = row1.getWidth() / 4;
    for (int i = 0; i < numEffects; ++i) {
        auto& row = i < 4 ? row1 : row2;
        selectButtons[i].setBounds (row.removeFromLeft (buttonW).reduced (1, 0));
    }
    area.removeFromTop (8);
    for (auto& page : pages)
        page->setBounds (area);
}
