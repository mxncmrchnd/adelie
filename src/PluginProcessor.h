#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "Parameters.h"
#include "dsp/AdelieSynth.h"
#include "dsp/FxChain.h"

class AdelieAudioProcessor final : public juce::AudioProcessor {
    public:
        AdelieAudioProcessor();
        ~AdelieAudioProcessor() override = default;
        void prepareToPlay (double sampleRate, int samplesPerBlock) override;
        void releaseResources() override {}
        bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
        void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
        using AudioProcessor::processBlock;
        juce::AudioProcessorEditor* createEditor() override;
        bool hasEditor() const override { return true; }
        const juce::String getName() const override { return "Adelie"; }
        bool acceptsMidi() const override;
        bool producesMidi() const override;
        bool isMidiEffect() const override;
        // Longest delay + reverb tail, so hosts don't cut the effects off
        double getTailLengthSeconds() const override { return 10.0; }
        int getNumPrograms() override { return 1; }
        int getCurrentProgram() override { return 0; }
        void setCurrentProgram (int) override {}
        const juce::String getProgramName (int) override { return {}; }
        void changeProgramName (int, const juce::String&) override {}
        void getStateInformation (juce::MemoryBlock& destData) override;
        void setStateInformation (const void* data, int sizeInBytes) override;

        juce::AudioProcessorValueTreeState apvts; // declared before `params`, which reads from it
        juce::MidiKeyboardState keyboardState;

    private:
        void updateVoices (int numSamples, float modWheelStart, float aftertouchStart);
        void scanMidiControllers (const juce::MidiBuffer& midi);
        FxParams readFxParams() const;
        void migrateState (juce::ValueTree& state, int fromVersion);

        static constexpr int numVoices = 16;
        ParameterRefs params;
        AdelieSynth synthesiser;
        FxChain     effects;
        double lfoPhase[Params::numLfos] = {}; // shared LFO positions in cycles, not wrapped (S&H counts cycles)
        double lastBpm    = 120.0;              // kept when the host stops reporting a tempo
        float  modWheel   = 0.0f;               // CC 1, 0..1
        float  aftertouch = 0.0f;               // channel pressure, 0..1
        juce::SmoothedValue<float> masterGain;
        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AdelieAudioProcessor)
};
