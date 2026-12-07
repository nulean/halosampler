#pragma once
#include <vector>
#include <juce_core/juce_core.h>

namespace halo
{
struct TempoResult
{
    double bpm = 0.0;        // precise, e.g. 157.043
    float confidence = 0.0f; // 0..1
    bool valid = false;
};

struct KeyResult
{
    int pitchClass = -1;     // 0 = C ... 11 = B
    bool minor = false;
    float confidence = 0.0f;
    bool valid() const { return pitchClass >= 0; }

    juce::String noteName() const;           // "G#"
    juce::String shortName() const;          // "G# min"
    juce::String longName() const;           // "G# minor"
    juce::String camelot() const;            // "1A"
    juce::String relativeName() const;       // "B major"
    KeyResult transposed (int semitones) const;
};

juce::String pitchClassName (int pc);

// mono audio in, any sample rate. Range is the allowed tempo window (e.g. 80..180).
TempoResult detectTempo (const float* mono, int numSamples, double sampleRate,
                         double minBpm = 80.0, double maxBpm = 180.0);

KeyResult detectKey (const float* mono, int numSamples, double sampleRate);

// helper: downsample to ~11025 Hz by block averaging
std::vector<float> downsample (const float* mono, int numSamples, double sampleRate, double& outRate);
}
