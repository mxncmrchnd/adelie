#include "PluginProcessor.h"
#include "PluginEditor.h"

//==============================================================================
bool SynthVoice::canPlaySound (juce::SynthesiserSound* sound)
{
    return dynamic_cast<SynthSound*> (sound) != nullptr;
}

void SynthVoice::startNote (int midiNoteNumber, float velocity,
                             juce::SynthesiserSound*, int /*pitchWheelPosition*/)
{
    currentAngle = 0.0;
    level        = velocity * 0.15;
    tailOff      = 0.0;

    double frequency = juce::MidiMessage::getMidiNoteInHertz (midiNoteNumber);
    double cyclesPerSample = frequency / getSampleRate();
    angleDelta = cyclesPerSample * juce::MathConstants<double>::twoPi;
}

void SynthVoice::stopNote (float /*velocity*/, bool allowTailOff)
{
    if (allowTailOff)
    {
        if (tailOff == 0.0)
            tailOff = 1.0;
    }
    else
    {
        clearCurrentNote();
        angleDelta = 0.0;
    }
}

void SynthVoice::pitchWheelMoved (int) {}
void SynthVoice::controllerMoved (int, int) {}

void SynthVoice::renderNextBlock (juce::AudioBuffer<float>& outputBuffer,
                                   int startSample, int numSamples)
{
    if (angleDelta == 0.0) return;

    if (tailOff > 0.0)
    {
        while (--numSamples >= 0)
        {
            float sample = (float) (std::sin (currentAngle) * level * tailOff);

            for (int channel = 0; channel < outputBuffer.getNumChannels(); ++channel)
                outputBuffer.addSample (channel, startSample, sample);

            currentAngle += angleDelta;
            ++startSample;
            tailOff *= 0.99;

            if (tailOff <= 0.005)
            {
                clearCurrentNote();
                angleDelta = 0.0;
                break;
            }
        }
    }
    else
    {
        while (--numSamples >= 0)
        {
            float sample = (float) (std::sin (currentAngle) * level);

            for (int channel = 0; channel < outputBuffer.getNumChannels(); ++channel)
                outputBuffer.addSample (channel, startSample, sample);

            currentAngle += angleDelta;
            ++startSample;
        }
    }
}

//==============================================================================
AdelieAudioProcessor::AdelieAudioProcessor()
     : AudioProcessor (BusesProperties()
                      .withOutput ("Output", juce::AudioChannelSet::stereo(), true))
{
    synthesiser.addSound (new SynthSound());

    for (int i = 0; i < numVoices; ++i)
        synthesiser.addVoice (new SynthVoice());
}

AdelieAudioProcessor::~AdelieAudioProcessor() {}

const juce::String AdelieAudioProcessor::getName() const { return JucePlugin_Name; }

bool AdelieAudioProcessor::acceptsMidi() const
{
#if JucePlugin_WantsMidiInput
    return true;
#else
    return false;
#endif
}

bool AdelieAudioProcessor::producesMidi() const
{
#if JucePlugin_ProducesMidiOutput
    return true;
#else
    return false;
#endif
}

bool AdelieAudioProcessor::isMidiEffect() const
{
#if JucePlugin_IsMidiEffect
    return true;
#else
    return false;
#endif
}

double AdelieAudioProcessor::getTailLengthSeconds() const { return 0.0; }
int AdelieAudioProcessor::getNumPrograms() { return 1; }
int AdelieAudioProcessor::getCurrentProgram() { return 0; }
void AdelieAudioProcessor::setCurrentProgram (int index) { juce::ignoreUnused (index); }
const juce::String AdelieAudioProcessor::getProgramName (int index) { juce::ignoreUnused (index); return {}; }
void AdelieAudioProcessor::changeProgramName (int index, const juce::String& newName) { juce::ignoreUnused (index, newName); }

void AdelieAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    synthesiser.setCurrentPlaybackSampleRate (sampleRate);
    juce::ignoreUnused (samplesPerBlock);
}

void AdelieAudioProcessor::releaseResources() {}

bool AdelieAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    if (layouts.getMainOutputChannelSet() != juce::AudioChannelSet::mono()
     && layouts.getMainOutputChannelSet() != juce::AudioChannelSet::stereo())
        return false;
    return true;
}

void AdelieAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer,
                                          juce::MidiBuffer& midiMessages)
{
    juce::ScopedNoDenormals noDenormals;
    buffer.clear();
    synthesiser.renderNextBlock (buffer, midiMessages, 0, buffer.getNumSamples());
}

bool AdelieAudioProcessor::hasEditor() const { return true; }

juce::AudioProcessorEditor* AdelieAudioProcessor::createEditor()
{
    return new AdelieAudioProcessorEditor (*this);
}

void AdelieAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    juce::ignoreUnused (destData);
}

void AdelieAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    juce::ignoreUnused (data, sizeInBytes);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new AdelieAudioProcessor();
}