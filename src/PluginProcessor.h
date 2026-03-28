#pragma once
#include <juce_audio_processors/juce_audio_processors.h>

//==============================================================================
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

//==============================================================================
class SynthVoice : public juce::SynthesiserVoice
{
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

    // LFO modulation values set each block by the processor
    // ampMod: multiplier 0.0 to 1.0 applied to output gain
    // pitchMult: frequency multiplier from pitch LFO (2^(semitones/12))
    void setLFOModulation (float ampMod, float pitchMult);

private:
    static constexpr int numOscillators  = 3;
    static constexpr int maxUnisonVoices = 8;

    struct OscState
    {
        OscParams params;
        double angles     [maxUnisonVoices] = {};
        double angleDeltas[maxUnisonVoices] = {};
        float  panL       [maxUnisonVoices] = {};
        float  panR       [maxUnisonVoices] = {};
    };

    OscState oscStates[numOscillators];

    int    currentMidiNote = 60;
    double level           = 0.0;

    float lfoAmpMod   = 1.0f;
    float lfoPitchMult = 1.0f;

    juce::ADSR   adsr;
    juce::Random noiseRandom;

    void        computeAngleDeltas (int oscIndex);
    static float generateSample (int waveType, double angle, juce::Random& rng);
};

//==============================================================================
class SynthSound : public juce::SynthesiserSound
{
public:
    bool appliesToNote    (int) override { return true; }
    bool appliesToChannel (int) override { return true; }
};

//==============================================================================
class AdelieAudioProcessor final : public juce::AudioProcessor
{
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

private:
    juce::Synthesiser synthesiser;
    static constexpr int numVoices = 8;

    // LFO state — phases run continuously, never reset
    double lfoAmpPhase   = 0.0;
    double lfoPitchPhase = 0.0;

    // Compute one LFO sample given a phase (0→1) and wave type
    static float computeLFO (double phase, int waveType);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AdelieAudioProcessor)
};