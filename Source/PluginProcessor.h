#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "Engine.h"

class HaloProcessor : public juce::AudioProcessor
{
public:
    HaloProcessor();
    ~HaloProcessor() override { alive->store (false); }

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "halosampler"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    halo::Engine engine;
    std::atomic<float> previewGain { 0.9f };

    // last N seconds of whatever is passing through (for "live" bpm/key)
    std::vector<float> copyLiveAudio (double& rate) const;

private:
    // async callbacks check this first: hosts can delete us while one is still queued
    std::shared_ptr<std::atomic<bool>> alive = std::make_shared<std::atomic<bool>> (true);
    void reapplyWhenLoaded (const juce::String& id, const halo::EditParams&, int triesLeft);

    std::vector<float> ring;
    std::atomic<int> ringWrite { 0 };
    std::atomic<double> hostRate { 44100.0 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (HaloProcessor)
};
