#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <array>
#include <vector>

// Offline renderers. Everything here runs on the message thread on a captured
// take, which is how the plugin keeps zero latency on the live signal.
namespace bvx
{

struct ReverbSettings
{
    float size        = 0.7f;   // 0..1
    float decaySecs   = 4.0f;   // RT60
    float predelayMs  = 0.0f;
    float lowCutHz    = 120.0f;
    float highCutHz   = 9000.0f;
    float width       = 1.0f;   // 0..1
    float modRateHz   = 0.6f;
    float modDepth    = 0.35f;  // 0..1
    float diffusion   = 0.75f;  // 0..1
};

// 8-line feedback delay network with input diffusion and modulated taps.
class FdnReverb
{
public:
    static constexpr int numLines = 8;

    void prepare (double sampleRate, const ReverbSettings& settings);
    void process (const float* inL, const float* inR, float* outL, float* outR, int numSamples);

private:
    struct Delay
    {
        std::vector<float> data;
        int writePos = 0;

        void resize (int size)                { data.assign ((size_t) juce::jmax (4, size), 0.0f); writePos = 0; }
        void push (float x) noexcept          { data[(size_t) writePos] = x; if (++writePos >= (int) data.size()) writePos = 0; }
        float read (float delaySamples) const noexcept;
    };

    struct Allpass
    {
        Delay line;
        int length = 1;
        float gain = 0.6f;
        float process (float x) noexcept;
    };

    double sr = 44100.0;
    ReverbSettings s;
    std::array<Delay, numLines> lines;
    std::array<float, numLines> lengths {}, gains {}, lpState {};
    std::array<Allpass, 4> diffL, diffR;
    Delay preL, preR;
    float predelay = 0.0f, dampCoef = 0.0f, modSamples = 0.0f, lfoPhase = 0.0f, lfoInc = 0.0f;
    juce::IIRFilter hpL, hpR, lpL, lpR;
};

struct BackverbOptions
{
    float wet = 0.8f, dry = 1.0f;         // dry = 0 leaves the word out of the result
    bool  chokeAtWord = true;             // swell ends exactly at the word start
    float panFrom = 0.0f, panTo = 0.0f;   // -1 (L) .. +1 (R), swept across the swell
    float tail = 0.0f;                    // forward reverb after the word, 0..1
};

// Reverse reverb ("backverb"). Result layout:
//   [ swellSamples of reversed reverb ][ word ... ][ optional forward tail ]
// so the word starts exactly at swellSamples inside the returned buffer.
// With choke on, no dry and no tail, the result is only the swell (swellSamples long).
juce::AudioBuffer<float> makeBackverb (const juce::AudioBuffer<float>& word, double sampleRate,
                                       const ReverbSettings& settings, int swellSamples,
                                       const BackverbOptions& options);

struct StutterSettings
{
    int   repeats     = 4;
    double stepSamples = 5512.5;
    double beatSamples = 22050.0;
    float gate        = 0.85f;
    float fadeIn      = 0.5f;
    float pan         = 0.3f;
    int   panMode     = 0;      // 0 alternate, 1 sweep L->R, 2 sweep R->L
    float trim        = 0.0f;   // per-hit volume decay, 0..1
    float pitch       = 0.0f;   // semitones reached by the last repeat

    bool  chorusOn = false;  float chorusDepth = 0.5f, chorusMix = 0.5f;
    bool  phoneOn  = false;  float phoneTone   = 0.5f, phoneMix  = 0.7f;
    bool  verbOn   = false;  float verbSize    = 0.6f, verbMix   = 0.6f;
};

// Repeats the head of the word on the tempo grid, then plays the full word.
// leadInSamples receives the offset of the word start inside the result.
juce::AudioBuffer<float> makeStutter (const juce::AudioBuffer<float>& word, double sampleRate,
                                      const StutterSettings& settings, int& leadInSamples);

// Energy based word detection inside a take. Returns {start, end} in samples.
juce::Range<int> detectWord (const juce::AudioBuffer<float>& take, int numValidSamples,
                             int searchFrom, double sampleRate);

// Keeps the peak below full scale without touching quieter material.
void safetyNormalise (juce::AudioBuffer<float>& buffer, float ceiling = 0.98f);

} // namespace bvx
