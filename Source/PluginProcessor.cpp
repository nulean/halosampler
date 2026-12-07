#include "PluginProcessor.h"
#include "PluginEditor.h"

HaloProcessor::HaloProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true))
{
}

bool HaloProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::stereo() && out != juce::AudioChannelSet::mono()) return false;
    const auto in = layouts.getMainInputChannelSet();
    return in.isDisabled() || in == out;
}

void HaloProcessor::prepareToPlay (double sampleRate, int)
{
    hostRate.store (sampleRate);
    ring.assign ((size_t) (sampleRate * 12.0), 0.0f);
    ringWrite.store (0);
}

void HaloProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    const int numIn = getTotalNumInputChannels(), numOut = getTotalNumOutputChannels();
    for (int ch = numIn; ch < numOut; ++ch) buffer.clear (ch, 0, n);

    // 1) capture what's coming in (the master) for live analysis
    if (! ring.empty() && numIn > 0)
    {
        const float* l = buffer.getReadPointer (0);
        const float* r = buffer.getReadPointer (juce::jmin (1, numIn - 1));
        int w = ringWrite.load (std::memory_order_relaxed);
        const int size = (int) ring.size();
        for (int i = 0; i < n; ++i)
        {
            ring[(size_t) w] = 0.5f * (l[i] + r[i]);
            if (++w >= size) w = 0;
        }
        ringWrite.store (w, std::memory_order_release);
    }

    // 2) mix in the sample preview
    auto& e = engine;
    if (e.playing.load() && numOut > 0)
    {
        const juce::SpinLock::ScopedTryLockType lock (e.previewLock);
        if (lock.isLocked() && e.previewBuffer != nullptr)
        {
            const auto& src = *e.previewBuffer;
            const int len = src.getNumSamples();
            const double step = e.previewRate / hostRate.load();
            const float g = previewGain.load();
            double pos = e.playPos.load();
            float* outL = buffer.getWritePointer (0);
            float* outR = buffer.getWritePointer (juce::jmin (1, numOut - 1));
            const float* sL = src.getReadPointer (0);
            const float* sR = src.getReadPointer (1);
            bool stillPlaying = true;
            for (int i = 0; i < n; ++i)
            {
                if (pos >= len - 1)
                {
                    if (e.looping.load()) pos = 0.0;
                    else { stillPlaying = false; break; }
                }
                const int idx = (int) pos;
                const float f = (float) (pos - idx);
                const float a = sL[idx] + f * (sL[idx + 1] - sL[idx]);
                const float b = sR[idx] + f * (sR[idx + 1] - sR[idx]);
                if (outL == outR) outL[i] += g * 0.5f * (a + b);
                else { outL[i] += g * a; outR[i] += g * b; }
                pos += step;
            }
            e.playPos.store (stillPlaying ? pos : 0.0);
            if (! stillPlaying) e.playing.store (false);
        }
    }
}

std::vector<float> HaloProcessor::copyLiveAudio (double& rate) const
{
    rate = hostRate.load();
    std::vector<float> out (ring.size());
    if (ring.empty()) return out;
    const int w = ringWrite.load (std::memory_order_acquire);
    const size_t size = ring.size();
    for (size_t i = 0; i < size; ++i) out[i] = ring[(w + i) % size];
    return out;
}

juce::AudioProcessorEditor* HaloProcessor::createEditor() { return new HaloEditor (*this); }

void HaloProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    juce::ValueTree t ("halosampler");
    auto& p = engine.params;
    t.setProperty ("id", engine.currentId, nullptr);
    t.setProperty ("trimStart", (juce::int64) p.trimStart, nullptr);
    t.setProperty ("trimEnd", (juce::int64) p.trimEnd, nullptr);
    t.setProperty ("reverse", p.reverse, nullptr);
    t.setProperty ("fadeIn", p.fadeIn, nullptr);
    t.setProperty ("fadeOut", p.fadeOut, nullptr);
    t.setProperty ("normalize", p.normalize, nullptr);
    t.setProperty ("volDb", p.volDb, nullptr);
    t.setProperty ("pitchSt", p.pitchSt, nullptr);
    t.setProperty ("speed", p.speed, nullptr);
    t.setProperty ("loop", engine.looping.load(), nullptr);
    if (auto xml = t.createXml()) copyXmlToBinary (*xml, dest);
}

void HaloProcessor::setStateInformation (const void* data, int size)
{
    auto xml = getXmlFromBinary (data, size);
    if (xml == nullptr) return;
    auto t = juce::ValueTree::fromXml (*xml);
    const auto id = t["id"].toString();
    halo::EditParams p;
    p.trimStart = (juce::int64) t["trimStart"];
    p.trimEnd = (juce::int64) t["trimEnd"];
    p.reverse = t["reverse"];
    p.fadeIn = t["fadeIn"];
    p.fadeOut = t["fadeOut"];
    p.normalize = t["normalize"];
    p.volDb = (float) t["volDb"];
    p.pitchSt = (int) t["pitchSt"];
    p.speed = t.hasProperty ("speed") ? (float) t["speed"] : 1.0f;
    const bool loop = t["loop"];

    juce::MessageManager::callAsync ([this, id, p, loop]
    {
        engine.looping.store (loop);
        for (auto& e : engine.library)
        {
            if (e.id == id)
            {
                engine.loadEntry (e);
                // re-apply edits once the load lands
                auto attempts = std::make_shared<int> (0);
                auto apply = std::make_shared<std::function<void()>>();
                *apply = [this, id, p, attempts, apply]
                {
                    if (engine.hasSample() && engine.currentId == id && ! engine.isBusy())
                    {
                        if (p.trimEnd > p.trimStart) engine.setParams (p, false);
                    }
                    else if (++*attempts < 100)
                        juce::Timer::callAfterDelay (100, [apply] { (*apply)(); });
                };
                juce::Timer::callAfterDelay (100, [apply] { (*apply)(); });
                break;
            }
        }
    });
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new HaloProcessor(); }
