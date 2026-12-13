#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include <optional>

// Arp modes, in the order of the arp_mode choice list (append only)
namespace ArpMode
{
    enum { up, down, upDown, random, asPlayed };
}

struct ArpSettings {
    bool  enabled = false;
    int   mode    = ArpMode::up;
    int   octaves = 1;
    int   rate    = 4;    // index in Arpeggiator::rateInBeats
    float gate    = 0.5f; // fraction of a step; 100 % = tied to the next note (legato)
    bool  latch   = false;
    double bpm    = 120.0;
    std::optional<double> ppq; // host position in beats, only while the transport plays
};

// MIDI stage before the synth. While on, it takes the note-ons / note-offs and the sustain pedal,
// and plays the held notes one at a time on a rhythmic grid. Other messages pass through.
// - Transport playing: steps fall on the host grid (the first note waits for the next step).
// - Otherwise: its own clock at the last known tempo, starting on the first key pressed.
// - Latch: released keys keep playing; a key pressed after all were released starts a new chord.
// - Sustain pedal: released keys stay in the pattern until the pedal goes up.
// Switching the arp on or off sends all-notes-off, so no note is left hanging.
class Arpeggiator {
    public:
        // Step length in beats for each arp_rate choice: 1/4, 1/4T, 1/8, 1/8T, 1/16, 1/16T, 1/32
        static double rateInBeats (int index);

        void prepare (double sampleRate);
        void reset();
        void process (juce::MidiBuffer& midi, int numSamples, const ArpSettings& settings);

    private:
        struct HeldNote { int note; juce::uint8 velocity; };

        void advance (int from, int to);        // plays the steps and gate ends in [from, to)
        void playStep (double time);
        void endCurrentNote (int sample);
        void keyDown (int note, juce::uint8 velocity, int sample);
        void keyUp (int note);
        void prune();                            // drops released keys that latch and sustain no longer hold
        int  pickNote (juce::uint8& velocity);   // next note of the pattern, -1 if none

        double sampleRate  = 44100.0;
        double stepSamples = 5512.5;
        bool   synced      = false;
        bool   idle        = true;   // free clock stopped (empty pattern)
        bool   wasEnabled  = false;
        bool   latch       = false;
        bool   sustain     = false;
        int    mode        = ArpMode::up;
        int    octaves     = 1;
        float  gate        = 0.5f;

        std::vector<HeldNote> pattern;   // in the order played
        std::vector<HeldNote> sorted;    // scratch
        std::vector<HeldNote> sequence;  // scratch: the pattern over the octaves
        std::array<bool, 128> isDown {};
        int    stepCounter = 0;
        int    currentNote = -1;         // arp note sounding, -1 if none
        double nextStep    = 0.0;        // samples from the start of the block
        double noteEnd     = -1.0;       // samples from the start of the block, -1 = none (or tied)
        juce::int64 nextStepIndex = 0;   // synced: step number on the host grid
        juce::int64 lastStepIndex = std::numeric_limits<juce::int64>::min(); // none yet
        juce::MidiBuffer output;
        juce::Random random;
};
