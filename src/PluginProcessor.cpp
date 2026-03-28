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

    double frequency = juce::MidiMessage::getMidiNoteInHertz (midiNoteNumber);
    double cyclesPerSample = frequency / getSampleRate();
    angleDelta = cyclesPerSample * juce::MathConstants<double>::twoPi;

    adsr.noteOn();
}

void SynthVoice::stopNote (float /*velocity*/, bool allowTailOff)
{
    if (allowTailOff)
    {
        adsr.noteOff();
    }
    else
    {
        clearCurrentNote();
        adsr.reset();
        angleDelta = 0.0;
    }
}

void SynthVoice::pitchWheelMoved (int) {}
void SynthVoice::controllerMoved (int, int) {}

void SynthVoice::setADSRParameters (const juce::ADSR::Parameters& params)
{
    adsr.setParameters (params);
}

void SynthVoice::renderNextBlock (juce::AudioBuffer<float>& outputBuffer,
                                   int startSample, int numSamples)
{
    if (angleDelta == 0.0) return;

    while (--numSamples >= 0)
    {
        float adsrGain = adsr.getNextSample();
        float sample   = (float) (std::sin (currentAngle) * level * adsrGain);

        for (int channel = 0; channel < outputBuffer.getNumChannels(); ++channel)
            outputBuffer.addSample (channel, startSample, sample);

        currentAngle += angleDelta;
        ++startSample;

        // Once the ADSR has finished its release, clear the note
        if (! adsr.isActive())
        {
            clearCurrentNote();
            angleDelta = 0.0;
            break;
        }
    }
}

//==============================================================================
juce::AudioProcessorValueTreeState::ParameterLayout AdelieAudioProcessor::createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        "attack",  "Attack",  juce::NormalisableRange<float> (0.001f, 5.0f, 0.001f, 0.5f), 0.01f));

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        "decay",   "Decay",   juce::NormalisableRange<float> (0.001f, 5.0f, 0.001f, 0.5f), 0.1f));

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        "sustain", "Sustain", juce::NormalisableRange<float> (0.0f,   1.0f, 0.001f),        0.8f));

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        "release", "Release", juce::NormalisableRange<float> (0.001f, 10.0f, 0.001f, 0.5f), 0.3f));

    return { params.begin(), params.end() };
}

//==============================================================================
AdelieAudioProcessor::AdelieAudioProcessor()
     : AudioProcessor (BusesProperties()
                      .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
       apvts (*this, nullptr, "Parameters", createParameterLayout())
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
    juce::ignoreUnused (samplesPerBlock);
    synthesiser.setCurrentPlaybackSampleRate (sampleRate);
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

    // Update ADSR parameters on all voices every block
    juce::ADSR::Parameters adsrParams;
    adsrParams.attack  = apvts.getRawParameterValue ("attack") ->load();
    adsrParams.decay   = apvts.getRawParameterValue ("decay")  ->load();
    adsrParams.sustain = apvts.getRawParameterValue ("sustain")->load();
    adsrParams.release = apvts.getRawParameterValue ("release")->load();

    for (int i = 0; i < synthesiser.getNumVoices(); ++i)
        if (auto* voice = dynamic_cast<SynthVoice*> (synthesiser.getVoice (i)))
            voice->setADSRParameters (adsrParams);

    synthesiser.renderNextBlock (buffer, midiMessages, 0, buffer.getNumSamples());
}

bool AdelieAudioProcessor::hasEditor() const { return true; }

juce::AudioProcessorEditor* AdelieAudioProcessor::createEditor()
{
    return new AdelieAudioProcessorEditor (*this);
}

void AdelieAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml (state.createXml());
    copyXmlToBinary (*xml, destData);
}

void AdelieAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xml (getXmlFromBinary (data, sizeInBytes));
    if (xml != nullptr && xml->hasTagName (apvts.state.getType()))
        apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new AdelieAudioProcessor();
}