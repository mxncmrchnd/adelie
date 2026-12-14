#include "Parameters.h"

namespace
{
    // Version hint for AU hosts. Parameters added later get the version they appeared in.
    constexpr int firstVersion        = 1;
    constexpr int oscExtrasVersion    = 2; // phase 2: oscillator extras
    constexpr int modulationVersion   = 3; // phase 3: modulation engine
    constexpr int voicingVersion      = 4; // phase 4: voice management
    constexpr int effectsVersion      = 5; // phase 5: effects
    constexpr int arpVersion          = 6; // phase 7: arpeggiator
    constexpr int analogVersion       = 7; // phase 8: oversampling, filter drive, drift
    constexpr int outputVersion       = 8; // output soft clipper

    juce::NormalisableRange<float> logRange (float min, float max) // even steps per octave on the knob
    {
        return { min, max,
                 [] (float start, float end, float t) { return start * std::pow (end / start, t); },
                 [] (float start, float end, float v) { return std::log (v / start) / std::log (end / start); } };
    }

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
    // LFOs (IDs of the former amp and pitch LFOs). Shapes are appended, never reordered.
    // Depth (0..1) scales the amounts of the LFO's slots; lfoPitch_depth was 0..12 semitones
    // before state version 4 (converted in migrateState).
    const juce::StringArray lfoWaves { "Sine", "Saw", "Square", "Triangle", "S&H" };
    // Note values (1/4 = one beat). Only the names changed from the first version ("1/1"..."1/16", in beats):
    // the indices, which are what is saved, are the same.
    const juce::StringArray lfoRates { "1/4", "1/8", "1/16", "1/32", "1/64" };
    for (int i = 0; i < Params::numLfos; ++i) {
        const juce::String name = "LFO " + juce::String (i + 1) + " ";
        params.push_back (std::make_unique<juce::AudioParameterChoice> (
            pid (lfo (i, lfoWave)), name + "Wave", lfoWaves, 0));
        params.push_back (std::make_unique<juce::AudioParameterFloat> (
            pid (lfo (i, lfoDepth)), name + "Depth",
            juce::NormalisableRange<float> (0.0f, 1.0f, 0.001f), 1.0f));
        params.push_back (std::make_unique<juce::AudioParameterChoice> (
            pid (lfo (i, lfoRate)), name + "Rate", lfoRates, 2));
    }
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

    // Modulation engine (phase 3)
    const auto envTime = [] (float max) { return juce::NormalisableRange<float> (0.001f, max, 0.0f, 0.4f); };
    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        pid (modEnvAttack, modulationVersion),  "Mod Env Attack",  envTime (2.0f), 0.01f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        pid (modEnvDecay, modulationVersion),   "Mod Env Decay",   envTime (2.0f), 0.3f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        pid (modEnvSustain, modulationVersion), "Mod Env Sustain", juce::NormalisableRange<float> (0.0f, 1.0f), 0.0f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        pid (modEnvRelease, modulationVersion), "Mod Env Release", envTime (3.0f), 0.3f));
    for (int i = 0; i < Params::numLfos; ++i) {
        const juce::String name = "LFO " + juce::String (i + 1) + " ";
        params.push_back (std::make_unique<juce::AudioParameterBool> (
            pid (lfo (i, lfoSync), modulationVersion), name + "Sync", true));
        params.push_back (std::make_unique<juce::AudioParameterFloat> (
            pid (lfo (i, lfoHz), modulationVersion), name + "Rate Hz",
            juce::NormalisableRange<float> (0.05f, 20.0f, 0.001f, 0.3f), 2.0f));
        params.push_back (std::make_unique<juce::AudioParameterBool> (
            pid (lfo (i, lfoRetrig), modulationVersion), name + "Retrigger", false));
    }
    const auto destinations = ModDest::names();
    const juce::StringArray sourceNames { "Mod Env", "LFO 1", "LFO 2", "Velocity", "Mod Wheel", "Aftertouch" };
    for (int s = 0; s < ModSlots::count; ++s) {
        const auto& info = ModSlots::table[s];
        const juce::String name = sourceNames[info.source] + " Slot " + juce::String (info.indexInSource + 1) + " ";
        params.push_back (std::make_unique<juce::AudioParameterChoice> (
            pid (slotDest (s), modulationVersion), name + "Destination", destinations, ModDest::none));
        params.push_back (std::make_unique<juce::AudioParameterFloat> (
            pid (slotAmount (s), modulationVersion), name + "Amount",
            juce::NormalisableRange<float> (-1.0f, 1.0f, 0.001f), 0.0f));
    }
    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        pid (lpKeytrack, modulationVersion), "LP Key Tracking", juce::NormalisableRange<float> (0.0f, 1.0f, 0.001f), 0.0f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        pid (hpKeytrack, modulationVersion), "HP Key Tracking", juce::NormalisableRange<float> (0.0f, 1.0f, 0.001f), 0.0f));
    // 100 % = level follows velocity fully, as in earlier versions
    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        pid (velocityToAmp, modulationVersion), "Velocity to Amp", juce::NormalisableRange<float> (0.0f, 1.0f, 0.001f), 1.0f));
    params.push_back (std::make_unique<juce::AudioParameterInt> (
        pid (bendRange, modulationVersion), "Pitch Bend Range", 0, 24, 2));

    // Voice management (phase 4). Defaults keep the earlier behavior: 16 voices, mono legato with last-note priority.
    params.push_back (std::make_unique<juce::AudioParameterInt> (
        pid (polyphony, voicingVersion), "Polyphony", 1, 16, 16));
    params.push_back (std::make_unique<juce::AudioParameterChoice> (
        pid (voiceSteal, voicingVersion), "Voice Steal", juce::StringArray { "Oldest", "Quietest", "Lowest" }, 0));
    params.push_back (std::make_unique<juce::AudioParameterChoice> (
        pid (monoPriority, voicingVersion), "Mono Priority", juce::StringArray { "Last", "Low", "High" }, 0));
    params.push_back (std::make_unique<juce::AudioParameterBool> (
        pid (monoRetrigger, voicingVersion), "Mono Retrigger", false));
    params.push_back (std::make_unique<juce::AudioParameterChoice> (
        pid (glideMode, voicingVersion), "Glide Mode", juce::StringArray { "Legato", "Always" }, 0));

    // Effects (phase 5). All off by default: older projects sound the same.
    auto addBool = [&] (const char* id, const juce::String& name, bool def) {
        params.push_back (std::make_unique<juce::AudioParameterBool> (pid (id, effectsVersion), name, def));
    };
    auto addFloat = [&] (const char* id, const juce::String& name, juce::NormalisableRange<float> range, float def) {
        params.push_back (std::make_unique<juce::AudioParameterFloat> (pid (id, effectsVersion), name, range, def));
    };
    const juce::NormalisableRange<float> unit (0.0f, 1.0f, 0.001f);
    const juce::NormalisableRange<float> eqGain (-12.0f, 12.0f, 0.1f);
    addBool  (distOn,    "Distortion On", false);
    addFloat (distDrive, "Distortion Drive", unit, 0.5f);
    addFloat (distTone,  "Distortion Tone",  unit, 0.7f);
    addFloat (distMix,   "Distortion Mix",   unit, 1.0f);
    addBool  (chorusOn,    "Chorus On", false);
    addFloat (chorusRate,  "Chorus Rate",  logRange (0.05f, 5.0f), 0.8f);
    addFloat (chorusDepth, "Chorus Depth", unit, 0.4f);
    addFloat (chorusMix,   "Chorus Mix",   unit, 0.5f);
    addBool  (phaserOn,       "Phaser On", false);
    addFloat (phaserRate,     "Phaser Rate",     logRange (0.05f, 5.0f), 0.5f);
    addFloat (phaserDepth,    "Phaser Depth",    unit, 0.6f);
    addFloat (phaserFeedback, "Phaser Feedback", juce::NormalisableRange<float> (-0.9f, 0.9f, 0.001f), 0.4f);
    addFloat (phaserMix,      "Phaser Mix",      unit, 0.5f);
    addBool  (delayOn,   "Delay On", false);
    addBool  (delaySync, "Delay Sync", true);
    // Synced delay times, as note values (see Delay::rateInBeats). Append only.
    params.push_back (std::make_unique<juce::AudioParameterChoice> (
        pid (delayRate, effectsVersion), "Delay Rate",
        juce::StringArray { "1/32", "1/16T", "1/16", "1/16D", "1/8T", "1/8", "1/8D", "1/4T", "1/4", "1/4D", "1/2", "1/1" }, 5));
    addFloat (delayTime,     "Delay Time",     logRange (1.0f, 2000.0f), 375.0f);
    addFloat (delayFeedback, "Delay Feedback", juce::NormalisableRange<float> (0.0f, 0.95f, 0.001f), 0.4f);
    addBool  (delayPingPong, "Delay Ping-Pong", false);
    addFloat (delayMix,      "Delay Mix",      unit, 0.3f);
    addBool  (reverbOn,      "Reverb On", false);
    addFloat (reverbSize,    "Reverb Size",    unit, 0.5f);
    addFloat (reverbDamping, "Reverb Damping", unit, 0.5f);
    addFloat (reverbWidth,   "Reverb Width",   unit, 1.0f);
    addFloat (reverbMix,     "Reverb Mix",     unit, 0.25f);
    addBool  (eqOn,      "EQ On", false);
    addFloat (eqLow,     "EQ Low",  eqGain, 0.0f);
    addFloat (eqMid,     "EQ Mid",  eqGain, 0.0f);
    addFloat (eqMidFreq, "EQ Mid Frequency", logRange (200.0f, 8000.0f), 1000.0f);
    addFloat (eqHigh,    "EQ High", eqGain, 0.0f);
    addBool  (compOn,        "Compressor On", false);
    addFloat (compThreshold, "Compressor Threshold", juce::NormalisableRange<float> (-40.0f, 0.0f, 0.1f), -12.0f);
    addFloat (compRatio,     "Compressor Ratio",     juce::NormalisableRange<float> (1.0f, 20.0f, 0.01f, 0.4f), 3.0f);
    addFloat (compAttack,    "Compressor Attack",    logRange (0.1f, 100.0f), 10.0f);
    addFloat (compRelease,   "Compressor Release",   logRange (10.0f, 1000.0f), 150.0f);
    addFloat (compMakeup,    "Compressor Makeup",    juce::NormalisableRange<float> (0.0f, 24.0f, 0.1f), 0.0f);

    // Arpeggiator (phase 7). Off by default. Choice lists: append only.
    params.push_back (std::make_unique<juce::AudioParameterBool> (pid (arpOn, arpVersion), "Arp On", false));
    params.push_back (std::make_unique<juce::AudioParameterChoice> (
        pid (arpMode, arpVersion), "Arp Mode",
        juce::StringArray { "Up", "Down", "Up/Down", "Random", "As Played" }, 0));
    params.push_back (std::make_unique<juce::AudioParameterInt> (pid (arpOctaves, arpVersion), "Arp Octaves", 1, 4, 1));
    params.push_back (std::make_unique<juce::AudioParameterChoice> (
        pid (arpRate, arpVersion), "Arp Rate",
        juce::StringArray { "1/4", "1/4T", "1/8", "1/8T", "1/16", "1/16T", "1/32" }, 4));
    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        pid (arpGate, arpVersion), "Arp Gate", juce::NormalisableRange<float> (0.05f, 1.0f, 0.01f), 0.5f));
    params.push_back (std::make_unique<juce::AudioParameterBool> (pid (arpLatch, arpVersion), "Arp Latch", false));

    // Analog touches and oversampling (phase 8). Defaults keep the earlier sound.
    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        pid (filterDrive, analogVersion), "Filter Drive", juce::NormalisableRange<float> (0.0f, 1.0f, 0.001f), 0.0f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        pid (drift, analogVersion), "Drift", juce::NormalisableRange<float> (0.0f, 1.0f, 0.001f), 0.0f));
    params.push_back (std::make_unique<juce::AudioParameterChoice> (
        pid (oversampling, analogVersion), "Oversampling", juce::StringArray { "Off", "2x", "4x" }, 0));

    // Output soft clipper: off by default (older projects sound the same)
    params.push_back (std::make_unique<juce::AudioParameterBool> (pid (outputClip, outputVersion), "Output Soft Clip", false));
    return { params.begin(), params.end() };
}

juce::String ParamIDs::slotDest (int slot) {
    const auto& info = ModSlots::table[slot];
    const char* prefixes[] = { "modenv", "lfoAmp", "lfoPitch", "velocity", "modwheel", "aftertouch" }; // by ModSource
    return juce::String (prefixes[info.source]) + "_slot" + juce::String (info.indexInSource + 1) + "_dest";
}

juce::String ParamIDs::slotAmount (int slot) {
    return slotDest (slot).replace ("_dest", "_amount");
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
    modEnvAttack  = lookup (state, ParamIDs::modEnvAttack);
    modEnvDecay   = lookup (state, ParamIDs::modEnvDecay);
    modEnvSustain = lookup (state, ParamIDs::modEnvSustain);
    modEnvRelease = lookup (state, ParamIDs::modEnvRelease);
    for (int i = 0; i < Params::numLfos; ++i) {
        lfo[i].wave   = lookup (state, ParamIDs::lfo (i, lfoWave));
        lfo[i].depth  = lookup (state, ParamIDs::lfo (i, lfoDepth));
        lfo[i].rate   = lookup (state, ParamIDs::lfo (i, lfoRate));
        lfo[i].sync   = lookup (state, ParamIDs::lfo (i, lfoSync));
        lfo[i].hz     = lookup (state, ParamIDs::lfo (i, lfoHz));
        lfo[i].retrig = lookup (state, ParamIDs::lfo (i, lfoRetrig));
    }
    for (int s = 0; s < ModSlots::count; ++s)
        slot[s] = { lookup (state, ParamIDs::slotDest (s)), lookup (state, ParamIDs::slotAmount (s)) };
    lowPass  = { lookup (state, lpEnabled), lookup (state, lpCutoff), lookup (state, lpResonance), lookup (state, lpSlope),
                 lookup (state, lpKeytrack) };
    highPass = { lookup (state, hpEnabled), lookup (state, hpCutoff), lookup (state, hpResonance), lookup (state, hpSlope),
                 lookup (state, hpKeytrack) };
    velocityToAmp = lookup (state, ParamIDs::velocityToAmp);
    bendRange     = lookup (state, ParamIDs::bendRange);
    mono      = lookup (state, ParamIDs::mono);
    glide     = lookup (state, ParamIDs::glide);
    masterVol = lookup (state, ParamIDs::masterVol);
    outputClip = lookup (state, ParamIDs::outputClip);
    polyphony     = lookup (state, ParamIDs::polyphony);
    voiceSteal    = lookup (state, ParamIDs::voiceSteal);
    monoPriority  = lookup (state, ParamIDs::monoPriority);
    monoRetrigger = lookup (state, ParamIDs::monoRetrigger);
    glideMode     = lookup (state, ParamIDs::glideMode);
    auto get = [&state] (const char* id) { return lookup (state, id); };
    fx = { get (distOn), get (distDrive), get (distTone), get (distMix),
           get (chorusOn), get (chorusRate), get (chorusDepth), get (chorusMix),
           get (phaserOn), get (phaserRate), get (phaserDepth), get (phaserFeedback), get (phaserMix),
           get (delayOn), get (delaySync), get (delayRate), get (delayTime), get (delayFeedback),
           get (delayPingPong), get (delayMix),
           get (reverbOn), get (reverbSize), get (reverbDamping), get (reverbWidth), get (reverbMix),
           get (eqOn), get (eqLow), get (eqMid), get (eqMidFreq), get (eqHigh),
           get (compOn), get (compThreshold), get (compRatio), get (compAttack), get (compRelease), get (compMakeup) };
    arp = { get (arpOn), get (arpMode), get (arpOctaves), get (arpRate), get (arpGate), get (arpLatch) };
    filterDrive  = get (ParamIDs::filterDrive);
    drift        = get (ParamIDs::drift);
    oversampling = get (ParamIDs::oversampling);
}
