#include "AdelieSynth.h"
#include <algorithm>

AdelieSynth::AdelieSynth() {
    heldNotes.reserve (128); // one entry per MIDI note at most
}

void AdelieSynth::setVoiceSettings (const VoiceSettings& newSettings) {
    const juce::ScopedLock sl (lock);
    const bool modeChanged = newSettings.mono != settings.mono;
    settings = newSettings;
    settings.polyphony = juce::jlimit (1, juce::jmax (1, getNumVoices()), settings.polyphony);
    if (modeChanged)
        allNotesOff (0, true); // the new mode starts clean: no stuck notes
    // Voices beyond the limit take no new notes; those still sounding finish normally
    const int limit = settings.mono ? 1 : settings.polyphony;
    for (int i = 0; i < voices.size(); ++i)
        if (auto* voice = dynamic_cast<SynthVoice*> (voices[i]))
            voice->setEnabled (i < limit);
}

float AdelieSynth::glideStartFor() const {
    return (settings.glideMode == GlideMode::always && lastNote >= 0) ? (float) lastNote : -1.0f;
}

SynthVoice* AdelieSynth::monoVoice() const {
    return voices.isEmpty() ? nullptr : dynamic_cast<SynthVoice*> (voices[0]);
}

void AdelieSynth::noteOn (int midiChannel, int midiNoteNumber, float velocity) {
    const juce::ScopedLock sl (lock);
    if (settings.mono) {
        heldNotes.erase (std::remove_if (heldNotes.begin(), heldNotes.end(),
                                         [midiNoteNumber] (const HeldNote& h) { return h.note == midiNoteNumber; }),
                         heldNotes.end());
        if (heldNotes.size() < heldNotes.capacity())
            heldNotes.push_back ({ midiNoteNumber, velocity, false });
        updateMonoVoice (midiChannel, midiNoteNumber);
    } else {
        auto sound = sounds.getFirst();
        if (sound == nullptr)
            return;
        // A note still ringing on the same key (sustain pedal) is released first, as in juce::Synthesiser
        for (auto* voice : voices)
            if (voice->getCurrentlyPlayingNote() == midiNoteNumber && voice->isPlayingChannel (midiChannel))
                stopVoice (voice, 1.0f, true);
        if (auto* voice = dynamic_cast<SynthVoice*> (findFreeVoice (sound.get(), midiChannel, midiNoteNumber,
                                                                    isNoteStealingEnabled()))) {
            voice->setGlideStart (glideStartFor());
            startVoice (voice, sound.get(), midiChannel, midiNoteNumber, velocity);
        }
    }
    lastNote = midiNoteNumber;
}

void AdelieSynth::noteOff (int midiChannel, int midiNoteNumber, float velocity, bool allowTailOff) {
    if (!settings.mono) {
        juce::Synthesiser::noteOff (midiChannel, midiNoteNumber, velocity, allowTailOff);
        return;
    }
    const juce::ScopedLock sl (lock);
    for (auto it = heldNotes.begin(); it != heldNotes.end(); ++it) {
        if (it->note != midiNoteNumber)
            continue;
        if (sustainDown)
            it->releasedUnderPedal = true; // keeps sounding until the pedal is released
        else
            heldNotes.erase (it);
        updateMonoVoice (midiChannel, -1);
        return;
    }
}

void AdelieSynth::allNotesOff (int midiChannel, bool allowTailOff) {
    const juce::ScopedLock sl (lock);
    heldNotes.clear();
    monoPlaying = false;
    monoNote    = -1;
    sustainDown = false;
    juce::Synthesiser::allNotesOff (midiChannel, allowTailOff);
}

void AdelieSynth::handleSustainPedal (int midiChannel, bool isDown) {
    if (!settings.mono) {
        juce::Synthesiser::handleSustainPedal (midiChannel, isDown);
        return;
    }
    const juce::ScopedLock sl (lock);
    sustainDown = isDown;
    if (isDown)
        return;
    heldNotes.erase (std::remove_if (heldNotes.begin(), heldNotes.end(),
                                     [] (const HeldNote& h) { return h.releasedUnderPedal; }),
                     heldNotes.end());
    updateMonoVoice (midiChannel, -1);
}

const AdelieSynth::HeldNote* AdelieSynth::chooseMonoNote() const {
    if (heldNotes.empty())
        return nullptr;
    const HeldNote* chosen = &heldNotes.back(); // last pressed
    if (settings.notePriority == NotePriority::last)
        return chosen;
    for (const auto& held : heldNotes) {
        const bool better = settings.notePriority == NotePriority::low ? held.note < chosen->note
                                                                       : held.note > chosen->note;
        if (better)
            chosen = &held;
    }
    return chosen;
}

// Mono: plays the note chosen by the priority. pressedNote: the key just pressed, -1 after a release.
void AdelieSynth::updateMonoVoice (int midiChannel, int pressedNote) {
    auto* voice = monoVoice();
    auto sound = sounds.getFirst();
    if (voice == nullptr || sound == nullptr)
        return;
    const HeldNote* chosen = chooseMonoNote();
    if (chosen == nullptr) {
        if (monoPlaying)
            stopVoice (voice, 0.0f, true);
        monoPlaying = false;
        monoNote    = -1;
        return;
    }
    if (monoPlaying && voice->isVoiceActive()) {
        // A key is already held: move the playing note (legato or retrigger)
        const bool otherNote = chosen->note != monoNote;
        const bool repressed = chosen->note == pressedNote; // same key struck again
        if (otherNote || (repressed && settings.monoRetrigger)) {
            voice->changeNote (chosen->note, chosen->velocity, settings.monoRetrigger);
            monoNote = chosen->note;
        }
        return;
    }
    // First key (the voice may still be in its release tail: it restarts with a declick)
    voice->setGlideStart (glideStartFor());
    startVoice (voice, sound.get(), midiChannel, chosen->note, chosen->velocity);
    monoPlaying = true;
    monoNote    = chosen->note;
}

juce::SynthesiserVoice* AdelieSynth::findFreeVoice (juce::SynthesiserSound* soundToPlay, int midiChannel,
                                                    int midiNoteNumber, bool stealIfNoneAvailable) const {
    for (auto* voice : voices)
        if (!voice->isVoiceActive() && voice->canPlaySound (soundToPlay)) // disabled voices can't play
            return voice;
    return stealIfNoneAvailable ? findVoiceToSteal (soundToPlay, midiChannel, midiNoteNumber) : nullptr;
}

// All enabled voices are busy. Released voices (in their tail) go first, then the policy decides.
juce::SynthesiserVoice* AdelieSynth::findVoiceToSteal (juce::SynthesiserSound* soundToPlay, int, int) const {
    juce::SynthesiserVoice* best = nullptr;
    bool bestReleased = false;
    auto level = [] (juce::SynthesiserVoice* v) {
        auto* synthVoice = dynamic_cast<SynthVoice*> (v);
        return synthVoice != nullptr ? synthVoice->getCurrentLevel() : 0.0f;
    };
    for (auto* voice : voices) {
        if (!voice->canPlaySound (soundToPlay))
            continue;
        const bool released = voice->isPlayingButReleased();
        bool better = false;
        if (best == nullptr || released != bestReleased) {
            better = best == nullptr || released;
        } else {
            switch (settings.stealPolicy) {
                case StealPolicy::quietest: better = level (voice) < level (best); break;
                case StealPolicy::lowest:   better = voice->getCurrentlyPlayingNote() < best->getCurrentlyPlayingNote(); break;
                default:                    better = voice->wasStartedBefore (*best); break;
            }
        }
        if (better) {
            best = voice;
            bestReleased = released;
        }
    }
    return best;
}
