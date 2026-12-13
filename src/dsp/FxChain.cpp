#include "FxChain.h"

// Biquad
void Biquad::setCoefficients (Type type, double sr, double freq, double q, double gainDb) {
    freq = juce::jlimit (10.0, sr * 0.45, freq);
    const double A     = std::pow (10.0, gainDb / 40.0);
    const double w0    = juce::MathConstants<double>::twoPi * freq / sr;
    const double cosw  = std::cos (w0);
    const double alpha = std::sin (w0) / (2.0 * q);
    const double sqA2a = 2.0 * std::sqrt (A) * alpha;
    double nb0, nb1, nb2, na0, na1, na2;
    switch (type) {
        case Type::lowShelf:
            nb0 = A * ((A + 1.0) - (A - 1.0) * cosw + sqA2a);
            nb1 = 2.0 * A * ((A - 1.0) - (A + 1.0) * cosw);
            nb2 = A * ((A + 1.0) - (A - 1.0) * cosw - sqA2a);
            na0 = (A + 1.0) + (A - 1.0) * cosw + sqA2a;
            na1 = -2.0 * ((A - 1.0) + (A + 1.0) * cosw);
            na2 = (A + 1.0) + (A - 1.0) * cosw - sqA2a;
            break;
        case Type::highShelf:
            nb0 = A * ((A + 1.0) + (A - 1.0) * cosw + sqA2a);
            nb1 = -2.0 * A * ((A - 1.0) + (A + 1.0) * cosw);
            nb2 = A * ((A + 1.0) + (A - 1.0) * cosw - sqA2a);
            na0 = (A + 1.0) - (A - 1.0) * cosw + sqA2a;
            na1 = 2.0 * ((A - 1.0) - (A + 1.0) * cosw);
            na2 = (A + 1.0) - (A - 1.0) * cosw - sqA2a;
            break;
        default: // peak
            nb0 = 1.0 + alpha * A;
            nb1 = -2.0 * cosw;
            nb2 = 1.0 - alpha * A;
            na0 = 1.0 + alpha / A;
            na1 = -2.0 * cosw;
            na2 = 1.0 - alpha / A;
            break;
    }
    b0 = nb0 / na0;  b1 = nb1 / na0;  b2 = nb2 / na0;
    a1 = na1 / na0;  a2 = na2 / na0;
}

// FxChain
void FxChain::prepare (double newSampleRate, int maxBlockSize, int numChannels) {
    sampleRate = newSampleRate;
    maxBlock   = juce::jmax (1, maxBlockSize);
    channels   = juce::jlimit (1, 2, numChannels);
    wet.setSize (channels, maxBlock);
    const juce::dsp::ProcessSpec spec { newSampleRate, (juce::uint32) maxBlock, (juce::uint32) channels };
    chorusFx.prepare (spec);
    phaserFx.prepare (spec);
    reverbFx.prepare (spec);
    compFx.prepare (spec);
    // the delay always runs two lines (ping-pong), even on a mono output
    delayLine.setMaximumDelayInSamples ((int) (Delay::maxSeconds * newSampleRate) + 4);
    delayLine.prepare ({ newSampleRate, (juce::uint32) maxBlock, 2 });
    delayDampCoeff = (float) std::exp (-juce::MathConstants<double>::twoPi * 6000.0 / newSampleRate);
    for (auto& e : enable) {
        e.reset (newSampleRate, 0.02);
        e.setCurrentAndTargetValue (0.0f);
    }
    for (auto* s : { &distGain, &distMixSmoothed, &delayMixSmoothed, &compMakeup })
        s->reset (newSampleRate, 0.02);
    delaySamples.reset (newSampleRate, 0.1); // time changes glide over 100 ms
    for (auto& active : wasActive)
        active = false; // each effect resets its state when it first runs
    eqLowDb = eqMidDb = eqHighDb = 1000.0f; // force a coefficient update
}

void FxChain::reset() {
    for (auto& active : wasActive)
        active = false;
}

void FxChain::updateSettings (const FxParams& p) {
    const bool on[numEffects] = { p.distOn, p.chorusOn, p.phaserOn, p.delayOn, p.reverbOn, p.eqOn, p.compOn };
    for (int e = 0; e < numEffects; ++e)
        enable[e].setTargetValue (on[e] ? 1.0f : 0.0f);
    const auto sr = sampleRate;

    // Distortion: drive 0..36 dB, tone = low-pass from 800 Hz to 20 kHz
    distGain.setTargetValue (juce::Decibels::decibelsToGain (p.distDrive * 36.0f));
    distMixSmoothed.setTargetValue (p.distMix);
    const double toneHz = juce::jmin (800.0 * std::pow (25.0, (double) p.distTone), sr * 0.45);
    distToneCoeff = (float) std::exp (-juce::MathConstants<double>::twoPi * toneHz / sr);

    chorusFx.setRate (p.chorusRate);
    chorusFx.setDepth (p.chorusDepth);
    chorusFx.setCentreDelay (7.0f);
    chorusFx.setFeedback (0.0f);
    chorusFx.setMix (p.chorusMix);

    phaserFx.setRate (p.phaserRate);
    phaserFx.setDepth (p.phaserDepth);
    phaserFx.setCentreFrequency (1000.0f);
    phaserFx.setFeedback (p.phaserFeedback);
    phaserFx.setMix (p.phaserMix);

    // Delay: synced (note value at the host tempo) or free (ms)
    const double seconds = p.delaySync ? Delay::rateInBeats (p.delayRate) * 60.0 / juce::jmax (20.0, p.bpm)
                                       : p.delayTimeMs / 1000.0;
    const double maxDelay = Delay::maxSeconds * sr;
    delaySamples.setTargetValue ((float) juce::jlimit (1.0, maxDelay, seconds * sr));
    delayFeedback = p.delayFeedback;
    delayPingPong = p.delayPingPong;
    delayMixSmoothed.setTargetValue (p.delayMix);

    // Reverb: JUCE scales dry by 2 and wet by 3 internally
    juce::dsp::Reverb::Parameters rp;
    rp.roomSize   = p.reverbSize;
    rp.damping    = p.reverbDamping;
    rp.width      = p.reverbWidth;
    rp.dryLevel   = (1.0f - p.reverbMix) * 0.5f;
    rp.wetLevel   = p.reverbMix * 0.4f;
    rp.freezeMode = 0.0f;
    reverbFx.setParameters (rp);

    // EQ: low shelf at 200 Hz, peak (Q 0.9), high shelf at 5 kHz. Coefficients only when a value changes.
    if (p.eqLowDb != eqLowDb) {
        eqLowDb = p.eqLowDb;
        eqLow.setCoefficients (Biquad::Type::lowShelf, sr, 200.0, 0.707, eqLowDb);
    }
    if (p.eqMidDb != eqMidDb || p.eqMidFreq != eqMidFreq) {
        eqMidDb = p.eqMidDb;
        eqMidFreq = p.eqMidFreq;
        eqMid.setCoefficients (Biquad::Type::peak, sr, eqMidFreq, 0.9, eqMidDb);
    }
    if (p.eqHighDb != eqHighDb) {
        eqHighDb = p.eqHighDb;
        eqHigh.setCoefficients (Biquad::Type::highShelf, sr, 5000.0, 0.707, eqHighDb);
    }

    compFx.setThreshold (p.compThresholdDb);
    compFx.setRatio (juce::jmax (1.0f, p.compRatio));
    compFx.setAttack (p.compAttackMs);
    compFx.setRelease (p.compReleaseMs);
    compMakeup.setTargetValue (juce::Decibels::decibelsToGain (p.compMakeupDb));
}

void FxChain::process (juce::AudioBuffer<float>& buffer, const FxParams& params) {
    updateSettings (params);
    const int total = buffer.getNumSamples();
    for (int start = 0; start < total; start += maxBlock)
        processChunk (buffer, start, juce::jmin (maxBlock, total - start), params);
}

void FxChain::processChunk (juce::AudioBuffer<float>& buffer, int start, int numSamples, const FxParams&) {
    const int numCh = juce::jmin (channels, buffer.getNumChannels());
    auto block = juce::dsp::AudioBlock<float> (buffer).getSubsetChannelBlock (0, (size_t) numCh)
                                                      .getSubBlock ((size_t) start, (size_t) numSamples);
    for (int e = 0; e < numEffects; ++e) {
        auto& amount = enable[e];
        if (!amount.isSmoothing() && amount.getTargetValue() == 0.0f) {
            wasActive[e] = false; // off: skipped
            continue;
        }
        if (!wasActive[e]) {
            wasActive[e] = true;
            switch (e) { // switched on: start from a clean state
                case dist:   distToneState[0] = distToneState[1] = 0.0f;
                             distGain.setCurrentAndTargetValue (distGain.getTargetValue());
                             distMixSmoothed.setCurrentAndTargetValue (distMixSmoothed.getTargetValue()); break;
                case chorus: chorusFx.reset(); break;
                case phaser: phaserFx.reset(); break;
                case delay:  delayLine.reset();
                             delayDampState[0] = delayDampState[1] = 0.0f;
                             delaySamples.setCurrentAndTargetValue (delaySamples.getTargetValue());
                             delayMixSmoothed.setCurrentAndTargetValue (delayMixSmoothed.getTargetValue()); break;
                case reverb: reverbFx.reset(); break;
                case eq:     eqLow.reset(); eqMid.reset(); eqHigh.reset(); break;
                default:     compFx.reset();
                             compMakeup.setCurrentAndTargetValue (compMakeup.getTargetValue()); break;
            }
        }
        if (!amount.isSmoothing()) { // fully on
            runEffect (e, block, numSamples);
            continue;
        }
        // Switching on or off: process a copy, then crossfade from the dry signal
        auto wetBlock = juce::dsp::AudioBlock<float> (wet).getSubsetChannelBlock (0, (size_t) numCh)
                                                          .getSubBlock (0, (size_t) numSamples);
        wetBlock.copyFrom (block);
        runEffect (e, wetBlock, numSamples);
        for (int s = 0; s < numSamples; ++s) {
            const float a = amount.getNextValue();
            for (int ch = 0; ch < numCh; ++ch) {
                const float dry = block.getSample (ch, s);
                block.setSample (ch, s, dry + a * (wetBlock.getSample (ch, s) - dry));
            }
        }
    }
}

void FxChain::runEffect (int effect, juce::dsp::AudioBlock<float>& block, int numSamples) {
    juce::dsp::ProcessContextReplacing<float> context (block);
    switch (effect) {
        case dist:   processDistortion (block); break;
        case chorus: chorusFx.process (context); break;
        case phaser: phaserFx.process (context); break;
        case delay:  processDelay (block); break;
        case reverb: reverbFx.process (context); break;
        case eq:     processEq (block); break;
        default: {
            compFx.process (context);
            for (int s = 0; s < numSamples; ++s) {
                const float gain = compMakeup.getNextValue();
                for (size_t ch = 0; ch < block.getNumChannels(); ++ch)
                    block.setSample ((int) ch, s, block.getSample ((int) ch, s) * gain);
            }
            break;
        }
    }
}

// Soft clipping (tanh), level roughly kept by 1/sqrt(gain), then a one-pole tone low-pass
void FxChain::processDistortion (juce::dsp::AudioBlock<float>& block) {
    const int numCh = (int) block.getNumChannels();
    for (int s = 0; s < (int) block.getNumSamples(); ++s) {
        const float gain = distGain.getNextValue();
        const float mix  = distMixSmoothed.getNextValue();
        const float compensation = 1.0f / std::sqrt (gain);
        for (int ch = 0; ch < numCh; ++ch) {
            const float dry = block.getSample (ch, s);
            const float shaped = std::tanh (gain * dry) * compensation;
            auto& state = distToneState[ch];
            state = shaped + distToneCoeff * (state - shaped);
            block.setSample (ch, s, dry + mix * (state - dry));
        }
    }
}

// Stereo delay with damped feedback (6 kHz low-pass). Ping-pong: the input enters the left line,
// and each line feeds the other, so echoes alternate left and right.
void FxChain::processDelay (juce::dsp::AudioBlock<float>& block) {
    const int numCh = (int) block.getNumChannels();
    const float maxDelay = (float) (Delay::maxSeconds * sampleRate);
    for (int s = 0; s < (int) block.getNumSamples(); ++s) {
        const float d   = juce::jlimit (1.0f, maxDelay, delaySamples.getNextValue());
        const float mix = delayMixSmoothed.getNextValue();
        const float inL = block.getSample (0, s);
        const float inR = numCh > 1 ? block.getSample (1, s) : inL;
        const float outL = delayLine.popSample (0, d);
        const float outR = delayLine.popSample (1, d);
        delayDampState[0] = outL + delayDampCoeff * (delayDampState[0] - outL);
        delayDampState[1] = outR + delayDampCoeff * (delayDampState[1] - outR);
        const float fbL = delayDampState[0] * delayFeedback;
        const float fbR = delayDampState[1] * delayFeedback;
        if (delayPingPong) {
            delayLine.pushSample (0, 0.5f * (inL + inR) + fbR);
            delayLine.pushSample (1, fbL);
        } else {
            delayLine.pushSample (0, inL + fbL);
            delayLine.pushSample (1, inR + fbR);
        }
        if (numCh > 1) {
            block.setSample (0, s, inL + mix * (outL - inL));
            block.setSample (1, s, inR + mix * (outR - inR));
        } else {
            block.setSample (0, s, inL + mix * (0.5f * (outL + outR) - inL));
        }
    }
}

void FxChain::processEq (juce::dsp::AudioBlock<float>& block) {
    const int numCh = (int) block.getNumChannels();
    for (int ch = 0; ch < numCh; ++ch) {
        auto* data = block.getChannelPointer ((size_t) ch);
        for (int s = 0; s < (int) block.getNumSamples(); ++s)
            data[s] = eqHigh.process (ch, eqMid.process (ch, eqLow.process (ch, data[s])));
    }
}
