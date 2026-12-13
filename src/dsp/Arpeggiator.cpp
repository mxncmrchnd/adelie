#include "dsp/Arpeggiator.h"

namespace
{
    constexpr int    midiChannel = 1;
    constexpr int    maxPatternNotes = 128;
    constexpr int    maxOctaves = 4;
    constexpr double tiedGate = 0.999; // gate at or above this: the note lasts until the next one starts
    constexpr double never = std::numeric_limits<double>::max();
}

double Arpeggiator::rateInBeats (int index) {
    static constexpr double beats[] = { 1.0, 2.0 / 3.0, 0.5, 1.0 / 3.0, 0.25, 1.0 / 6.0, 0.125 };
    return beats[juce::jlimit (0, (int) std::size (beats) - 1, index)];
}

void Arpeggiator::prepare (double newSampleRate) {
    sampleRate = newSampleRate;
    // reserved once, so the audio thread never allocates
    pattern.reserve (maxPatternNotes);
    sorted.reserve (maxPatternNotes);
    sequence.reserve (maxPatternNotes * maxOctaves);
    output.ensureSize (4096);
    reset();
}

void Arpeggiator::reset() {
    pattern.clear();
    isDown.fill (false);
    sustain       = false;
    idle          = true;
    currentNote   = -1;
    noteEnd       = -1.0;
    nextStep      = 0.0;
    stepCounter   = 0;
    lastStepIndex = std::numeric_limits<juce::int64>::min();
}

void Arpeggiator::process (juce::MidiBuffer& midi, int numSamples, const ArpSettings& settings) {
    if (settings.enabled != wasEnabled) {
        // Switched on or off: cut what sounds (notes played before, or the arp's last note)
        wasEnabled = settings.enabled;
        reset();
        output.clear();
        output.addEvent (juce::MidiMessage::allNotesOff (midiChannel), 0);
        if (!settings.enabled) {
            for (const auto metadata : midi)
                output.addEvent (metadata.getMessage(), metadata.samplePosition);
            midi.swapWith (output);
            return;
        }
    } else if (!settings.enabled) {
        return; // off: the MIDI goes to the synth unchanged
    } else {
        output.clear();
    }

    mode    = settings.mode;
    octaves = juce::jlimit (1, maxOctaves, settings.octaves);
    gate    = settings.gate;
    if (latch && !settings.latch) {
        latch = false;
        prune(); // released keys stop
    }
    latch = settings.latch;

    // Clock
    const double bpm = juce::jmax (20.0, settings.bpm);
    const double stepBeats = rateInBeats (settings.rate);
    const double beatsPerSample = bpm / 60.0 / sampleRate;
    stepSamples = stepBeats / beatsPerSample;
    synced = settings.ppq.has_value();
    if (synced) {
        // next grid step at or after the block start (one already played at the end of the last block is skipped)
        auto index = (juce::int64) std::ceil (*settings.ppq / stepBeats - 1.0e-6);
        if (index == lastStepIndex)
            ++index;
        nextStepIndex = index;
        nextStep = juce::jmax (0.0, ((double) index * stepBeats - *settings.ppq) / beatsPerSample);
        idle = false; // if the transport stops, the free clock carries on from the grid
    }

    int position = 0;
    for (const auto metadata : midi) {
        const int time = juce::jlimit (0, juce::jmax (0, numSamples - 1), metadata.samplePosition);
        advance (position, time);
        position = time;
        const auto message = metadata.getMessage();
        if (message.isNoteOn())
            keyDown (message.getNoteNumber(), message.getVelocity(), time);
        else if (message.isNoteOff())
            keyUp (message.getNoteNumber());
        else if (message.isSustainPedalOn())
            sustain = true;
        else if (message.isSustainPedalOff()) {
            sustain = false;
            prune();
        } else if (message.isAllNotesOff() || message.isAllSoundOff()) {
            endCurrentNote (time);
            pattern.clear();
            isDown.fill (false);
            output.addEvent (message, time);
        } else {
            output.addEvent (message, time); // pitch bend, mod wheel, aftertouch...
        }
    }
    advance (position, numSamples);

    // times are kept relative to the start of the next block
    nextStep -= numSamples;
    if (noteEnd >= 0.0)
        noteEnd = juce::jmax (0.0, noteEnd - numSamples);
    midi.swapWith (output);
}

void Arpeggiator::advance (int from, int to) {
    while (true) {
        const double endTime  = noteEnd >= 0.0 ? noteEnd : never;
        const double stepTime = (synced || !idle) ? nextStep : never;
        const double time = juce::jmin (endTime, stepTime);
        if (time >= (double) to)
            return;
        if (endTime <= stepTime) // a gate ending on a step ends before the next note starts
            endCurrentNote (juce::jmax (from, (int) time)); // time < to
        else
            playStep (juce::jmax ((double) from, stepTime));
    }
}

void Arpeggiator::playStep (double time) {
    const int sample = (int) time;
    if (synced)
        lastStepIndex = nextStepIndex++;
    nextStep += stepSamples;

    juce::uint8 velocity = 0;
    const int note = pickNote (velocity);
    if (note < 0) {
        endCurrentNote (sample); // pattern empty: a tied note stops here
        if (!synced)
            idle = true;
        return;
    }
    // A tied previous note ends after the new one starts (so mono legato glides),
    // unless it is the same note, which has to stop first.
    const int previous = currentNote;
    if (previous == note)
        endCurrentNote (sample);
    output.addEvent (juce::MidiMessage::noteOn (midiChannel, note, velocity), sample);
    if (previous >= 0 && previous != note)
        output.addEvent (juce::MidiMessage::noteOff (midiChannel, previous), sample);
    currentNote = note;
    noteEnd = gate >= tiedGate ? -1.0 : time + juce::jmax (1.0, (double) gate * stepSamples);
}

void Arpeggiator::endCurrentNote (int sample) {
    if (currentNote >= 0)
        output.addEvent (juce::MidiMessage::noteOff (midiChannel, currentNote), sample);
    currentNote = -1;
    noteEnd = -1.0;
}

void Arpeggiator::keyDown (int note, juce::uint8 velocity, int sample) {
    // with latch, a key pressed after every key was released starts a new chord
    const bool anyDown = std::find (isDown.begin(), isDown.end(), true) != isDown.end();
    if (latch && !anyDown)
        pattern.clear();
    isDown[(size_t) note] = true;
    for (auto& held : pattern) {
        if (held.note == note) {
            held.velocity = velocity;
            return;
        }
    }
    if ((int) pattern.size() >= maxPatternNotes)
        return;
    const bool wasEmpty = pattern.empty();
    pattern.push_back ({ note, velocity });
    if (wasEmpty) {
        stepCounter = 0;
        if (!synced) { // free clock: the first note plays right away
            nextStep = (double) sample;
            idle = false;
        }
    }
}

void Arpeggiator::keyUp (int note) {
    if (!isDown[(size_t) note])
        return;
    isDown[(size_t) note] = false;
    prune();
}

void Arpeggiator::prune() {
    if (latch || sustain)
        return;
    pattern.erase (std::remove_if (pattern.begin(), pattern.end(),
                                   [this] (const HeldNote& held) { return !isDown[(size_t) held.note]; }),
                   pattern.end());
}

int Arpeggiator::pickNote (juce::uint8& velocity) {
    if (pattern.empty())
        return -1;
    // The pattern over the octaves: by pitch, or in the order played
    sorted.assign (pattern.begin(), pattern.end());
    if (mode != ArpMode::asPlayed)
        std::sort (sorted.begin(), sorted.end(), [] (const HeldNote& a, const HeldNote& b) { return a.note < b.note; });
    sequence.clear();
    for (int octave = 0; octave < octaves; ++octave)
        for (const auto& held : sorted)
            if (held.note + 12 * octave <= 127)
                sequence.push_back ({ held.note + 12 * octave, held.velocity });
    if (mode == ArpMode::down)
        std::reverse (sequence.begin(), sequence.end());

    const int length = (int) sequence.size();
    int index = 0;
    switch (mode) {
        case ArpMode::upDown: {
            // up then down, without repeating the top and bottom notes
            const int period = juce::jmax (1, 2 * length - 2);
            const int position = stepCounter % period;
            index = position < length ? position : period - position;
            break;
        }
        case ArpMode::random:
            index = random.nextInt (length);
            break;
        default:
            index = stepCounter % length;
            break;
    }
    stepCounter = (stepCounter + 1) % (1 << 20);
    velocity = sequence[(size_t) index].velocity;
    return sequence[(size_t) index].note;
}
