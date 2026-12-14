#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "ModSlotControl.h"
#include "Controls.h"

// Parameter IDs of one ADSR envelope
struct EnvelopeIDs { juce::String attack, decay, sustain, release; };

// Curve of an ADSR envelope, redrawn when its parameters change
class ADSRDisplay : public juce::Component,
                    private juce::AudioProcessorValueTreeState::Listener {
    public:
        ADSRDisplay (juce::AudioProcessorValueTreeState& state, const EnvelopeIDs& envelopeIDs);
        ~ADSRDisplay() override;
        void paint (juce::Graphics& g) override;
    private:
        void parameterChanged (const juce::String&, float) override;
        juce::AudioProcessorValueTreeState& apvts;
        const EnvelopeIDs ids;
        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ADSRDisplay)
};

// One envelope (one tab of the Modulators panel): curve + 4 knobs,
// plus the modulation slots of the given source (mod envelope), shown in a column on the right
class EnvelopeTab : public juce::Component {
    public:
        EnvelopeTab (juce::AudioProcessorValueTreeState& state, const EnvelopeIDs& envelopeIDs, int slotSource = -1);
        void resized() override;
    private:
        ADSRDisplay display;
        std::vector<std::unique_ptr<ModSlotControl>> slots;
        LabelledKnob attackKnob, decayKnob, sustainKnob, releaseKnob;
        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (EnvelopeTab)
};
