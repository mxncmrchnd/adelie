#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include <vector>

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
    void setLFOModulation (float ampMod, float pitchMult);
    void setGlideParams (bool mono, float glideTime);

    void setMonoConfig(bool mono, bool first) {
        isMonoMode = mono;
        isFirstVoice = first;
    }

    bool canPlayNote() { return isEnabled; }
    void setEnabled(bool shouldBeEnabled) { isEnabled = shouldBeEnabled; }   

private:
    static constexpr int numOscillators  = 3;
    static constexpr int maxUnisonVoices = 8;

    bool isMonoMode = false;
    bool isFirstVoice = false;
    float glideTime = -1.0f;
    std::vector<int> heldNotes;
    bool isEnabled = true;
    
    juce::LinearSmoothedValue<float> smoothedPitch; // Pour le glissement de fréquence
    float lastTargetPitch = 0.0f;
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

    float lfoAmpMod    = 1.0f;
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

    // Public so the editor's keyboard component can access it
    juce::MidiKeyboardState keyboardState;

private:
    bool lastMonoMode = false;
    juce::Synthesiser synthesiser;
    static constexpr int numVoices = 8;

    double lfoAmpPhase   = 0.0;
    double lfoPitchPhase = 0.0;

    juce::dsp::StateVariableTPTFilter<float> lowPassFilter;
    juce::dsp::StateVariableTPTFilter<float> highPassFilter;

    static float computeLFO (double phase, int waveType);

    SynthVoice* currentMonoVoice = nullptr;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AdelieAudioProcessor)
};