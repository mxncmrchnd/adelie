#include "ModMatrix.h"

juce::StringArray ModDest::names() {
    return { "None",
             "Pitch", "Osc 1 Pitch", "Osc 2 Pitch", "Osc 3 Pitch",
             "Osc 1 Volume", "Osc 2 Volume", "Osc 3 Volume",
             "Osc 1 Width", "Osc 2 Width", "Osc 3 Width",
             "FM Amount",
             "HP Cutoff", "LP Cutoff", "LP Resonance",
             "Amp", "Pan" };
}

void ModMatrix::compute (const ModRouting& routing, const float (&sources)[ModSource::count], ModValues& out) {
    out = {};
    float ampSum = 0.0f;
    for (int slot = 0; slot < ModSlots::count; ++slot) {
        const int dest = routing.destination[slot];
        const float amount = routing.amount[slot];
        if (dest <= ModDest::none || dest >= ModDest::count || amount == 0.0f)
            continue;
        const int source = ModSlots::table[slot].source;
        const float value = sources[source];
        if (dest == ModDest::amp) {
            // Amp never goes above the knob level. Positive amount: full level when the source is high,
            // quieter when it is low. Negative amount: the opposite.
            const float unipolar = ModSource::isBipolar (source) ? (value + 1.0f) * 0.5f : value;
            ampSum += amount > 0.0f ? -amount * (1.0f - unipolar) : amount * unipolar;
        } else {
            out.dest[dest] += amount * value;
        }
    }
    out.ampMultiplier = juce::jlimit (0.0f, 1.0f, 1.0f + ampSum);
}
