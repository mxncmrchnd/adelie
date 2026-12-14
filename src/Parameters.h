#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "dsp/ModMatrix.h"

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
    // LFOs. LFO 1 and 2 keep the IDs of the former amp and pitch LFOs ("lfoAmp_wave", "lfoPitch_rate"...)
    inline constexpr const char* lfoWave   = "wave";
    inline constexpr const char* lfoDepth  = "depth";
    inline constexpr const char* lfoRate   = "rate";    // synced rate (choice)
    inline constexpr const char* lfoSync   = "sync";    // on = synced rate, off = free rate in Hz
    inline constexpr const char* lfoHz     = "hz";
    inline constexpr const char* lfoRetrig = "retrig";
    inline const char* lfoPrefix (int index) { return index == 0 ? "lfoAmp" : "lfoPitch"; } // index 0..1
    inline juce::String lfo (int index, const char* suffix)
    {
        return juce::String (lfoPrefix (index)) + "_" + suffix;
    }
    // Mod envelope
    inline constexpr const char* modEnvAttack  = "modenv_attack";
    inline constexpr const char* modEnvDecay   = "modenv_decay";
    inline constexpr const char* modEnvSustain = "modenv_sustain";
    inline constexpr const char* modEnvRelease = "modenv_release";
    // Modulation slots: "<source>_slot<n>_dest" / "_amount", e.g. "modenv_slot1_dest", "lfoAmp_slot2_amount"
    juce::String slotDest   (int slot); // slot 0..ModSlots::count-1
    juce::String slotAmount (int slot);
    // MIDI expression and key tracking
    inline constexpr const char* velocityToAmp = "vel_amp";
    inline constexpr const char* bendRange     = "bend_range";
    inline constexpr const char* lpKeytrack    = "lp_keytrack";
    inline constexpr const char* hpKeytrack    = "hp_keytrack";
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
    inline constexpr const char* polyphony     = "polyphony";
    inline constexpr const char* voiceSteal    = "voice_steal";    // choices: StealPolicy (AdelieSynth.h)
    inline constexpr const char* monoPriority  = "mono_priority";  // choices: NotePriority
    inline constexpr const char* monoRetrigger = "mono_retrigger"; // off = legato
    inline constexpr const char* glideMode     = "glide_mode";     // choices: GlideMode
    inline constexpr const char* masterVol = "master_vol";
    inline constexpr const char* outputClip = "output_clip"; // soft clipper after the master volume
    // Effects, in chain order
    inline constexpr const char* distOn         = "dist_on";
    inline constexpr const char* distDrive      = "dist_drive";
    inline constexpr const char* distTone       = "dist_tone";
    inline constexpr const char* distMix        = "dist_mix";
    inline constexpr const char* chorusOn       = "chorus_on";
    inline constexpr const char* chorusRate     = "chorus_rate";
    inline constexpr const char* chorusDepth    = "chorus_depth";
    inline constexpr const char* chorusMix      = "chorus_mix";
    inline constexpr const char* phaserOn       = "phaser_on";
    inline constexpr const char* phaserRate     = "phaser_rate";
    inline constexpr const char* phaserDepth    = "phaser_depth";
    inline constexpr const char* phaserFeedback = "phaser_feedback";
    inline constexpr const char* phaserMix      = "phaser_mix";
    inline constexpr const char* delayOn        = "delay_on";
    inline constexpr const char* delaySync      = "delay_sync";
    inline constexpr const char* delayRate      = "delay_rate";     // synced time (choice of note values)
    inline constexpr const char* delayTime      = "delay_time";     // free time in ms
    inline constexpr const char* delayFeedback  = "delay_feedback";
    inline constexpr const char* delayPingPong  = "delay_pingpong";
    inline constexpr const char* delayMix       = "delay_mix";
    inline constexpr const char* reverbOn       = "reverb_on";
    inline constexpr const char* reverbSize     = "reverb_size";
    inline constexpr const char* reverbDamping  = "reverb_damping";
    inline constexpr const char* reverbWidth    = "reverb_width";
    inline constexpr const char* reverbMix      = "reverb_mix";
    inline constexpr const char* eqOn           = "eq_on";
    inline constexpr const char* eqLow          = "eq_low";
    inline constexpr const char* eqMid          = "eq_mid";
    inline constexpr const char* eqMidFreq      = "eq_mid_freq";
    inline constexpr const char* eqHigh         = "eq_high";
    inline constexpr const char* compOn         = "comp_on";
    inline constexpr const char* compThreshold  = "comp_threshold";
    inline constexpr const char* compRatio      = "comp_ratio";
    inline constexpr const char* compAttack     = "comp_attack";
    inline constexpr const char* compRelease    = "comp_release";
    inline constexpr const char* compMakeup     = "comp_makeup";
    // Arpeggiator
    inline constexpr const char* arpOn      = "arp_on";
    inline constexpr const char* arpMode    = "arp_mode";    // choices: ArpMode (Arpeggiator.h)
    inline constexpr const char* arpOctaves = "arp_octaves";
    inline constexpr const char* arpRate    = "arp_rate";    // choices: Arpeggiator::rateInBeats
    inline constexpr const char* arpGate    = "arp_gate";    // fraction of a step, 100 % = tied
    inline constexpr const char* arpLatch   = "arp_latch";
    // Analog touches and quality
    inline constexpr const char* filterDrive  = "filter_drive";  // saturation before the filters, 0..1
    inline constexpr const char* drift        = "drift";         // random pitch / cutoff wander per voice, 0..1
    inline constexpr const char* oversampling = "oversampling";  // choices: Off, 2x, 4x
}

namespace Params
{
    constexpr int numOscillators = 3;

    // Version of the saved state layout. Bump it when a saved value needs converting,
    // and add the conversion to AdelieAudioProcessor::migrateState.
    // 1 = Adelie 1.0.0 (no version attribute), 2 = per-voice filter with resonance/slope,
    // 3 = oscillator extras (octave, fine, pulse width, pan, phase, sync/FM/ring),
    // 4 = modulation engine (LFO depths become slot amounts, lfoPitch_depth range 0..12 -> 0..1),
    // 5 = louder voices (voiceLevel 0.15 -> 0.5): projects get their master volume lowered to match.
    constexpr int currentStateVersion = 5;

    // Output level of one voice at full velocity, before the oscillator volumes and the master volume.
    // Was 0.15 before state version 5 (too quiet: about -18 dBFS in a DAW with the master at full).
    constexpr float voiceLevel    = 0.5f;
    constexpr float oldVoiceLevel = 0.15f;
    constexpr int numLfos = 2;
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
    struct Filter { Value enabled, cutoff, resonance, slope, keytrack; };
    struct Lfo    { Value wave, depth, rate, sync, hz, retrig; };
    struct Slot   { Value destination, amount; };

    Value attack, decay, sustain, release;
    Value modEnvAttack, modEnvDecay, modEnvSustain, modEnvRelease;
    Osc   osc[Params::numOscillators];
    Lfo   lfo[Params::numLfos];
    Slot  slot[ModSlots::count];
    Filter lowPass, highPass;
    Value velocityToAmp, bendRange;
    Value mono, glide, masterVol, outputClip;
    Value polyphony, voiceSteal, monoPriority, monoRetrigger, glideMode;
    struct Effects {
        Value distOn, distDrive, distTone, distMix;
        Value chorusOn, chorusRate, chorusDepth, chorusMix;
        Value phaserOn, phaserRate, phaserDepth, phaserFeedback, phaserMix;
        Value delayOn, delaySync, delayRate, delayTime, delayFeedback, delayPingPong, delayMix;
        Value reverbOn, reverbSize, reverbDamping, reverbWidth, reverbMix;
        Value eqOn, eqLow, eqMid, eqMidFreq, eqHigh;
        Value compOn, compThreshold, compRatio, compAttack, compRelease, compMakeup;
    } fx;
    struct Arp { Value on, mode, octaves, rate, gate, latch; } arp;
    Value filterDrive, drift, oversampling;
};
