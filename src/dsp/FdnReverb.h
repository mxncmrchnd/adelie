#pragma once
#include <juce_dsp/juce_dsp.h>
#include <array>
#include <vector>

// Algorithmic stereo reverb, replacing JUCE's (Freeverb), whose parallel combs ring metallically.
//  1. Diffuser: 4 stages, each 8 delays of random lengths, random polarity flips and a Hadamard mix.
//     It turns the input into a dense smear of early reflections.
//  2. Feedback delay network: 8 delay lines mixed by a Householder matrix, each with a damping
//     low-pass and a gain set by the decay time. The delay times wander slowly (a fraction of a ms),
//     which keeps the tail from settling into fixed resonances.
//  3. Stereo out from the even / odd lines (plus some of the diffuser output), width as mid/side.
class FdnReverb {
    public:
        static constexpr int numLines = 8, numDiffusers = 4;

        void prepare (double sampleRate);
        void reset();
        // size 0..1: decay time 0.3 s to 8 s; damping 0..1: loop low-pass 16 kHz to 1.5 kHz;
        // width 0..1 (0 = mono tail); mix 0..1 (dry 1 - mix)
        void setParameters (float size, float damping, float width, float mix);
        void process (juce::dsp::AudioBlock<float>& block);

    private:
        using Frame = std::array<float, numLines>;

        // Circular buffer; read (d) = the sample pushed d samples ago (read before push)
        struct DelayBuffer {
            std::vector<float> data;
            int mask = 0, writePos = 0;
            void setMaxDelay (int samples);
            void clear();
            void push (float x) { data[(size_t) writePos] = x; writePos = (writePos + 1) & mask; }
            float read (int delay) const { return data[(size_t) ((writePos - delay) & mask)]; }
            float readFractional (float delay) const {
                const int   whole = (int) delay;
                const float frac  = delay - (float) whole;
                const float a = read (whole), b = read (whole + 1);
                return a + frac * (b - a);
            }
        };
        struct DiffuserStage {
            DelayBuffer lines[numLines];
            int  delays[numLines] = {};
            bool flip[numLines]   = {};
        };

        static void hadamard (Frame& x);    // in place, energy-preserving
        static void householder (Frame& x); // in place, energy-preserving

        double sampleRate = 44100.0;
        DiffuserStage diffusers[numDiffusers];
        DelayBuffer   loop[numLines];
        float loopDelay[numLines] = {};   // centre delay, samples
        float loopGain[numLines]  = {};   // per pass, from the decay time
        float dampState[numLines] = {};
        float dampCoeff = 0.0f;
        float modDepth  = 0.0f;           // samples
        float modCos[numLines] = {}, modSin[numLines] = {};     // rotation per sample
        float modX[numLines]   = {}, modY[numLines]   = {};     // LFO phasors
        float inputLowState[2] = {};      // input high-pass (removes rumble from the tail)
        float inputLowCoeff = 0.0f;
        juce::SmoothedValue<float> mixSmoothed, widthSmoothed;
};
