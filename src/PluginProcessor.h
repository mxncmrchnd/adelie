#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "Parameters.h"
#include "dsp/AdelieSynth.h"
#include "dsp/Arpeggiator.h"
#include "dsp/FxChain.h"
#include "dsp/ScopeBuffer.h"
#include "presets/PresetManager.h"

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
        // Host programs: Init, then the factory presets (user presets are only in the preset menu)
        int getNumPrograms() override { return presetManager.getNumPrograms(); }
        int getCurrentProgram() override { return presetManager.getCurrentProgram(); }
        void setCurrentProgram (int index) override { presetManager.setCurrentProgram (index); }
        const juce::String getProgramName (int index) override { return presetManager.getProgramName (index); }
        void changeProgramName (int, const juce::String&) override {}
        void getStateInformation (juce::MemoryBlock& destData) override;
        void setStateInformation (const void* data, int sizeInBytes) override;
        // Migrates a state saved at `fromVersion` (missing parameters get their default) and loads it
        void loadState (juce::ValueTree state, int fromVersion);

        juce::AudioProcessorValueTreeState apvts; // declared before `params`, which reads from it
        juce::MidiKeyboardState keyboardState;
        PresetManager presetManager { *this };     // after apvts
        ScopeBuffer   scope;                       // output samples for the oscilloscope
        // Editor window width (the height follows the aspect ratio). Saved with the project, not in presets.
        // 0 = not set yet: the editor opens at the design size (1100 x 720), or smaller on a small screen.
        std::atomic<int> editorWidth { 0 };

    private:
        // Part of a block rendered in one go, with the mod wheel / aftertouch ramps over it
        struct Chunk {
            int   numSamples = 0;
            float modWheelStart = 0.0f, modWheelEnd = 0.0f;
            float aftertouchStart = 0.0f, aftertouchEnd = 0.0f;
            std::optional<double> ppq; // host position at the start of the chunk, while playing
        };
        void readHostTiming();
        void updateVoices (const Chunk& chunk);
        void renderSynth (juce::AudioBuffer<float>& buffer, const juce::MidiBuffer& midi, int start, int length);
        int  readOversamplingFactor() const;
        void updateLatency();
        void scanMidiControllers (const juce::MidiBuffer& midi);
        FxParams readFxParams() const;
        ArpSettings readArpSettings() const;
        void migrateState (juce::ValueTree& state, int fromVersion);

        static constexpr int numVoices = 16;
        ParameterRefs params;
        Arpeggiator arpeggiator;
        AdelieSynth synthesiser;
        FxChain     effects;
        double lfoPhase[Params::numLfos] = {}; // shared LFO positions in cycles, not wrapped (S&H counts cycles)
        double lastBpm    = 120.0;              // kept when the host stops reporting a tempo
        std::optional<double> hostPpq;          // host position in beats, only while the transport plays
        // Oversampling: the synth runs at 1x, 2x or 4x the host rate; the effects at the host rate
        std::array<std::unique_ptr<juce::dsp::Oversampling<float>>, 2> oversamplers; // 2x, 4x
        juce::MidiBuffer oversampledMidi; // the chunk's MIDI with times at the oversampled rate
        int oversamplingFactor = 1;
        int maxChunkSize       = 512;
        float  modWheel   = 0.0f;               // CC 1, 0..1
        float  aftertouch = 0.0f;               // channel pressure, 0..1
        juce::SmoothedValue<float> masterGain;
        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AdelieAudioProcessor)
};
