#include "PluginProcessor.h"
#include "PluginEditor.h"

//==============================================================================
// SynthVoice

bool SynthVoice::canPlaySound (juce::SynthesiserSound* sound)
{
    return dynamic_cast<SynthSound*> (sound) != nullptr;
}

void SynthVoice::startNote (int midiNoteNumber, float velocity,
                             juce::SynthesiserSound*, int /*pitchWheelPosition*/)
{
    currentMidiNote = midiNoteNumber;
    level = velocity * 0.15;

    for (int o = 0; o < numOscillators; ++o)
    {
        for (int v = 0; v < maxUnisonVoices; ++v)
            oscStates[o].angles[v] = 0.0;
        computeAngleDeltas (o);
    }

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
    }
}

void SynthVoice::pitchWheelMoved (int) {}
void SynthVoice::controllerMoved (int, int) {}

void SynthVoice::setADSRParameters (const juce::ADSR::Parameters& params)
{
    adsr.setParameters (params);
}

void SynthVoice::setOscParams (int oscIndex, const OscParams& params)
{
    oscStates[oscIndex].params = params;
    if (isVoiceActive())
        computeAngleDeltas (oscIndex);
}

void SynthVoice::computeAngleDeltas (int oscIndex)
{
    auto& state  = oscStates[oscIndex];
    auto& params = state.params;

    if (! params.enabled) return;

    // Base frequency: MIDI note + pitch offset in semitones
    double baseFreq = juce::MidiMessage::getMidiNoteInHertz (currentMidiNote + params.pitchSemitones);
    int n = juce::jlimit (1, maxUnisonVoices, params.numUnisonVoices);

    for (int v = 0; v < n; ++v)
    {
        // Detune: spread voices symmetrically around centre
        // Centre voice (or only voice) gets 0 detune
        double centOffset = (n == 1) ? 0.0
                                      : (v - (n - 1) * 0.5) * params.detuneCents;
        double freq = baseFreq * std::pow (2.0, centOffset / 1200.0);
        state.angleDeltas[v] = freq / getSampleRate() * juce::MathConstants<double>::twoPi;

        // Panning: centre voice panned to 0, others spread left/right
        float panPos = (n <= 1) ? 0.0f
                                 : (float) ((v - (n - 1) * 0.5) / ((n - 1) * 0.5)) * params.spread;
        panPos = juce::jlimit (-1.0f, 1.0f, panPos);

        // Equal-power panning
        state.panL[v] = std::sqrt (0.5f * (1.0f - panPos));
        state.panR[v] = std::sqrt (0.5f * (1.0f + panPos));
    }
}

float SynthVoice::generateSample (int waveType, double angle, juce::Random& rng)
{
    switch (waveType)
    {
        case 0: // Sine
            return (float) std::sin (angle);

        case 1: // Saw
        {
            double phase = angle / juce::MathConstants<double>::twoPi;
            return (float) (2.0 * (phase - std::floor (phase + 0.5)));
        }

        case 2: // Triangle
            return (float) (2.0 / juce::MathConstants<double>::pi * std::asin (std::sin (angle)));

        case 3: // Square
            return std::sin (angle) >= 0.0 ? 1.0f : -1.0f;

        case 4: // Noise
            return rng.nextFloat() * 2.0f - 1.0f;

        default:
            return (float) std::sin (angle);
    }
}

void SynthVoice::renderNextBlock (juce::AudioBuffer<float>& outputBuffer,
                                   int startSample, int numSamples)
{
    // Skip if no oscillators are enabled
    bool anyEnabled = false;
    for (int o = 0; o < numOscillators; ++o)
        if (oscStates[o].params.enabled) { anyEnabled = true; break; }
    if (! anyEnabled) return;

    bool isStereo = outputBuffer.getNumChannels() >= 2;

    while (--numSamples >= 0)
    {
        float adsrGain   = adsr.getNextSample();
        float leftSample = 0.0f, rightSample = 0.0f;

        for (int o = 0; o < numOscillators; ++o)
        {
            auto& state = oscStates[o];
            if (! state.params.enabled) continue;

            int n = juce::jlimit (1, maxUnisonVoices, state.params.numUnisonVoices);
            float oscL = 0.0f, oscR = 0.0f;

            for (int v = 0; v < n; ++v)
            {
                float s = generateSample (state.params.waveType, state.angles[v], noiseRandom);
                oscL += s * state.panL[v];
                oscR += s * state.panR[v];
                state.angles[v] += state.angleDeltas[v];
            }

            // Normalise by unison voice count so volume stays consistent
            oscL /= (float) n;
            oscR /= (float) n;

            leftSample  += oscL * state.params.volume;
            rightSample += oscR * state.params.volume;
        }

        float gainedL = leftSample  * (float) level * adsrGain;
        float gainedR = rightSample * (float) level * adsrGain;

        if (isStereo)
        {
            outputBuffer.addSample (0, startSample, gainedL);
            outputBuffer.addSample (1, startSample, gainedR);
        }
        else
        {
            outputBuffer.addSample (0, startSample, (gainedL + gainedR) * 0.5f);
        }

        ++startSample;

        if (! adsr.isActive())
        {
            clearCurrentNote();
            break;
        }
    }
}

//==============================================================================
// Parameter layout

juce::AudioProcessorValueTreeState::ParameterLayout AdelieAudioProcessor::createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    // ADSR
    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        "attack",  "Attack",
        juce::NormalisableRange<float> (0.001f, 5.0f, 0.001f, 0.5f), 0.01f));

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        "decay",   "Decay",
        juce::NormalisableRange<float> (0.001f, 5.0f, 0.001f, 0.5f), 0.1f));

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        "sustain", "Sustain",
        juce::NormalisableRange<float> (0.0f, 1.0f, 0.001f), 0.8f));

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        "release", "Release",
        juce::NormalisableRange<float> (0.001f, 10.0f, 0.001f, 0.5f), 0.3f));

    // Oscillators
    const juce::StringArray waveTypes { "Sine", "Saw", "Triangle", "Square", "Noise" };

    for (int i = 1; i <= 3; ++i)
    {
        juce::String id   = "osc" + juce::String (i) + "_";
        juce::String name = "OSC " + juce::String (i) + " ";

        params.push_back (std::make_unique<juce::AudioParameterBool> (
            id + "enabled", name + "Enabled", i == 1)); // OSC1 on by default

        params.push_back (std::make_unique<juce::AudioParameterChoice> (
            id + "wave", name + "Wave", waveTypes, 0));

        params.push_back (std::make_unique<juce::AudioParameterFloat> (
            id + "volume", name + "Volume",
            juce::NormalisableRange<float> (0.0f, 1.0f, 0.001f),
            i == 1 ? 1.0f : 0.7f));

        params.push_back (std::make_unique<juce::AudioParameterInt> (
            id + "pitch", name + "Pitch", -24, 24, 0));

        params.push_back (std::make_unique<juce::AudioParameterFloat> (
            id + "detune", name + "Detune",
            juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f), 0.0f));

        params.push_back (std::make_unique<juce::AudioParameterInt> (
            id + "voices", name + "Voices", 1, 8, 1));

        params.push_back (std::make_unique<juce::AudioParameterFloat> (
            id + "spread", name + "Spread",
            juce::NormalisableRange<float> (0.0f, 1.0f, 0.001f), 0.0f));
    }

    return { params.begin(), params.end() };
}

//==============================================================================
// Processor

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

    // Update ADSR parameters
    juce::ADSR::Parameters adsrParams;
    adsrParams.attack  = apvts.getRawParameterValue ("attack") ->load();
    adsrParams.decay   = apvts.getRawParameterValue ("decay")  ->load();
    adsrParams.sustain = apvts.getRawParameterValue ("sustain")->load();
    adsrParams.release = apvts.getRawParameterValue ("release")->load();

    // Update oscillator parameters
    OscParams oscParams[3];
    for (int i = 0; i < 3; ++i)
    {
        juce::String id = "osc" + juce::String (i + 1) + "_";
        oscParams[i].enabled         = apvts.getRawParameterValue (id + "enabled")->load() > 0.5f;
        oscParams[i].waveType        = (int) apvts.getRawParameterValue (id + "wave")   ->load();
        oscParams[i].volume          = apvts.getRawParameterValue (id + "volume") ->load();
        oscParams[i].pitchSemitones  = (int) apvts.getRawParameterValue (id + "pitch")  ->load();
        oscParams[i].detuneCents     = apvts.getRawParameterValue (id + "detune") ->load();
        oscParams[i].numUnisonVoices = (int) apvts.getRawParameterValue (id + "voices") ->load();
        oscParams[i].spread          = apvts.getRawParameterValue (id + "spread") ->load();
    }

    // Push parameters to all voices
    for (int v = 0; v < synthesiser.getNumVoices(); ++v)
    {
        if (auto* voice = dynamic_cast<SynthVoice*> (synthesiser.getVoice (v)))
        {
            voice->setADSRParameters (adsrParams);
            for (int o = 0; o < 3; ++o)
                voice->setOscParams (o, oscParams[o]);
        }
    }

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