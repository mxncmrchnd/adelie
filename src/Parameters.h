#pragma once
#include <juce_audio_processors/juce_audio_processors.h>

// Parameter IDs. They are saved in host projects and presets:
// never rename them or reorder choice lists (see CLAUDE.md).
namespace ParamIDs
{
    // Amp envelope
    inline constexpr const char* attack  = "attack";
    inline constexpr const char* decay   = "decay";
    inline constexpr const char* sustain = "sustain";
    inline constexpr const char* release = "release";
    // Oscillators: "osc1_wave", "osc2_volume"... built by osc()
    inline constexpr const char* oscEnabled = "enabled";
    inline constexpr const char* oscWave    = "wave";
    inline constexpr const char* oscVolume  = "volume";
    inline constexpr const char* oscPitch   = "pitch";
    inline constexpr const char* oscDetune  = "detune";
    inline constexpr const char* oscVoices  = "voices";
    inline constexpr const char* oscSpread  = "spread";
    inline constexpr const char* oscOctave     = "octave";
    inline constexpr const char* oscFine       = "fine";
    inline constexpr const char* oscPulseWidth = "pw";
    inline constexpr const char* oscPan        = "pan";
    inline constexpr const char* oscPhase      = "phase";
    // osc 2 and 3 only: modulation by osc 1
    inline constexpr const char* oscSync = "sync";
    inline constexpr const char* oscFm   = "fm";
    inline constexpr const char* oscRing = "ring";
    inline juce::String osc (int index, const char* suffix) // index 0..2
    {
        return "osc" + juce::String (index + 1) + "_" + suffix;
    }
    // LFOs
    inline constexpr const char* lfoAmpWave    = "lfoAmp_wave";
    inline constexpr const char* lfoAmpDepth   = "lfoAmp_depth";
    inline constexpr const char* lfoAmpRate    = "lfoAmp_rate";
    inline constexpr const char* lfoPitchWave  = "lfoPitch_wave";
    inline constexpr const char* lfoPitchDepth = "lfoPitch_depth";
    inline constexpr const char* lfoPitchRate  = "lfoPitch_rate";
    // Filters
    inline constexpr const char* lpEnabled   = "lp_enabled";
    inline constexpr const char* lpCutoff    = "lp_cutoff";
    inline constexpr const char* lpResonance = "lp_resonance";
    inline constexpr const char* lpSlope     = "lp_slope";
    inline constexpr const char* hpEnabled   = "hp_enabled";
    inline constexpr const char* hpCutoff    = "hp_cutoff";
    inline constexpr const char* hpResonance = "hp_resonance";
    inline constexpr const char* hpSlope     = "hp_slope";
    // Voicing and output
    inline constexpr const char* mono      = "mono";
    inline constexpr const char* glide     = "glide";
    inline constexpr const char* masterVol = "master_vol";
}

namespace Params
{
    constexpr int numOscillators = 3;

    // Version of the saved state layout. Bump it when a saved value needs converting,
    // and add the conversion to AdelieAudioProcessor::migrateState.
    // 1 = Adelie 1.0.0 (no version attribute), 2 = per-voice filter with resonance/slope,
    // 3 = oscillator extras (octave, fine, pulse width, pan, phase, sync/FM/ring).
    constexpr int currentStateVersion = 3;
    inline constexpr const char* stateVersionProperty = "stateVersion";

    juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
}

// Pointers to every parameter's value, looked up once at construction,
// so the audio thread never builds strings or searches by ID.
struct ParameterRefs
{
    explicit ParameterRefs (juce::AudioProcessorValueTreeState& state);

    using Value = std::atomic<float>*;
    struct Osc    { Value enabled, wave, volume, pitch, detune, voices, spread,
                    octave, fine, pulseWidth, pan, phase,
                    sync = nullptr, fm = nullptr, ring = nullptr; }; // sync/fm/ring: osc 2 and 3 only
    struct Filter { Value enabled, cutoff, resonance, slope; };

    Value attack, decay, sustain, release;
    Osc   osc[Params::numOscillators];
    Value lfoAmpWave, lfoAmpDepth, lfoAmpRate;
    Value lfoPitchWave, lfoPitchDepth, lfoPitchRate;
    Filter lowPass, highPass;
    Value mono, glide, masterVol;
};
