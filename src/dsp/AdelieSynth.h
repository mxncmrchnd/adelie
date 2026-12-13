#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include <vector>
#include "SynthVoice.h"

namespace StealPolicy  { enum { oldest = 0, quietest = 1, lowest = 2 }; }  // voice_steal choices
namespace NotePriority { enum { last = 0, low = 1, high = 2 }; }           // mono_priority choices
namespace GlideMode    { enum { legato = 0, always = 1 }; }                // glide_mode choices

// Voice settings, set by the processor once per block
struct VoiceSettings
{
    bool mono         = false;
    int  polyphony    = 16;
    int  stealPolicy  = StealPolicy::oldest;
    int  notePriority = NotePriority::last;
    bool monoRetrigger = false; // false = legato
    int  glideMode    = GlideMode::legato;
};

// juce::Synthesiser with Adelie's voice management:
// - poly: a polyphony limit and a choice of which voice to steal when all are busy
// - mono: one voice driven by a note stack, with last / low / high priority, legato or retrigger
// - glide: between overlapping notes (mono legato), or from the last note on every note ("always")
// All voices must be SynthVoice.
class AdelieSynth : public juce::Synthesiser {
    public:
        AdelieSynth();
        void setVoiceSettings (const VoiceSettings& newSettings);

        void noteOn  (int midiChannel, int midiNoteNumber, float velocity) override;
        void noteOff (int midiChannel, int midiNoteNumber, float velocity, bool allowTailOff) override;
        void allNotesOff (int midiChannel, bool allowTailOff) override;
        void handleSustainPedal (int midiChannel, bool isDown) override;

    protected:
        juce::SynthesiserVoice* findFreeVoice (juce::SynthesiserSound* soundToPlay, int midiChannel,
                                               int midiNoteNumber, bool stealIfNoneAvailable) const override;
        juce::SynthesiserVoice* findVoiceToSteal (juce::SynthesiserSound* soundToPlay, int midiChannel,
                                                  int midiNoteNumber) const override;

    private:
        struct HeldNote { int note; float velocity; bool releasedUnderPedal; };

        void  updateMonoVoice (int midiChannel, int pressedNote); // play the note chosen by the priority
        const HeldNote* chooseMonoNote() const;
        float glideStartFor() const; // where a new note glides from, -1 for none
        SynthVoice* monoVoice() const;

        VoiceSettings settings;
        std::vector<HeldNote> heldNotes; // mono note stack, oldest first (capacity reserved: no allocation)
        bool  monoPlaying = false;       // a mono note is held (or sustained by the pedal)
        int   monoNote    = -1;          // note the mono voice is playing
        bool  sustainDown = false;       // mono only: the pedal is handled here
        int   lastNote    = -1;          // last note started, for glide "always"
};
