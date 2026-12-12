#include "Parameters.h"

namespace
{
    // Version hint for AU hosts. Parameters added later get the version they appeared in.
    constexpr int firstVersion        = 1;
    constexpr int oscExtrasVersion    = 2; // phase 2: oscillator extras

    juce::ParameterID pid (const juce::String& id, int version = firstVersion) { return { id, version }; }

    std::atomic<float>* lookup (juce::AudioProcessorValueTreeState& state, const juce::String& id)
    {
        auto* value = state.getRawParameterValue (id);
        jassert (value != nullptr); // unknown parameter ID
        return value;
    }
}

juce::AudioProcessorValueTreeState::ParameterLayout Params::createLayout()
{
    using namespace ParamIDs;
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;
    // ADSR
    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        pid (attack),  "Attack",  juce::NormalisableRange<float> (0.001f, 2.0f, 0.0f, 0.4f), 0.01f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        pid (decay),   "Decay",   juce::NormalisableRange<float> (0.001f, 2.0f, 0.0f, 0.4f), 0.1f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        pid (sustain), "Sustain", juce::NormalisableRange<float> (0.0f, 1.0f, 0.00f), 0.8f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        pid (release), "Release", juce::NormalisableRange<float> (0.005f, 3.0f, 0.0f, 0.4f), 0.3f));
    // Oscillators
    // Index 3 was "Square": it is now a pulse whose width defaults to 50 % (a square)
    const juce::StringArray waveTypes { "Sine", "Saw", "Triangle", "Pulse", "Noise" };
    for (int i = 0; i < numOscillators; ++i) {
        const juce::String name = "OSC " + juce::String (i + 1) + " ";
        params.push_back (std::make_unique<juce::AudioParameterBool> (
            pid (osc (i, oscEnabled)), name + "Enabled", i == 0));
        params.push_back (std::make_unique<juce::AudioParameterChoice> (
            pid (osc (i, oscWave)), name + "Wave", waveTypes, 0));
        params.push_back (std::make_unique<juce::AudioParameterFloat> (
            pid (osc (i, oscVolume)), name + "Volume",
            juce::NormalisableRange<float> (0.0f, 1.0f, 0.001f), i == 0 ? 1.0f : 0.7f));
        params.push_back (std::make_unique<juce::AudioParameterInt> (
            pid (osc (i, oscPitch)), name + "Pitch", -12, 12, 0));
        params.push_back (std::make_unique<juce::AudioParameterFloat> (
            pid (osc (i, oscDetune)), name + "Detune",
            juce::NormalisableRange<float> (0.0f, 100.0f, 0.5f), 0.0f));
        params.push_back (std::make_unique<juce::AudioParameterInt> (
            pid (osc (i, oscVoices)), name + "Voices", 1, 8, 1));
        params.push_back (std::make_unique<juce::AudioParameterFloat> (
            pid (osc (i, oscSpread)), name + "Spread",
            juce::NormalisableRange<float> (0.0f, 1.0f, 0.001f), 0.0f));
    }
    // Oscillator extras (phase 2). Defaults reproduce the sound of earlier versions.
    const juce::StringArray phaseModes { "Free", "Random", "Reset" };
    for (int i = 0; i < numOscillators; ++i) {
        const juce::String name = "OSC " + juce::String (i + 1) + " ";
        params.push_back (std::make_unique<juce::AudioParameterInt> (
            pid (osc (i, oscOctave), oscExtrasVersion), name + "Octave", -3, 3, 0));
        params.push_back (std::make_unique<juce::AudioParameterFloat> (
            pid (osc (i, oscFine), oscExtrasVersion), name + "Fine",
            juce::NormalisableRange<float> (-100.0f, 100.0f, 0.1f), 0.0f));
        params.push_back (std::make_unique<juce::AudioParameterFloat> (
            pid (osc (i, oscPulseWidth), oscExtrasVersion), name + "Pulse Width",
            juce::NormalisableRange<float> (0.05f, 0.95f, 0.001f), 0.5f));
        params.push_back (std::make_unique<juce::AudioParameterFloat> (
            pid (osc (i, oscPan), oscExtrasVersion), name + "Pan",
            juce::NormalisableRange<float> (-1.0f, 1.0f, 0.001f), 0.0f));
        params.push_back (std::make_unique<juce::AudioParameterChoice> (
            pid (osc (i, oscPhase), oscExtrasVersion), name + "Phase", phaseModes, 0));
        if (i == 0)
            continue; // osc 1 is the modulator of osc 2 and 3
        params.push_back (std::make_unique<juce::AudioParameterBool> (
            pid (osc (i, oscSync), oscExtrasVersion), name + "Sync", false));
        params.push_back (std::make_unique<juce::AudioParameterFloat> (
            pid (osc (i, oscFm), oscExtrasVersion), name + "FM",
            juce::NormalisableRange<float> (0.0f, 1.0f, 0.001f, 0.5f), 0.0f));
        params.push_back (std::make_unique<juce::AudioParameterBool> (
            pid (osc (i, oscRing), oscExtrasVersion), name + "Ring Mod", false));
    }
    // LFOs
    const juce::StringArray lfoWaves { "Sine", "Saw", "Square" };
    const juce::StringArray lfoRates { "1/1", "1/2", "1/4", "1/8", "1/16" };
    params.push_back (std::make_unique<juce::AudioParameterChoice> (
        pid (lfoAmpWave),  "LFO Amp Wave",  lfoWaves, 0));
    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        pid (lfoAmpDepth), "LFO Amp Depth",
        juce::NormalisableRange<float> (0.0f, 1.0f, 0.001f), 0.0f));
    params.push_back (std::make_unique<juce::AudioParameterChoice> (
        pid (lfoAmpRate),  "LFO Amp Rate",  lfoRates, 2));
    params.push_back (std::make_unique<juce::AudioParameterChoice> (
        pid (lfoPitchWave),  "LFO Pitch Wave",  lfoWaves, 0));
    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        pid (lfoPitchDepth), "LFO Pitch Depth",
        juce::NormalisableRange<float> (0.0f, 12.0f, 0.01f), 0.0f));
    params.push_back (std::make_unique<juce::AudioParameterChoice> (
        pid (lfoPitchRate),  "LFO Pitch Rate",  lfoRates, 2));
    // Filters
    params.push_back (std::make_unique<juce::AudioParameterBool> (
        pid (lpEnabled), "LP Enabled", false));
    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        pid (lpCutoff), "LP Cutoff",
        juce::NormalisableRange<float> (20.0f, 20000.0f, 0.1f, 0.25f), 20000.0f));
    params.push_back (std::make_unique<juce::AudioParameterBool> (
        pid (hpEnabled), "HP Enabled", false));
    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        pid (hpCutoff), "HP Cutoff",
        juce::NormalisableRange<float> (20.0f, 20000.0f, 0.1f, 0.25f), 20.0f));
    // Defaults (no resonance, 12 dB) give the same response as Adelie 1.0.0
    const juce::StringArray filterSlopes { "12 dB", "24 dB" };
    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        pid (lpResonance), "LP Resonance", juce::NormalisableRange<float> (0.0f, 1.0f, 0.001f), 0.0f));
    params.push_back (std::make_unique<juce::AudioParameterChoice> (
        pid (lpSlope), "LP Slope", filterSlopes, 0));
    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        pid (hpResonance), "HP Resonance", juce::NormalisableRange<float> (0.0f, 1.0f, 0.001f), 0.0f));
    params.push_back (std::make_unique<juce::AudioParameterChoice> (
        pid (hpSlope), "HP Slope", filterSlopes, 0));
    // Mono + glide
    params.push_back (std::make_unique<juce::AudioParameterBool> (pid (mono), "Mono Mode", false));
    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        pid (glide), "Glide", juce::NormalisableRange<float> (0.0f, 2.0f, 0.001f, 0.3f), 0.0f));
    // Master volume
    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        pid (masterVol), "Master Volume", juce::NormalisableRange<float> (0.0f, 1.0f, 0.001f), 0.8f));
    return { params.begin(), params.end() };
}

ParameterRefs::ParameterRefs (juce::AudioProcessorValueTreeState& state)
{
    using namespace ParamIDs;
    attack  = lookup (state, ParamIDs::attack);
    decay   = lookup (state, ParamIDs::decay);
    sustain = lookup (state, ParamIDs::sustain);
    release = lookup (state, ParamIDs::release);
    for (int i = 0; i < Params::numOscillators; ++i) {
        osc[i].enabled = lookup (state, ParamIDs::osc (i, oscEnabled));
        osc[i].wave    = lookup (state, ParamIDs::osc (i, oscWave));
        osc[i].volume  = lookup (state, ParamIDs::osc (i, oscVolume));
        osc[i].pitch   = lookup (state, ParamIDs::osc (i, oscPitch));
        osc[i].detune  = lookup (state, ParamIDs::osc (i, oscDetune));
        osc[i].voices  = lookup (state, ParamIDs::osc (i, oscVoices));
        osc[i].spread  = lookup (state, ParamIDs::osc (i, oscSpread));
        osc[i].octave     = lookup (state, ParamIDs::osc (i, oscOctave));
        osc[i].fine       = lookup (state, ParamIDs::osc (i, oscFine));
        osc[i].pulseWidth = lookup (state, ParamIDs::osc (i, oscPulseWidth));
        osc[i].pan        = lookup (state, ParamIDs::osc (i, oscPan));
        osc[i].phase      = lookup (state, ParamIDs::osc (i, oscPhase));
        if (i > 0) {
            osc[i].sync = lookup (state, ParamIDs::osc (i, oscSync));
            osc[i].fm   = lookup (state, ParamIDs::osc (i, oscFm));
            osc[i].ring = lookup (state, ParamIDs::osc (i, oscRing));
        }
    }
    lfoAmpWave    = lookup (state, ParamIDs::lfoAmpWave);
    lfoAmpDepth   = lookup (state, ParamIDs::lfoAmpDepth);
    lfoAmpRate    = lookup (state, ParamIDs::lfoAmpRate);
    lfoPitchWave  = lookup (state, ParamIDs::lfoPitchWave);
    lfoPitchDepth = lookup (state, ParamIDs::lfoPitchDepth);
    lfoPitchRate  = lookup (state, ParamIDs::lfoPitchRate);
    lowPass  = { lookup (state, lpEnabled), lookup (state, lpCutoff), lookup (state, lpResonance), lookup (state, lpSlope) };
    highPass = { lookup (state, hpEnabled), lookup (state, hpCutoff), lookup (state, hpResonance), lookup (state, hpSlope) };
    mono      = lookup (state, ParamIDs::mono);
    glide     = lookup (state, ParamIDs::glide);
    masterVol = lookup (state, ParamIDs::masterVol);
}
