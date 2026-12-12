#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "Parameters.h"
#include "dsp/SynthVoice.h"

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
        double getTailLengthSeconds() const override { return 0.0; }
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
        void updateVoices (int numSamples);
        void migrateState (juce::ValueTree& state, int fromVersion);

        static constexpr int numVoices = 16;
        ParameterRefs params;
        juce::Synthesiser synthesiser;
        double lfoAmpPhase   = 0.0;
        double lfoPitchPhase = 0.0;
        juce::SmoothedValue<float> masterGain;
        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AdelieAudioProcessor)
};
