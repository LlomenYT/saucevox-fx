#include "DSP.h"

namespace bvx
{

namespace
{
    constexpr float twoPi = juce::MathConstants<float>::twoPi;

    void reverseInto (const juce::AudioBuffer<float>& src, juce::AudioBuffer<float>& dst, int numSamples)
    {
        for (int ch = 0; ch < dst.getNumChannels(); ++ch)
        {
            const auto* in = src.getReadPointer (juce::jmin (ch, src.getNumChannels() - 1));
            auto* out = dst.getWritePointer (ch);

            for (int i = 0; i < numSamples; ++i)
                out[i] = in[numSamples - 1 - i];
        }
    }

    // Raised-cosine gain ramp, 0..1.
    float smoothRamp (float t) noexcept
    {
        t = juce::jlimit (0.0f, 1.0f, t);
        return 0.5f - 0.5f * std::cos (t * juce::MathConstants<float>::pi);
    }

    // Collapses the stereo image towards mono as it pans, equal power.
    void panStereo (float& l, float& r, float pan) noexcept
    {
        pan = juce::jlimit (-1.0f, 1.0f, pan);
        const float m = 0.5f * (l + r), amount = std::abs (pan);
        l += amount * (m - l);
        r += amount * (m - r);
        const float angle = (pan + 1.0f) * juce::MathConstants<float>::pi * 0.25f;
        l *= std::cos (angle) * juce::MathConstants<float>::sqrt2;
        r *= std::sin (angle) * juce::MathConstants<float>::sqrt2;
    }

    void applyChorus (juce::AudioBuffer<float>& buf, double sr, float depth, float mix)
    {
        const int n = buf.getNumSamples();
        const float baseMs = 9.0f, sweepMs = 1.0f + depth * 7.0f;
        const int maxDelay = (int) std::ceil ((baseMs + sweepMs + 2.0f) * 0.001 * sr) + 4;

        for (int ch = 0; ch < buf.getNumChannels(); ++ch)
        {
            std::vector<float> line ((size_t) maxDelay, 0.0f);
            int writePos = 0;
            auto* data = buf.getWritePointer (ch);
            float phaseA = ch == 0 ? 0.0f : 1.7f, phaseB = ch == 0 ? 2.3f : 0.6f;
            const float incA = twoPi * 0.73f / (float) sr, incB = twoPi * 1.13f / (float) sr;

            auto tap = [&] (float delayMs)
            {
                float pos = (float) writePos - delayMs * 0.001f * (float) sr;
                while (pos < 0.0f) pos += (float) maxDelay;
                const int i0 = (int) pos;
                const int i1 = (i0 + 1) % maxDelay;
                const float frac = pos - (float) i0;
                return line[(size_t) i0] + frac * (line[(size_t) i1] - line[(size_t) i0]);
            };

            for (int i = 0; i < n; ++i)
            {
                line[(size_t) writePos] = data[i];
                const float wet = 0.5f * (tap (baseMs + sweepMs * 0.5f * (1.0f + std::sin (phaseA)))
                                        + tap (baseMs * 1.4f + sweepMs * 0.5f * (1.0f + std::sin (phaseB))));
                phaseA += incA; phaseB += incB;
                if (phaseA > twoPi) phaseA -= twoPi;
                if (phaseB > twoPi) phaseB -= twoPi;
                if (++writePos >= maxDelay) writePos = 0;

                data[i] = (data[i] + mix * wet) / (1.0f + 0.5f * mix);
            }
        }
    }

    void applyPhone (juce::AudioBuffer<float>& buf, double sr, float tone, float mix)
    {
        const double lowHz  = 250.0 + tone * 650.0;
        const double highHz = juce::jmin (sr * 0.45, 2200.0 + tone * 2600.0);
        const float drive = 2.5f;
        const float makeup = 1.0f / std::tanh (drive);

        for (int ch = 0; ch < buf.getNumChannels(); ++ch)
        {
            juce::IIRFilter hp1, hp2, lp1, lp2, peak;
            hp1.setCoefficients (juce::IIRCoefficients::makeHighPass (sr, lowHz, 0.8));
            hp2.setCoefficients (juce::IIRCoefficients::makeHighPass (sr, lowHz, 0.8));
            lp1.setCoefficients (juce::IIRCoefficients::makeLowPass (sr, highHz, 0.8));
            lp2.setCoefficients (juce::IIRCoefficients::makeLowPass (sr, highHz, 0.8));
            peak.setCoefficients (juce::IIRCoefficients::makePeakFilter (sr, std::sqrt (lowHz * highHz), 1.2, 2.0f));

            auto* data = buf.getWritePointer (ch);
            for (int i = 0; i < buf.getNumSamples(); ++i)
            {
                float x = data[i];
                float w = peak.processSingleSampleRaw (lp2.processSingleSampleRaw (lp1.processSingleSampleRaw (
                              hp2.processSingleSampleRaw (hp1.processSingleSampleRaw (x)))));
                w = std::tanh (w * drive) * makeup * 0.8f;
                data[i] = x + mix * (w - x);
            }
        }
    }
}

//==============================================================================
float FdnReverb::Delay::read (float delaySamples) const noexcept
{
    const int size = (int) data.size();
    float pos = (float) writePos - delaySamples;
    while (pos < 0.0f) pos += (float) size;
    int i0 = (int) pos;
    if (i0 >= size) i0 -= size;
    const int i1 = (i0 + 1 >= size) ? 0 : i0 + 1;
    const float frac = pos - std::floor (pos);
    return data[(size_t) i0] + frac * (data[(size_t) i1] - data[(size_t) i0]);
}

float FdnReverb::Allpass::process (float x) noexcept
{
    const float delayed = line.read ((float) length);
    const float w = x + gain * delayed;
    line.push (w);
    return delayed - gain * w;
}

void FdnReverb::prepare (double sampleRate, const ReverbSettings& settings)
{
    sr = sampleRate;
    s = settings;

    static constexpr float baseMs[numLines] = { 31.3f, 37.9f, 41.7f, 47.3f, 53.9f, 61.1f, 67.3f, 73.7f };
    const float scale = 0.35f + 1.5f * juce::jlimit (0.0f, 1.0f, s.size);
    modSamples = juce::jlimit (0.0f, 1.0f, s.modDepth) * 0.0025f * (float) sr;

    for (int i = 0; i < numLines; ++i)
    {
        lengths[(size_t) i] = baseMs[i] * scale * 0.001f * (float) sr;
        lines[(size_t) i].resize ((int) std::ceil (lengths[(size_t) i] + modSamples) + 4);
        gains[(size_t) i] = std::pow (10.0f, -3.0f * lengths[(size_t) i] / (juce::jmax (0.05f, s.decaySecs) * (float) sr));
        lpState[(size_t) i] = 0.0f;
    }

    static constexpr float diffMsL[4] = { 4.77f, 3.59f, 12.73f, 9.31f };
    static constexpr float diffMsR[4] = { 5.11f, 3.17f, 11.89f, 9.97f };
    const float diffScale = 0.5f + s.size;
    const float diffGain = 0.15f + 0.6f * juce::jlimit (0.0f, 1.0f, s.diffusion);

    for (int i = 0; i < 4; ++i)
    {
        for (auto* ap : { &diffL[(size_t) i], &diffR[(size_t) i] })
        {
            const float ms = (ap == &diffL[(size_t) i] ? diffMsL[i] : diffMsR[i]) * diffScale;
            ap->length = juce::jmax (1, (int) (ms * 0.001f * (float) sr));
            ap->line.resize (ap->length + 4);
            ap->gain = diffGain;
        }
    }

    predelay = juce::jmax (0.0f, s.predelayMs) * 0.001f * (float) sr;
    preL.resize ((int) predelay + 4);
    preR.resize ((int) predelay + 4);

    const float dampHz = juce::jlimit (500.0f, (float) sr * 0.45f, s.highCutHz * 1.2f);
    dampCoef = std::exp (-twoPi * dampHz / (float) sr);

    lfoPhase = 0.0f;
    lfoInc = twoPi * juce::jmax (0.01f, s.modRateHz) / (float) sr;

    const double hpHz = juce::jlimit (10.0, sr * 0.45, (double) s.lowCutHz);
    const double lpHz = juce::jlimit (200.0, sr * 0.45, (double) s.highCutHz);
    for (auto* f : { &hpL, &hpR }) { f->setCoefficients (juce::IIRCoefficients::makeHighPass (sr, hpHz, 0.707)); f->reset(); }
    for (auto* f : { &lpL, &lpR }) { f->setCoefficients (juce::IIRCoefficients::makeLowPass  (sr, lpHz, 0.707)); f->reset(); }
}

void FdnReverb::process (const float* inL, const float* inR, float* outL, float* outR, int numSamples)
{
    const float width = juce::jlimit (0.0f, 1.0f, s.width);
    std::array<float, numLines> o {};

    for (int n = 0; n < numSamples; ++n)
    {
        float xL = predelay >= 1.0f ? preL.read (predelay) : inL[n];
        float xR = predelay >= 1.0f ? preR.read (predelay) : inR[n];
        preL.push (inL[n]);
        preR.push (inR[n]);

        for (auto& ap : diffL) xL = ap.process (xL);
        for (auto& ap : diffR) xR = ap.process (xR);

        lfoPhase += lfoInc;
        if (lfoPhase > twoPi) lfoPhase -= twoPi;

        float sum = 0.0f;
        for (int i = 0; i < numLines; ++i)
        {
            float d = lengths[(size_t) i];
            if (i < 4)
                d += modSamples * 0.5f * (1.0f + std::sin (lfoPhase + (float) i * 1.5708f));
            o[(size_t) i] = lines[(size_t) i].read (d);
            sum += o[(size_t) i];
        }

        const float wetL = 0.35f * (o[0] + o[2] - o[4] + o[6]);
        const float wetR = 0.35f * (o[1] - o[3] + o[5] + o[7]);

        const float householder = sum * (2.0f / (float) numLines);
        for (int i = 0; i < numLines; ++i)
        {
            const float f = o[(size_t) i] - householder;
            auto& lp = lpState[(size_t) i];
            lp = f + dampCoef * (lp - f);
            lines[(size_t) i].push (lp * gains[(size_t) i] + ((i & 1) == 0 ? xL : xR) * 0.6f);
        }

        float l = lpL.processSingleSampleRaw (hpL.processSingleSampleRaw (wetL));
        float r = lpR.processSingleSampleRaw (hpR.processSingleSampleRaw (wetR));
        const float mid = 0.5f * (l + r), side = 0.5f * (l - r) * width;
        outL[n] = mid + side;
        outR[n] = mid - side;
    }
}

//==============================================================================
juce::AudioBuffer<float> makeBackverb (const juce::AudioBuffer<float>& word, double sampleRate,
                                       const ReverbSettings& settings, int swellSamples,
                                       const BackverbOptions& opt)
{
    const int len = word.getNumSamples();
    const int swell = juce::jmax (1, swellSamples);
    const bool hasTail = opt.tail > 0.001f;
    const int tailLen = hasTail ? (int) (juce::jlimit (0.5f, 12.0f, settings.decaySecs * 0.8f) * sampleRate) : 0;
    const int total = swell + len;
    // Choked with no dry and no tail: the file is just the swell, ending exactly where the word starts.
    const bool swellOnly = opt.chokeAtWord && opt.dry <= 0.0f && ! hasTail;

    juce::AudioBuffer<float> reversed (2, total);
    reversed.clear();
    reverseInto (word, reversed, len);

    juce::AudioBuffer<float> tail (2, total);
    FdnReverb reverb;
    reverb.prepare (sampleRate, settings);
    reverb.process (reversed.getReadPointer (0), reversed.getReadPointer (1),
                    tail.getWritePointer (0), tail.getWritePointer (1), total);

    juce::AudioBuffer<float> swellBuf (2, total);
    reverseInto (tail, swellBuf, total);

    // Wet level is relative to the word's own peak so the knob behaves the same on any take.
    float wordPeak = 0.0f;
    for (int ch = 0; ch < word.getNumChannels(); ++ch)
        wordPeak = juce::jmax (wordPeak, word.getMagnitude (ch, 0, len));
    const float wetPeak = swellBuf.getMagnitude (0, total);
    const float wetGain = wetPeak > 1.0e-6f ? opt.wet * wordPeak / wetPeak : 0.0f;

    const int fadeIn = juce::jmax (1, juce::jmin (swell / 3, (int) (0.3 * sampleRate)));
    // The choke closes right on the word start so the swell never overlaps the take.
    const int chokeLen = juce::jmax (1, juce::jmin (swell / 4, (int) (0.005 * sampleRate)));
    const int wetEnd = opt.chokeAtWord ? swell : total;

    juce::AudioBuffer<float> result (2, swellOnly ? swell : total + tailLen);
    result.clear();

    for (int i = 0; i < wetEnd; ++i)
    {
        float g = wetGain;
        if (i < fadeIn)
            g *= smoothRamp ((float) i / (float) fadeIn);
        if (opt.chokeAtWord && i >= swell - chokeLen)
            g *= 1.0f - smoothRamp ((float) (i - (swell - chokeLen)) / (float) chokeLen);

        float l = swellBuf.getSample (0, i) * g, r = swellBuf.getSample (1, i) * g;
        const float t = juce::jmin (1.0f, (float) i / (float) swell);
        panStereo (l, r, opt.panFrom + t * (opt.panTo - opt.panFrom));
        result.setSample (0, i, l);
        result.setSample (1, i, r);
    }

    if (opt.dry > 0.0f)
        for (int ch = 0; ch < 2; ++ch)
            result.addFrom (ch, swell, word, juce::jmin (ch, word.getNumChannels() - 1), 0, len, opt.dry);

    // Long forward tail after the word, for the "wash" at the end of the phrase.
    if (hasTail)
    {
        juce::AudioBuffer<float> in (2, len + tailLen), out (2, len + tailLen);
        in.clear();
        for (int ch = 0; ch < 2; ++ch)
            in.copyFrom (ch, 0, word, juce::jmin (ch, word.getNumChannels() - 1), 0, len);

        auto fwd = settings;
        fwd.predelayMs = juce::jmin (fwd.predelayMs, 60.0f);
        FdnReverb forward;
        forward.prepare (sampleRate, fwd);
        forward.process (in.getReadPointer (0), in.getReadPointer (1), out.getWritePointer (0), out.getWritePointer (1), len + tailLen);

        const float peak = out.getMagnitude (0, out.getNumSamples());
        const float gain = peak > 1.0e-6f ? opt.tail * wordPeak / peak : 0.0f;
        const int fadeOut = juce::jmax (1, tailLen / 3);

        for (int i = 0; i < len + tailLen; ++i)
        {
            float g = gain;
            if (i > len + tailLen - fadeOut)
                g *= 1.0f - smoothRamp ((float) (i - (len + tailLen - fadeOut)) / (float) fadeOut);
            float l = out.getSample (0, i) * g, r = out.getSample (1, i) * g;
            panStereo (l, r, opt.panTo);
            result.addSample (0, swell + i, l);
            result.addSample (1, swell + i, r);
        }
    }

    return result;
}

//==============================================================================
juce::AudioBuffer<float> makeStutter (const juce::AudioBuffer<float>& word, double sampleRate,
                                      const StutterSettings& st, int& leadInSamples)
{
    const int len = word.getNumSamples();
    const int repeats = juce::jmax (1, st.repeats);
    const double step = juce::jmax (32.0, st.stepSamples);
    const int stutterLen = (int) std::round (repeats * step);
    const int total = stutterLen + len;

    juce::AudioBuffer<float> out (2, total);
    out.clear();

    const int slice = juce::jlimit (16, juce::jmax (16, (int) step), (int) std::round (step * juce::jlimit (0.05f, 1.0f, st.gate)));
    const int fadeInLen  = juce::jmin (slice / 4, (int) (0.002 * sampleRate) + 1);
    const int fadeOutLen = juce::jmin (slice / 3, (int) (0.006 * sampleRate) + 1);

    for (int r = 0; r < repeats; ++r)
    {
        const int start = (int) std::round (r * step);
        const float t = repeats > 1 ? (float) r / (float) (repeats - 1) : 1.0f;
        const float level = juce::jmap (std::pow (t, 1.4f), 1.0f - juce::jlimit (0.0f, 1.0f, st.fadeIn), 1.0f);

        const float panAmount = juce::jlimit (0.0f, 1.0f, st.pan);
        const float p = st.panMode == 1 ? panAmount * (2.0f * t - 1.0f)
                      : st.panMode == 2 ? panAmount * (1.0f - 2.0f * t)
                                        : (r % 2 == 0 ? -1.0f : 1.0f) * panAmount;
        const double speed = std::pow (2.0, st.pitch * t / 12.0);
        const float trimCurve = juce::jlimit (0.0f, 1.0f, st.trim) * 3.0f;
        const float angle = (p + 1.0f) * juce::MathConstants<float>::pi * 0.25f;
        const float panGain[2] = { std::cos (angle) * juce::MathConstants<float>::sqrt2,
                                   std::sin (angle) * juce::MathConstants<float>::sqrt2 };

        for (int ch = 0; ch < 2; ++ch)
        {
            const auto* in = word.getReadPointer (juce::jmin (ch, word.getNumChannels() - 1));
            auto* dst = out.getWritePointer (ch);

            for (int i = 0; i < slice && start + i < stutterLen; ++i)
            {
                const double readPos = i * speed;
                const int i0 = (int) readPos;
                const float frac = (float) (readPos - i0);
                const float src = i0 + 1 < len ? in[i0] + frac * (in[i0 + 1] - in[i0]) : 0.0f;
                float env = 1.0f;
                if (i < fadeInLen)          env = (float) i / (float) fadeInLen;
                if (i > slice - fadeOutLen) env = juce::jmin (env, (float) (slice - i) / (float) fadeOutLen);
                if (trimCurve > 0.0f)       env *= std::pow (1.0f - (float) i / (float) slice, trimCurve);
                dst[start + i] += src * env * level * panGain[ch];
            }
        }
    }

    for (int ch = 0; ch < 2; ++ch)
        out.copyFrom (ch, stutterLen, word, juce::jmin (ch, word.getNumChannels() - 1), 0, len);

    if (st.chorusOn) applyChorus (out, sampleRate, st.chorusDepth, st.chorusMix);
    if (st.phoneOn)  applyPhone  (out, sampleRate, st.phoneTone, st.phoneMix);

    leadInSamples = stutterLen;

    if (st.verbOn)
    {
        ReverbSettings rs;
        rs.size = st.verbSize;
        rs.decaySecs = 0.8f + st.verbSize * 6.0f;
        rs.lowCutHz = 180.0f;
        rs.highCutHz = 8000.0f;
        const int swell = (int) std::round (st.beatSamples);
        BackverbOptions opt;
        opt.wet = st.verbMix;
        opt.chokeAtWord = false;
        out = makeBackverb (out, sampleRate, rs, swell, opt);
        leadInSamples += swell;
    }

    return out;
}

//==============================================================================
juce::Range<int> detectWord (const juce::AudioBuffer<float>& take, int numValid, int searchFrom, double sampleRate)
{
    numValid = juce::jmin (numValid, take.getNumSamples());
    const int win = juce::jmax (16, (int) (0.01 * sampleRate));
    const int numWin = numValid / win;
    const int fallbackEnd = juce::jmin (numValid, searchFrom + (int) (0.3 * sampleRate));

    if (numWin < 2)
        return { 0, numValid };

    std::vector<float> rms ((size_t) numWin, 0.0f);
    float peak = 0.0f;
    for (int w = 0; w < numWin; ++w)
    {
        float acc = 0.0f;
        for (int ch = 0; ch < take.getNumChannels(); ++ch)
        {
            const auto* d = take.getReadPointer (ch, w * win);
            for (int i = 0; i < win; ++i)
                acc += d[i] * d[i];
        }
        rms[(size_t) w] = std::sqrt (acc / (float) (win * take.getNumChannels()));
        peak = juce::jmax (peak, rms[(size_t) w]);
    }

    const float threshold = juce::jmax (peak * 0.12f, 0.002f);
    int w = juce::jlimit (0, numWin - 1, searchFrom / win);

    if (rms[(size_t) w] < threshold)
    {
        while (w < numWin && rms[(size_t) w] < threshold) ++w;
        if (w >= numWin)
            return { juce::jmin (searchFrom, numValid), fallbackEnd };
    }
    else
    {
        while (w > 0 && rms[(size_t) (w - 1)] >= threshold * 0.5f) --w;
    }

    const int startWin = w;
    const int silenceNeeded = 8;
    int quiet = 0, endWin = numWin;
    for (int i = startWin; i < numWin; ++i)
    {
        quiet = rms[(size_t) i] < threshold * 0.5f ? quiet + 1 : 0;
        if (quiet >= silenceNeeded) { endWin = i - silenceNeeded + 1; break; }
    }

    return { startWin * win, juce::jmin (numValid, juce::jmax (startWin + 1, endWin) * win) };
}

void safetyNormalise (juce::AudioBuffer<float>& buffer, float ceiling)
{
    const float peak = buffer.getMagnitude (0, buffer.getNumSamples());
    if (peak > ceiling)
        buffer.applyGain (ceiling / peak);
}

} // namespace bvx
