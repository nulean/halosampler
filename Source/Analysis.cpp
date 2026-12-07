#include "Analysis.h"
#include <juce_dsp/juce_dsp.h>
#include <cmath>
#include <algorithm>
#include <numeric>

namespace halo
{
static const char* kNames[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
static const int kCamelotMinor[12] = { 5, 12, 7, 2, 9, 4, 11, 6, 1, 8, 3, 10 };
static const int kCamelotMajor[12] = { 8, 3, 10, 5, 12, 7, 2, 9, 4, 11, 6, 1 };

juce::String pitchClassName (int pc) { return kNames[((pc % 12) + 12) % 12]; }

juce::String KeyResult::noteName() const  { return valid() ? pitchClassName (pitchClass) : juce::String ("-"); }
juce::String KeyResult::shortName() const { return valid() ? noteName() + (minor ? " min" : " maj") : juce::String ("-"); }
juce::String KeyResult::longName() const  { return valid() ? noteName() + (minor ? " minor" : " major") : juce::String ("-"); }

juce::String KeyResult::camelot() const
{
    if (! valid()) return "-";
    return juce::String (minor ? kCamelotMinor[pitchClass] : kCamelotMajor[pitchClass]) + (minor ? "A" : "B");
}

juce::String KeyResult::relativeName() const
{
    if (! valid()) return "-";
    return minor ? pitchClassName (pitchClass + 3) + " major"
                 : pitchClassName (pitchClass + 9) + " minor";
}

KeyResult KeyResult::transposed (int semitones) const
{
    KeyResult k = *this;
    if (valid()) k.pitchClass = ((pitchClass + semitones) % 12 + 12) % 12;
    return k;
}

std::vector<float> downsample (const float* mono, int numSamples, double sampleRate, double& outRate)
{
    const int factor = juce::jmax (1, (int) std::round (sampleRate / 11025.0));
    outRate = sampleRate / factor;
    std::vector<float> out ((size_t) (numSamples / factor));
    for (size_t i = 0; i < out.size(); ++i)
    {
        float s = 0;
        for (int j = 0; j < factor; ++j) s += mono[i * (size_t) factor + (size_t) j];
        out[i] = s / (float) factor;
    }
    return out;
}

//==============================================================================
// Tempo: spectral-flux onset envelope -> autocorrelation -> harmonic comb scoring
static std::vector<float> onsetEnvelope (const std::vector<float>& x, double fs, double& fps)
{
    constexpr int order = 10, N = 1 << order, hop = 64;
    fps = fs / hop;
    juce::dsp::FFT fft (order);
    std::vector<float> window (N), buf (2 * N), prev (N / 2 + 1, 0.0f);
    for (int i = 0; i < N; ++i) window[(size_t) i] = 0.5f - 0.5f * std::cos (juce::MathConstants<float>::twoPi * i / N);

    const int maxBin = juce::jmin (N / 2, (int) (5000.0 * N / fs));
    std::vector<float> env;
    if ((int) x.size() < N) return env;
    env.reserve (x.size() / hop + 1);

    for (size_t start = 0; start + N <= x.size(); start += hop)
    {
        std::fill (buf.begin(), buf.end(), 0.0f);
        for (int i = 0; i < N; ++i) buf[(size_t) i] = x[start + (size_t) i] * window[(size_t) i];
        fft.performFrequencyOnlyForwardTransform (buf.data(), true);
        float flux = 0;
        for (int k = 1; k <= maxBin; ++k)
        {
            const float m = std::log1p (100.0f * buf[(size_t) k]);
            flux += juce::jmax (0.0f, m - prev[(size_t) k]);
            prev[(size_t) k] = m;
        }
        env.push_back (flux);
    }
    if (! env.empty()) env[0] = 0;

    // remove slow trend (moving mean over ~0.5 s), half-wave rectify
    const int w = juce::jmax (1, (int) (fps * 0.25));
    std::vector<float> out (env.size());
    double run = 0; int cnt = 0;
    std::vector<double> prefix (env.size() + 1, 0.0);
    for (size_t i = 0; i < env.size(); ++i) prefix[i + 1] = prefix[i] + env[i];
    for (size_t i = 0; i < env.size(); ++i)
    {
        const size_t a = i >= (size_t) w ? i - (size_t) w : 0;
        const size_t b = juce::jmin (env.size(), i + (size_t) w + 1);
        const double mean = (prefix[b] - prefix[a]) / (double) (b - a);
        out[i] = (float) juce::jmax (0.0, (double) env[i] - mean);
    }
    juce::ignoreUnused (run, cnt);
    return out;
}

static double acAt (const std::vector<double>& ac, double lag)
{
    if (lag < 0 || lag >= (double) ac.size() - 1) return 0.0;
    const int i = (int) lag;
    const double f = lag - i;
    return ac[(size_t) i] * (1.0 - f) + ac[(size_t) i + 1] * f;
}

TempoResult detectTempo (const float* mono, int numSamples, double sampleRate, double minBpm, double maxBpm)
{
    TempoResult r;
    if (numSamples < (int) (sampleRate * 3.0)) return r;

    // cap analysis at 4 minutes for speed
    numSamples = juce::jmin (numSamples, (int) (sampleRate * 240.0));
    double fs = 0;
    auto x = downsample (mono, numSamples, sampleRate, fs);
    double fps = 0;
    auto env = onsetEnvelope (x, fs, fps);
    if (env.size() < 64) return r;

    const double energy = std::inner_product (env.begin(), env.end(), env.begin(), 0.0);
    if (energy <= 1e-9) return r;

    const int maxLag = juce::jmin ((int) env.size() - 1, (int) (fps * 60.0 / 30.0 * 4.0) + 4); // up to 4 beats at 30 bpm
    std::vector<double> ac ((size_t) maxLag + 2, 0.0);
    for (int lag = 1; lag <= maxLag; ++lag)
    {
        double s = 0;
        for (size_t n = 0; n + (size_t) lag < env.size(); ++n) s += (double) env[n] * env[n + (size_t) lag];
        ac[(size_t) lag] = s / (double) (env.size() - (size_t) lag);
    }

    auto score = [&] (double bpm, int harmonics)
    {
        const double P = fps * 60.0 / bpm;
        double s = 0;
        for (int k = 1; k <= harmonics; ++k)
        {
            if (k * P > maxLag) break;
            s += acAt (ac, k * P) / std::sqrt ((double) k);
        }
        // subdivisions (8th notes) help pick the "felt" tempo over half-time
        s += 0.35 * acAt (ac, P * 0.5);
        return s;
    };

    double best = minBpm, bestScore = -1;
    for (double bpm = minBpm; bpm <= maxBpm; bpm += 0.25)
    {
        const double s = score (bpm, 4);
        if (s > bestScore) { bestScore = s; best = bpm; }
    }
    // refine with more harmonics (longer lags => more precision)
    double fine = best, fineScore = -1;
    for (double bpm = best - 1.0; bpm <= best + 1.0; bpm += 0.005)
    {
        const double s = score (bpm, 16);
        if (s > fineScore) { fineScore = s; fine = bpm; }
    }

    // confidence: peak vs mean score over the range
    double mean = 0; int n = 0;
    for (double bpm = minBpm; bpm <= maxBpm; bpm += 1.0) { mean += score (bpm, 4); ++n; }
    mean /= juce::jmax (1, n);
    r.bpm = fine;
    r.confidence = (float) juce::jlimit (0.0, 1.0, (bestScore / juce::jmax (1e-12, mean) - 1.0) / 1.5);
    r.valid = true;
    return r;
}

//==============================================================================
// Key: semitone-weighted chroma -> correlation with Krumhansl-Kessler profiles
KeyResult detectKey (const float* mono, int numSamples, double sampleRate)
{
    KeyResult r;
    if (numSamples < (int) (sampleRate * 2.0)) return r;
    numSamples = juce::jmin (numSamples, (int) (sampleRate * 300.0));

    double fs = 0;
    auto x = downsample (mono, numSamples, sampleRate, fs);
    constexpr int order = 13, N = 1 << order, hop = N / 2;
    if ((int) x.size() < N) return r;

    juce::dsp::FFT fft (order);
    std::vector<float> window (N), buf (2 * N);
    for (int i = 0; i < N; ++i) window[(size_t) i] = 0.5f - 0.5f * std::cos (juce::MathConstants<float>::twoPi * i / N);

    // precompute bin -> (pitch class, weight)
    struct BinMap { int pc; float w; };
    std::vector<BinMap> map (N / 2, { -1, 0.0f });
    for (int k = 1; k < N / 2; ++k)
    {
        const double f = k * fs / N;
        if (f < 55.0 || f > 2000.0) continue;
        const double midi = 69.0 + 12.0 * std::log2 (f / 440.0);
        const double nearest = std::round (midi);
        const double dev = std::abs (midi - nearest);
        const float w = (float) juce::jmax (0.0, 1.0 - 2.5 * dev);
        if (w <= 0) continue;
        map[(size_t) k] = { ((int) nearest % 12 + 12) % 12, w };
    }

    double chroma[12] = {};
    for (size_t start = 0; start + N <= x.size(); start += hop)
    {
        std::fill (buf.begin(), buf.end(), 0.0f);
        for (int i = 0; i < N; ++i) buf[(size_t) i] = x[start + (size_t) i] * window[(size_t) i];
        fft.performFrequencyOnlyForwardTransform (buf.data(), true);
        double frame[12] = {};
        double tot = 0;
        for (int k = 1; k < N / 2; ++k)
        {
            if (map[(size_t) k].pc < 0) continue;
            const double f = k * fs / N;
            const double bassBoost = f < 260.0 ? 2.0 : 1.0; // bass notes carry the tonic
            const double m = std::sqrt ((double) buf[(size_t) k]) * map[(size_t) k].w * bassBoost;
            frame[map[(size_t) k].pc] += m;
            tot += m;
        }
        if (tot < 1e-6) continue;
        for (int i = 0; i < 12; ++i) chroma[i] += frame[i] / tot;
    }

    // Temperley (2001) profiles — a bit better than Krumhansl-Kessler on pop/hip-hop
    static const double major[12] = { 5.0, 2.0, 3.5, 2.0, 4.5, 4.0, 2.0, 4.5, 2.0, 3.5, 1.5, 4.0 };
    static const double minor[12] = { 5.0, 2.0, 3.5, 4.5, 2.0, 4.0, 2.0, 4.5, 3.5, 2.0, 1.5, 4.0 };

    auto corr = [] (const double* a, const double* prof, int shift)
    {
        double ma = 0, mp = 0;
        for (int i = 0; i < 12; ++i) { ma += a[i]; mp += prof[i]; }
        ma /= 12; mp /= 12;
        double num = 0, da = 0, dp = 0;
        for (int i = 0; i < 12; ++i)
        {
            const double av = a[(i + shift) % 12] - ma, pv = prof[i] - mp;
            num += av * pv; da += av * av; dp += pv * pv;
        }
        return num / std::sqrt (juce::jmax (1e-12, da * dp));
    };

    double total = 0;
    for (double c : chroma) total += c;
    if (total < 1e-6) return r;

    double best = -2, second = -2;
    for (int pc = 0; pc < 12; ++pc)
    {
        for (int m = 0; m < 2; ++m)
        {
            const double c = corr (chroma, m ? minor : major, pc);
            if (c > best) { second = best; best = c; r.pitchClass = pc; r.minor = (m == 1); }
            else if (c > second) second = c;
        }
    }
    r.confidence = (float) juce::jlimit (0.0, 1.0, (best - second) * 8.0 + best * 0.5);
    return r;
}
}
