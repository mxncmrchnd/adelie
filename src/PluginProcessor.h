#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include <vector>

// Oscillator parameters
struct OscParams
{
    bool  enabled         = false;
    int   waveType        = 0;
    float volume          = 1.0f;
    int   pitchSemitones  = 0;
    float detuneCents     = 0.0f;
    int   numUnisonVoices = 1;
    float spread          = 0.0f;
};

// Filter parameters (one LP or HP filter)
struct FilterParams
{
    bool  enabled   = false;
    float cutoff    = 1000.0f;
    float resonance = 0.0f;   // 0..1
    int   slope     = 0;      // 0 = 12 dB/oct, 1 = 24 dB/oct
};

// One per-voice filter (LP or HP), stereo.
// 12 dB/oct = one state-variable stage, 24 dB/oct = two cascaded stages.
// Cutoff is smoothed; coefficients are updated every few samples by advance().
class VoiceFilter {
    public:
        void  prepare (double sampleRate, juce::dsp::StateVariableTPTFilterType type);
        void  setParams (const FilterParams& newParams);
        void  snapToTarget();                 // jump to the target cutoff and clear state (new note)
        void  advance (int numSamples);       // move the cutoff smoothing forward
        float processSample (int channel, float x);
        void  snapToZero();
        bool  isEnabled() const { return params.enabled; }
        // Q of each stage for a given slope and resonance (shared with the UI display)
        static void getStageQs (int slope, float resonance, float& q0, float& q1);
    private:
        void  applyCutoff (float hz);
        void  updateResonance();
        float clampCutoff (float hz) const;
        juce::dsp::StateVariableTPTFilter<float> stages[2];
        juce::SmoothedValue<float, juce::ValueSmoothingTypes::Multiplicative> cutoff;
        FilterParams params;
        double sampleRate = 0.0;
        bool   prepared   = false;
};

// SynthVoice class
class SynthVoice : public juce::SynthesiserVoice {
    public:
        bool canPlaySound (juce::SynthesiserSound* sound) override;
        void startNote (int midiNoteNumber, float velocity,
                        juce::SynthesiserSound*, int pitchWheelPosition) override;
        void stopNote (float velocity, bool allowTailOff) override;
        void pitchWheelMoved (int newPitchWheelValue) override;
        void controllerMoved (int controllerNumber, int newControllerValue) override;
        void renderNextBlock (juce::AudioBuffer<float>& outputBuffer,
                            int startSample, int numSamples) override;
        void setADSRParameters (const juce::ADSR::Parameters& params);
        void setOscParams (int oscIndex, const OscParams& params);
        void setLFOModulation (float ampMod, float pitchMult);
        void setFilterParams (const FilterParams& lowPass, const FilterParams& highPass);
        void setCurrentPlaybackSampleRate (double newRate) override;
        void setMonoConfig(bool mono, bool first) {
            isMonoMode = mono;
            isFirstVoice = first;
        }
        bool canPlayNote() { return isEnabled; }
        void setEnabled(bool shouldBeEnabled) { isEnabled = shouldBeEnabled; }  
        void setGlideTime (float seconds, double sampleRate); 
    private:
        static constexpr int numOscillators  = 3;
        static constexpr int maxUnisonVoices = 8;
        bool isMonoMode = false;
        bool isFirstVoice = false;
        std::vector<int> heldNotes;
        bool isEnabled = true;
        struct OscState {
            OscParams params;
            double angles     [maxUnisonVoices] = {};
            double angleDeltas[maxUnisonVoices] = {};
            float  panL       [maxUnisonVoices] = {};
            float  panR       [maxUnisonVoices] = {};
        };
        OscState oscStates[numOscillators];
        int    currentMidiNote = 60;
        double level           = 0.0;
        float lfoAmpMod    = 1.0f;
        float lfoPitchMult = 1.0f;
        juce::ADSR   adsr;
        juce::Random noiseRandom;
        // per-voice filters (HP then LP)
        static constexpr int filterUpdateInterval = 16; // samples between cutoff coefficient updates
        VoiceFilter lowPassFilter, highPassFilter;
        //  glide parameters
        float currentNotePitch = 60.0f;
        float targetNotePitch = 60.0f;
        float glideCoeff = 0.0f;
        bool glideActive = false;
        // private functions
        static float generateSample (int waveType, double angle, juce::Random& rng);
};

// SynthSound class
class SynthSound : public juce::SynthesiserSound {
    public:
        bool appliesToNote    (int) override { return true; }
        bool appliesToChannel (int) override { return true; }
};

// AudioProcessor class
class AdelieAudioProcessor final : public juce::AudioProcessor {
    public:
        AdelieAudioProcessor();
        ~AdelieAudioProcessor() override;
        void prepareToPlay (double sampleRate, int samplesPerBlock) override;
        void releaseResources() override;
        bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
        void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
        using AudioProcessor::processBlock;
        juce::AudioProcessorEditor* createEditor() override;
        bool hasEditor() const override;
        const juce::String getName() const override;
        bool acceptsMidi() const override;
        bool producesMidi() const override;
        bool isMidiEffect() const override;
        double getTailLengthSeconds() const override;
        int getNumPrograms() override;
        int getCurrentProgram() override;
        void setCurrentProgram (int index) override;
        const juce::String getProgramName (int index) override;
        void changeProgramName (int index, const juce::String& newName) override;
        void getStateInformation (juce::MemoryBlock& destData) override;
        void setStateInformation (const void* data, int sizeInBytes) override;
        juce::AudioProcessorValueTreeState apvts;
        static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();
        juce::MidiKeyboardState keyboardState;
    private:
        bool lastMonoMode = false;
        juce::Synthesiser synthesiser;
        static constexpr int numVoices = 8;
        double lfoAmpPhase   = 0.0;
        double lfoPitchPhase = 0.0;
        static float computeLFO (double phase, int waveType);
        SynthVoice* currentMonoVoice = nullptr;
        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AdelieAudioProcessor)
};