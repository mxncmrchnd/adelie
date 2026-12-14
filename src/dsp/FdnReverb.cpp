#include "FdnReverb.h"

namespace
{
    // Diffuser stage lengths (ms): each stage spreads its 8 delays over its length
    constexpr float diffuserMs[FdnReverb::numDiffusers] = { 5.0f, 9.0f, 17.0f, 31.0f };
    // Feedback lines (ms): spread out, no simple ratios between them
    constexpr float loopMs[FdnReverb::numLines] = { 37.1f, 41.3f, 46.7f, 52.9f, 59.3f, 64.1f, 71.9f, 79.7f };
    constexpr float modDepthMs   = 0.3f;
    constexpr float minDecay     = 0.3f, maxDecay = 8.0f;     // seconds (RT60)
    constexpr float maxDampHz    = 16000.0f, minDampHz = 1500.0f;
    constexpr float inputCutHz   = 100.0f;
    constexpr float earlyLevel   = 0.5f;  // diffuser output added to the tail
    constexpr float wetGain      = 0.6f;  // keeps the wet level near the dry one
}

void FdnReverb::DelayBuffer::setMaxDelay (int samples) {
    const int size = juce::nextPowerOfTwo (juce::jmax (4, samples + 2));
    data.assign ((size_t) size, 0.0f);
    mask = size - 1;
    writePos = 0;
}

void FdnReverb::DelayBuffer::clear() {
    std::fill (data.begin(), data.end(), 0.0f);
    writePos = 0;
}

void FdnReverb::prepare (double newSampleRate) {
    sampleRate = newSampleRate;
    const auto msToSamples = [this] (float ms) { return (float) (ms * 0.001 * sampleRate); };
    juce::Random random (0x41de11e); // fixed seed: the same reverb every time
    for (int s = 0; s < numDiffusers; ++s) {
        auto& stage = diffusers[s];
        const float length = msToSamples (diffuserMs[s]);
        for (int i = 0; i < numLines; ++i) {
            // one delay in each eighth of the stage length, at a random place in it
            stage.delays[i] = juce::jmax (1, (int) (length * ((float) i + random.nextFloat()) / (float) numLines));
            stage.flip[i] = random.nextBool();
            stage.lines[i].setMaxDelay (stage.delays[i]);
        }
    }
    modDepth = msToSamples (modDepthMs);
    for (int i = 0; i < numLines; ++i) {
        loopDelay[i] = msToSamples (loopMs[i]);
        loop[i].setMaxDelay ((int) (loopDelay[i] + modDepth) + 2);
        // LFOs from 0.3 to 0.9 Hz, starting at different phases
        const double rate  = 0.3 + 0.6 * (double) i / (double) (numLines - 1);
        const double step  = juce::MathConstants<double>::twoPi * rate / sampleRate;
        const double phase = juce::MathConstants<double>::twoPi * (double) i / (double) numLines;
        modCos[i] = (float) std::cos (step);
        modSin[i] = (float) std::sin (step);
        modX[i] = (float) std::cos (phase);
        modY[i] = (float) std::sin (phase);
    }
    inputLowCoeff = (float) std::exp (-juce::MathConstants<double>::twoPi * inputCutHz / sampleRate);
    mixSmoothed.reset (sampleRate, 0.05);
    widthSmoothed.reset (sampleRate, 0.05);
    setParameters (0.5f, 0.5f, 1.0f, 0.25f);
    reset();
}

void FdnReverb::reset() {
    for (auto& stage : diffusers)
        for (auto& line : stage.lines)
            line.clear();
    for (auto& line : loop)
        line.clear();
    std::fill (std::begin (dampState), std::end (dampState), 0.0f);
    inputLowState[0] = inputLowState[1] = 0.0f;
    mixSmoothed.setCurrentAndTargetValue (mixSmoothed.getTargetValue());
    widthSmoothed.setCurrentAndTargetValue (widthSmoothed.getTargetValue());
}

void FdnReverb::setParameters (float size, float damping, float width, float mix) {
    // decay: exponential over the knob; each line loses 60 dB over the decay time
    const float decaySeconds = minDecay * std::pow (maxDecay / minDecay, juce::jlimit (0.0f, 1.0f, size));
    for (int i = 0; i < numLines; ++i)
        loopGain[i] = std::pow (10.0f, -3.0f * loopDelay[i] / (decaySeconds * (float) sampleRate));
    const float dampHz = juce::jmin (maxDampHz * std::pow (minDampHz / maxDampHz, juce::jlimit (0.0f, 1.0f, damping)),
                                     (float) sampleRate * 0.45f);
    dampCoeff = (float) std::exp (-juce::MathConstants<double>::twoPi * dampHz / sampleRate);
    widthSmoothed.setTargetValue (juce::jlimit (0.0f, 1.0f, width));
    mixSmoothed.setTargetValue (juce::jlimit (0.0f, 1.0f, mix));
}

void FdnReverb::hadamard (Frame& x) {
    for (int h = 1; h < numLines; h *= 2)
        for (int i = 0; i < numLines; i += 2 * h)
            for (int j = i; j < i + h; ++j) {
                const float a = x[(size_t) j], b = x[(size_t) (j + h)];
                x[(size_t) j] = a + b;
                x[(size_t) (j + h)] = a - b;
            }
    const float scale = 1.0f / std::sqrt ((float) numLines);
    for (auto& v : x)
        v *= scale;
}

void FdnReverb::householder (Frame& x) {
    float sum = 0.0f;
    for (auto v : x)
        sum += v;
    const float offset = sum * (-2.0f / (float) numLines);
    for (auto& v : x)
        v += offset;
}

void FdnReverb::process (juce::dsp::AudioBlock<float>& block) {
    const int numCh = (int) block.getNumChannels();
    const int numSamples = (int) block.getNumSamples();
    for (int s = 0; s < numSamples; ++s) {
        const float dryL = block.getSample (0, s);
        const float dryR = numCh > 1 ? block.getSample (1, s) : dryL;
        // input high-pass
        float in[2] = { dryL, dryR };
        for (int ch = 0; ch < 2; ++ch) {
            inputLowState[ch] = in[ch] + inputLowCoeff * (inputLowState[ch] - in[ch]);
            in[ch] -= inputLowState[ch];
        }
        // spread over the 8 channels: left on the even ones, right on the odd ones
        Frame x;
        for (int i = 0; i < numLines; ++i)
            x[(size_t) i] = in[i & 1] * 0.5f;
        // diffuser
        for (auto& stage : diffusers) {
            Frame out;
            for (int i = 0; i < numLines; ++i) {
                const float delayed = stage.lines[i].read (stage.delays[i]);
                stage.lines[i].push (x[(size_t) i]);
                out[(size_t) i] = stage.flip[i] ? -delayed : delayed;
            }
            hadamard (out);
            x = out;
        }
        // feedback network
        Frame y;
        for (int i = 0; i < numLines; ++i) {
            // LFO phasor: rotate by one step
            const float nx = modX[i] * modCos[i] - modY[i] * modSin[i];
            modY[i] = modX[i] * modSin[i] + modY[i] * modCos[i];
            modX[i] = nx;
            const float delayed = loop[i].readFractional (loopDelay[i] + modDepth * modY[i]);
            dampState[i] = delayed + dampCoeff * (dampState[i] - delayed);
            y[(size_t) i] = dampState[i] * loopGain[i];
        }
        Frame feedback = y;
        householder (feedback);
        for (int i = 0; i < numLines; ++i)
            loop[i].push (feedback[(size_t) i] + x[(size_t) i]);
        // stereo out: even lines left, odd lines right
        float wetL = 0.0f, wetR = 0.0f;
        for (int i = 0; i < numLines; i += 2) {
            wetL += y[(size_t) i]     + earlyLevel * x[(size_t) i];
            wetR += y[(size_t) i + 1] + earlyLevel * x[(size_t) i + 1];
        }
        wetL *= 0.5f * wetGain;
        wetR *= 0.5f * wetGain;
        const float width = widthSmoothed.getNextValue();
        const float mid = 0.5f * (wetL + wetR), side = 0.5f * (wetL - wetR) * width;
        wetL = mid + side;
        wetR = mid - side;
        const float mix = mixSmoothed.getNextValue();
        if (numCh > 1) {
            block.setSample (0, s, dryL * (1.0f - mix) + wetL * mix);
            block.setSample (1, s, dryR * (1.0f - mix) + wetR * mix);
        } else {
            block.setSample (0, s, dryL * (1.0f - mix) + 0.5f * (wetL + wetR) * mix);
        }
    }
    // keep the LFO phasors on the unit circle (rounding drift)
    for (int i = 0; i < numLines; ++i) {
        const float length = std::sqrt (modX[i] * modX[i] + modY[i] * modY[i]);
        if (length > 0.0f) {
            modX[i] /= length;
            modY[i] /= length;
        }
    }
}
