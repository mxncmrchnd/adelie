#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "Controls.h"

// The controls of one effect: a row of toggles (ON first), then knobs and dropdowns in a 3-column grid.
// Optionally, some cells are shown only when a bool parameter is on or off (the delay's synced rate
// and its time in ms share one cell).
class FxPage : public juce::Component,
               private juce::AudioProcessorValueTreeState::Listener {
    public:
        FxPage (juce::AudioProcessorValueTreeState& state, const char* onID, const juce::String& onTooltip);
        ~FxPage() override;
        LabelledKnob&   addKnob (const char* id, const juce::String& label,
                                 std::function<juce::String (double)> toText,
                                 std::function<double (const juce::String&)> fromText);
        LabelledChoice& addChoice (const char* id, const juce::String& label);
        // a switch in the top row; labels as for SegmentedControl (one label: a single on/off segment)
        void addToggle (const char* id, juce::StringArray labels, const juce::String& tooltip);
        // the last added cell is shown only while the switch parameter is `whenOn`
        void showLastCellOnlyWhen (const char* switchID, bool whenOn);
        void resized() override;
    private:
        void parameterChanged (const juce::String&, float) override;
        void updateSwitchedCells();

        juce::AudioProcessorValueTreeState& apvts;
        juce::String switchParamID;
        std::vector<std::unique_ptr<SegmentedControl>> toggles;
        std::vector<std::unique_ptr<juce::Component>> cells;
        std::vector<std::pair<juce::Component*, bool>> switchedCells;
        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (FxPage)
};

// Effects panel (bottom right): one button per effect (a dot when the effect is on);
// clicking one shows its page, and that button stays highlighted
class EffectsPanel : public juce::Component,
                     private juce::AudioProcessorValueTreeState::Listener {
    public:
        explicit EffectsPanel (juce::AudioProcessorValueTreeState& state);
        ~EffectsPanel() override;
        void paint (juce::Graphics& g) override;
        void resized() override;
    private:
        static constexpr int numEffects = 7;
        void select (int index);
        void updateButtons();
        void parameterChanged (const juce::String&, float) override;

        juce::AudioProcessorValueTreeState& apvts;
        juce::TextButton selectButtons[numEffects];
        std::unique_ptr<FxPage> pages[numEffects];
        int selected = 0;
        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (EffectsPanel)
};
