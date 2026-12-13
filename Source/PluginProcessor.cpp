#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <juce_audio_formats/juce_audio_formats.h>

namespace
{
    const juce::StringArray swellLengths { "1/16", "1/8", "1/4", "1/2", "1 Bar", "2 Bars", "4 Bars" };
    const juce::StringArray stutterRates { "1/4", "1/8", "1/8T", "1/16", "1/16T", "1/32", "1/32T", "1/64" };

    juce::String percent (float v, int)  { return juce::String (juce::roundToInt (v * 100.0f)) + " %"; }
    juce::String hertz (float v, int)    { return v >= 1000.0f ? juce::String (v / 1000.0f, 2) + " kHz" : juce::String (juce::roundToInt (v)) + " Hz"; }
    juce::String millis (float v, int)  { return juce::String (v, v < 10.0f ? 1 : 0) + " ms"; }
    juce::String seconds (float v, int) { return juce::String (v, v < 10.0f ? 2 : 1) + " s"; }
    juce::String panText (float v, int)  { const int p = juce::roundToInt (v * 100.0f); return p == 0 ? juce::String ("C") : (p < 0 ? "L" : "R") + juce::String (std::abs (p)); }
    juce::String semitones (float v, int) { return (v > 0.0f ? "+" : "") + juce::String (v, 1) + " st"; }
    juce::String decibels (float v, int) { return (v > 0.0f ? "+" : "") + juce::String (v, 1) + " dB"; }

    auto floatParam (const char* id, const char* name, juce::NormalisableRange<float> range, float def,
                     juce::String (*toText) (float, int))
    {
        return std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { id, 1 }, name, range, def,
                   juce::AudioParameterFloatAttributes().withStringFromValueFunction (toText));
    }

    juce::NormalisableRange<float> skewed (float lo, float hi, float centre)
    {
        juce::NormalisableRange<float> r (lo, hi);
        r.setSkewForCentre (centre);
        return r;
    }
}

//==============================================================================
BackVoxProcessor::BackVoxProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "SauceVox", createLayout())
{
    for (auto* p : getParameters())
        if (auto* withId = dynamic_cast<juce::AudioProcessorParameterWithID*> (p))
            apvts.addParameterListener (withId->paramID, this);
}

BackVoxProcessor::~BackVoxProcessor()
{
    for (auto* p : getParameters())
        if (auto* withId = dynamic_cast<juce::AudioProcessorParameterWithID*> (p))
            apvts.removeParameterListener (withId->paramID, this);
}

juce::AudioProcessorValueTreeState::ParameterLayout BackVoxProcessor::createLayout()
{
    using namespace ParamIDs;
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    auto unit = juce::NormalisableRange<float> (0.0f, 1.0f);

    layout.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { mode, 1 }, "Mode",
                                                              juce::StringArray { "Backverb", "Stutter" }, 0));
    layout.add (floatParam (output, "Output", { -24.0f, 12.0f, 0.1f }, 0.0f, decibels));
    layout.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { sync, 1 }, "Host Sync", true));
    layout.add (floatParam (bpm, "BPM", { 40.0f, 240.0f, 0.1f }, 120.0f,
                            [] (float v, int) { return juce::String (v, 1); }));

    layout.add (floatParam (bvWet,      "Wet",       unit, 0.8f, percent));
    layout.add (floatParam (bvDry,      "Dry (Preview)", unit, 1.0f, percent));
    layout.add (floatParam (bvDecay,    "Decay",     skewed (0.3f, 20.0f, 3.0f), 4.0f, seconds));
    layout.add (floatParam (bvSize,     "Size",      unit, 0.7f, percent));
    layout.add (floatParam (bvPredelay, "Predelay",  skewed (0.0f, 500.0f, 80.0f), 0.0f, millis));
    layout.add (floatParam (bvWidth,    "Width",     unit, 1.0f, percent));
    layout.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { bvLength, 1 }, "Swell Length", swellLengths, 3));
    layout.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { bvChoke, 1 }, "Choke At Word", true));
    layout.add (floatParam (bvDiff,     "Diffusion", unit, 0.75f, percent));
    layout.add (floatParam (bvLowCut,   "Low Cut",   skewed (20.0f, 2000.0f, 200.0f), 120.0f, hertz));
    layout.add (floatParam (bvHighCut,  "High Cut",  skewed (1000.0f, 20000.0f, 6000.0f), 9000.0f, hertz));
    layout.add (floatParam (bvModRate,  "Mod Rate",  skewed (0.05f, 5.0f, 0.8f), 0.6f,
                            [] (float v, int) { return juce::String (v, 2) + " Hz"; }));
    layout.add (floatParam (bvModDepth, "Mod Depth", unit, 0.35f, percent));
    layout.add (floatParam (bvPanFrom,  "Pan From",  { -1.0f, 1.0f }, 0.0f, panText));
    layout.add (floatParam (bvPanTo,    "Pan To",    { -1.0f, 1.0f }, 0.0f, panText));
    layout.add (floatParam (bvTail,     "Tail",      unit, 0.0f, percent));

    juce::StringArray repeatChoices;
    for (int i = 1; i <= 16; ++i)
        repeatChoices.add (juce::String (i));

    layout.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { stRepeats, 1 }, "Repeats", repeatChoices, 3));
    layout.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { stRate, 1 }, "Rate", stutterRates, 5));
    layout.add (floatParam (stGate,    "Gate",    juce::NormalisableRange<float> (0.1f, 1.0f), 0.85f, percent));
    layout.add (floatParam (stFadeIn,  "Fade In", unit, 0.5f, percent));
    layout.add (floatParam (stPan,     "Pan",     unit, 0.3f, percent));
    layout.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { stPanMode, 1 }, "Pan Mode",
                                                              juce::StringArray { "Alt", "L > R", "R > L" }, 0));
    layout.add (floatParam (stTrim,    "Trim",    unit, 0.0f, percent));
    layout.add (floatParam (stPitch,   "Pitch",   { -12.0f, 12.0f, 0.1f }, 0.0f, semitones));
    layout.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { stChOn, 1 }, "Chorus", false));
    layout.add (floatParam (stChDepth, "Chorus Depth", unit, 0.5f, percent));
    layout.add (floatParam (stChMix,   "Chorus Mix",   unit, 0.5f, percent));
    layout.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { stPhOn, 1 }, "Phone", false));
    layout.add (floatParam (stPhTone,  "Phone Tone",   unit, 0.5f, percent));
    layout.add (floatParam (stPhMix,   "Phone Mix",    unit, 0.7f, percent));
    layout.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { stBvOn, 1 }, "Backverb", false));
    layout.add (floatParam (stBvSize,  "Backverb Size", unit, 0.6f, percent));
    layout.add (floatParam (stBvMix,   "Backverb Mix",  unit, 0.6f, percent));

    return layout;
}

//==============================================================================
void BackVoxProcessor::prepareToPlay (double sampleRate, int)
{
    // No lookahead anywhere: the live path is a straight pass-through.
    setLatencySamples (0);

    const int needed = (int) std::ceil (maxCaptureSeconds * sampleRate);
    if (! juce::approximatelyEqual (sampleRate, currentSampleRate) || captureBuffer.getNumSamples() != needed)
    {
        captureState = (int) CaptureState::idle;
        playSource = (int) PlaySource::none;
        currentSampleRate = sampleRate;
        captureBuffer.setSize (2, needed, false, true, false);
        captureBuffer.clear();
        captureLength = 0;
        selStart = 0;
        selEnd = 0;
        renderDirty = true;
    }
}

bool BackVoxProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;
    return layouts.getMainInputChannelSet() == out;
}

void BackVoxProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int numIn = getTotalNumInputChannels();
    const int numOut = getTotalNumOutputChannels();
    const int numSamples = buffer.getNumSamples();

    for (int ch = numIn; ch < numOut; ++ch)
        buffer.clear (ch, 0, numSamples);

    bool hasTransport = false, isPlaying = true;
    double ppq = -1.0;

    if (auto* playHead = getPlayHead())
    {
        if (const auto pos = playHead->getPosition())
        {
            if (const auto b = pos->getBpm())
            {
                hostBpm = *b;
                hostHasTempo = true;
            }
            if (const auto ts = pos->getTimeSignature())
            {
                timeSigNum = ts->numerator;
                timeSigDen = ts->denominator;
            }
            if (const auto p = pos->getPpqPosition())
                ppq = *p;

            hasTransport = true;
            isPlaying = pos->getIsPlaying();
        }
    }

    // ---- Capture -------------------------------------------------------------
    auto state = (CaptureState) captureState.load();

    if (state == CaptureState::armed && isPlaying && numIn > 0)
    {
        captureStartPpq = hasTransport ? ppq : -1.0;
        state = CaptureState::recording;
        captureState = (int) state;
    }

    if (state == CaptureState::recording)
    {
        if (hasTransport && ! isPlaying)
        {
            captureState = (int) CaptureState::idle;
            captureFinished = true;
        }
        else if (numIn > 0)
        {
            const int written = captureLength.load();
            const int toWrite = juce::jmin (numSamples, captureBuffer.getNumSamples() - written);

            for (int ch = 0; ch < 2; ++ch)
                captureBuffer.copyFrom (ch, written, buffer, juce::jmin (ch, numIn - 1), 0, toWrite);

            captureLength = written + toWrite;

            if (written + toWrite >= captureBuffer.getNumSamples())
            {
                captureState = (int) CaptureState::idle;
                captureFinished = true;
            }
        }
    }

    // ---- Preview / play word ---------------------------------------------------
    const auto source = (PlaySource) playSource.load();
    if (source == PlaySource::none)
        return;

    const juce::SpinLock::ScopedTryLockType lock (playLock);
    if (! lock.isLocked())
        return;

    const auto& src = source == PlaySource::word ? wordBuffer : previewBuffer;
    const int pos = playPos.load();
    const int available = juce::jmax (0, juce::jmin (numSamples, src.getNumSamples() - pos));

    for (int ch = 0; ch < numOut; ++ch)
    {
        buffer.clear (ch, 0, numSamples);

        if (available <= 0)
            continue;

        if (numOut == 1)
        {
            buffer.addFrom (0, 0, src, 0, pos, available, 0.5f);
            buffer.addFrom (0, 0, src, 1, pos, available, 0.5f);
        }
        else
        {
            buffer.copyFrom (ch, 0, src, juce::jmin (ch, src.getNumChannels() - 1), pos, available);
        }
    }

    playPos = pos + available;
    if (pos + available >= src.getNumSamples())
    {
        // Only stop if the editor hasn't started something else meanwhile.
        int expected = (int) source;
        playSource.compare_exchange_strong (expected, (int) PlaySource::none);
    }
}

juce::AudioProcessorEditor* BackVoxProcessor::createEditor()
{
    return new BackVoxEditor (*this);
}

//==============================================================================
BackVoxProcessor::Mode BackVoxProcessor::getMode() const
{
    return (Mode) juce::roundToInt (param (ParamIDs::mode));
}

void BackVoxProcessor::setMode (Mode m)
{
    if (auto* p = apvts.getParameter (ParamIDs::mode))
        p->setValueNotifyingHost (p->convertTo0to1 ((float) m));
}

void BackVoxProcessor::toggleCapture()
{
    switch (getCaptureState())
    {
        case CaptureState::idle:
            stopPlayback();
            captureLength = 0;
            captureStartPpq = -1.0;
            selStart = 0;
            selEnd = 0;
            captureState = (int) CaptureState::armed;
            break;

        case CaptureState::armed:
            captureState = (int) CaptureState::idle;
            break;

        case CaptureState::recording:
            captureState = (int) CaptureState::idle;
            captureFinished = true;
            break;
    }

    renderDirty = true;
}

void BackVoxProcessor::setSelection (juce::Range<int> r)
{
    const int len = captureLength.load();
    r = { juce::jlimit (0, len, r.getStart()), juce::jlimit (0, len, r.getEnd()) };
    selStart = r.getStart();
    selEnd = r.getEnd();
    renderDirty = true;
}

void BackVoxProcessor::detectWordAt (int samplePosition)
{
    if (getCaptureState() != CaptureState::idle)
        return;

    setSelection (bvx::detectWord (captureBuffer, captureLength.load(), samplePosition, currentSampleRate));
}

void BackVoxProcessor::play (PlaySource source)
{
    playSource = (int) PlaySource::none;
    renderIfNeeded();
    playPos = 0;

    if ((source == PlaySource::result && resultLength.load() > 0)
        || (source == PlaySource::word && selEnd.load() > selStart.load()))
        playSource = (int) source;
}

double BackVoxProcessor::getEffectiveBpm() const
{
    const bool useHost = param (ParamIDs::sync) > 0.5f && hostHasTempo.load();
    return juce::jlimit (20.0, 400.0, useHost ? hostBpm.load() : (double) param (ParamIDs::bpm));
}

double BackVoxProcessor::getSamplesPerBeat() const
{
    return 60.0 / getEffectiveBpm() * currentSampleRate;
}

double BackVoxProcessor::noteLengthInBeats (const char* choiceId, bool stutter) const
{
    const int index = juce::roundToInt (param (choiceId));

    if (stutter)
    {
        static constexpr double rates[] = { 1.0, 0.5, 1.0 / 3.0, 0.25, 1.0 / 6.0, 0.125, 1.0 / 12.0, 0.0625 };
        return rates[juce::jlimit (0, (int) std::size (rates) - 1, index)];
    }

    const double quartersPerBar = timeSigNum.load() * 4.0 / juce::jmax (1, timeSigDen.load());
    const double lengths[] = { 0.25, 0.5, 1.0, 2.0, quartersPerBar, quartersPerBar * 2.0, quartersPerBar * 4.0 };
    return lengths[juce::jlimit (0, (int) std::size (lengths) - 1, index)];
}

juce::AudioBuffer<float> BackVoxProcessor::copySelectedWord() const
{
    const int start = selStart.load();
    const int len = juce::jmin (selEnd.load(), captureLength.load()) - start;

    juce::AudioBuffer<float> word;
    if (len <= 0)
        return word;

    word.setSize (2, len);
    for (int ch = 0; ch < 2; ++ch)
        word.copyFrom (ch, 0, captureBuffer, ch, start, len);

    // Tiny edge fades so a selection cut mid-waveform never clicks.
    const int edge = juce::jmin (len / 4, (int) (0.003 * currentSampleRate));
    if (edge > 0)
    {
        for (int ch = 0; ch < 2; ++ch)
        {
            word.applyGainRamp (ch, 0, edge, 0.0f, 1.0f);
            word.applyGainRamp (ch, len - edge, edge, 1.0f, 0.0f);
        }
    }

    return word;
}

void BackVoxProcessor::renderIfNeeded()
{
    if (captureFinished.exchange (false))
        detectWordAt (0);

    if (getCaptureState() != CaptureState::idle || ! renderDirty.exchange (false))
        return;

    using namespace ParamIDs;
    auto word = copySelectedWord();
    juce::AudioBuffer<float> result, preview;
    int leadIn = 0;

    if (word.getNumSamples() > 0)
    {
        const double beat = getSamplesPerBeat();

        if (getMode() == Mode::backverb)
        {
            bvx::ReverbSettings rs;
            rs.size       = param (bvSize);
            rs.decaySecs  = param (bvDecay);
            rs.predelayMs = param (bvPredelay);
            rs.lowCutHz   = param (bvLowCut);
            rs.highCutHz  = param (bvHighCut);
            rs.width      = param (bvWidth);
            rs.modRateHz  = param (bvModRate);
            rs.modDepth   = param (bvModDepth);
            rs.diffusion  = param (bvDiff);

            leadIn = (int) std::round (noteLengthInBeats (bvLength, false) * beat);
            // The exported file never carries the take: the user's own track plays the word.
            bvx::BackverbOptions opt;
            opt.wet         = param (bvWet);
            opt.dry         = 0.0f;
            opt.chokeAtWord = param (bvChoke) > 0.5f;
            opt.panFrom     = param (bvPanFrom);
            opt.panTo       = param (bvPanTo);
            opt.tail        = param (bvTail);
            result = bvx::makeBackverb (word, currentSampleRate, rs, leadIn, opt);
        }
        else
        {
            bvx::StutterSettings st;
            st.repeats     = juce::roundToInt (param (stRepeats)) + 1;
            st.stepSamples = noteLengthInBeats (stRate, true) * beat;
            st.beatSamples = beat;
            st.gate        = param (stGate);
            st.fadeIn      = param (stFadeIn);
            st.pan         = param (stPan);
            st.panMode     = juce::roundToInt (param (stPanMode));
            st.trim        = param (stTrim);
            st.pitch       = param (stPitch);
            st.chorusOn    = param (stChOn) > 0.5f;
            st.chorusDepth = param (stChDepth);
            st.chorusMix   = param (stChMix);
            st.phoneOn     = param (stPhOn) > 0.5f;
            st.phoneTone   = param (stPhTone);
            st.phoneMix    = param (stPhMix);
            st.verbOn      = param (stBvOn) > 0.5f;
            st.verbSize    = param (stBvSize);
            st.verbMix     = param (stBvMix);

            // Keep only the hits: cut exactly where the word starts, with a few ms of fade for the fx tails.
            auto full = bvx::makeStutter (word, currentSampleRate, st, leadIn);
            result.setSize (2, leadIn);
            for (int ch = 0; ch < 2; ++ch)
                result.copyFrom (ch, 0, full, ch, 0, leadIn);

            const int edge = juce::jmin (leadIn / 4, (int) (0.005 * currentSampleRate));
            if (edge > 0)
                for (int ch = 0; ch < 2; ++ch)
                    result.applyGainRamp (ch, leadIn - edge, edge, 1.0f, 0.0f);
        }

        const float outGain = juce::Decibels::decibelsToGain (param (output));
        result.applyGain (outGain);
        bvx::safetyNormalise (result);

        // Preview = exported file + the original word on top, so it can be auditioned in context.
        const float dryLevel = getMode() == Mode::backverb ? param (bvDry) : 1.0f;
        preview.setSize (2, juce::jmax (result.getNumSamples(), leadIn + word.getNumSamples()));
        preview.clear();
        for (int ch = 0; ch < 2; ++ch)
        {
            preview.copyFrom (ch, 0, result, ch, 0, result.getNumSamples());
            preview.addFrom (ch, leadIn, word, ch, 0, word.getNumSamples(), dryLevel * outGain);
        }
        bvx::safetyNormalise (preview);
    }

    {
        const juce::SpinLock::ScopedLockType lock (playLock);
        std::swap (resultBuffer, result);
        std::swap (previewBuffer, preview);
        std::swap (wordBuffer, word);
        resultLength = resultBuffer.getNumSamples();
        resultLeadIn = leadIn;
    }
    // The previous buffers are released here, on the message thread.
}

std::optional<double> BackVoxProcessor::getDropPositionPpq() const
{
    const double startPpq = captureStartPpq.load();
    if (startPpq < 0.0 || resultLength.load() <= 0)
        return std::nullopt;

    return startPpq + (selStart.load() - resultLeadIn.load()) / getSamplesPerBeat();
}

juce::String BackVoxProcessor::describeDropPosition() const
{
    const auto ppq = getDropPositionPpq();
    if (! ppq.has_value())
        return {};

    const int den = juce::jmax (1, timeSigDen.load());
    const double quartersPerBar = timeSigNum.load() * 4.0 / den;
    const double bar = std::floor (*ppq / quartersPerBar);
    const double beat = (*ppq - bar * quartersPerBar) * den / 4.0 + 1.0;

    return "Bar " + juce::String ((int) bar + 1) + "  Beat " + juce::String (beat, 2);
}

juce::File BackVoxProcessor::exportResult()
{
    renderIfNeeded();
    if (resultBuffer.getNumSamples() == 0)
        return {};

    auto dir = juce::File::getSpecialLocation (juce::File::userMusicDirectory).getChildFile ("SauceVox FX");
    dir.createDirectory();

    const auto name = juce::String ("SauceVox_") + (getMode() == Mode::backverb ? "Backverb_" : "Stutter_")
                    + juce::String (juce::roundToInt (getEffectiveBpm())) + "bpm_"
                    + juce::Time::getCurrentTime().formatted ("%H%M%S") + "_" + juce::String (++exportCounter) + ".wav";
    auto file = dir.getNonexistentChildFile (name.upToLastOccurrenceOf (".wav", false, false), ".wav", false);

    std::unique_ptr<juce::OutputStream> stream (file.createOutputStream());
    if (stream == nullptr)
        return {};

    juce::WavAudioFormat wav;
    std::unique_ptr<juce::AudioFormatWriter> writer (wav.createWriterFor (stream.get(), currentSampleRate, 2, 24, {}, 0));
    if (writer == nullptr)
        return {};

    stream.release(); // owned by the writer now
    writer->writeFromAudioSampleBuffer (resultBuffer, 0, resultBuffer.getNumSamples());
    writer.reset();
    return file;
}

//==============================================================================
void BackVoxProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("selStart", selStart.load(), nullptr);
    state.setProperty ("selEnd", selEnd.load(), nullptr);

    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void BackVoxProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
    {
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto state = juce::ValueTree::fromXml (*xml);
            apvts.replaceState (state);
            setSelection ({ (int) state.getProperty ("selStart", 0), (int) state.getProperty ("selEnd", 0) });
        }
    }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new BackVoxProcessor();
}
