#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_core/juce_core.h>

// Lock-free path for the oscilloscope: the audio thread writes the mono output,
// the UI reads it. Single writer, single reader. When the UI doesn't read (editor closed),
// the FIFO fills and new samples are dropped until it reads again.
class ScopeBuffer {
    public:
        static constexpr int capacity = 16384;

        // Audio thread: pushes the average of the channels
        void push (const juce::AudioBuffer<float>& buffer) {
            const int numChannels = buffer.getNumChannels();
            const int numSamples  = buffer.getNumSamples();
            if (numChannels == 0 || numSamples == 0)
                return;
            const auto scope = fifo.write (juce::jmin (numSamples, fifo.getFreeSpace()));
            const float scale = 1.0f / (float) numChannels;
            auto copy = [&] (int start, int size, int sourceOffset) {
                for (int i = 0; i < size; ++i) {
                    float sum = 0.0f;
                    for (int ch = 0; ch < numChannels; ++ch)
                        sum += buffer.getSample (ch, sourceOffset + i);
                    data[(size_t) (start + i)] = sum * scale;
                }
            };
            copy (scope.startIndex1, scope.blockSize1, 0);
            copy (scope.startIndex2, scope.blockSize2, scope.blockSize1);
        }

        // UI thread: moves up to maxSamples into `destination`, returns how many
        int pull (float* destination, int maxSamples) {
            const auto scope = fifo.read (juce::jmin (maxSamples, fifo.getNumReady()));
            std::copy_n (data.begin() + scope.startIndex1, scope.blockSize1, destination);
            std::copy_n (data.begin() + scope.startIndex2, scope.blockSize2, destination + scope.blockSize1);
            return scope.blockSize1 + scope.blockSize2;
        }

        void setSampleRate (double rate) { sampleRate = rate; }
        double getSampleRate() const     { return sampleRate; }

    private:
        juce::AbstractFifo fifo { capacity };
        std::array<float, capacity> data {};
        std::atomic<double> sampleRate { 44100.0 };
};
