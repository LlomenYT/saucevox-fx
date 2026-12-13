#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "DSP.h"
#include "Presets.h"

namespace ParamIDs
{
    inline constexpr auto mode       = "mode";
    inline constexpr auto output     = "output";
    inline constexpr auto sync       = "sync";
    inline constexpr auto bpm        = "bpm";

    inline constexpr auto bvWet      = "bv_wet";
    inline constexpr auto bvDry      = "bv_dry";
    inline constexpr auto bvDecay    = "bv_decay";
    inline constexpr auto bvSize     = "bv_size";
    inline constexpr auto bvPredelay = "bv_predelay";
    inline constexpr auto bvWidth    = "bv_width";
    inline constexpr auto bvLength   = "bv_length";
    inline constexpr auto bvChoke    = "bv_choke";
    inline constexpr auto bvDiff     = "bv_diffusion";
    inline constexpr auto bvLowCut   = "bv_lowcut";
    inline constexpr auto bvHighCut  = "bv_highcut";
    inline constexpr auto bvModRate  = "bv_modrate";
    inline constexpr auto bvModDepth = "bv_moddepth";
    inline constexpr auto bvPanFrom  = "bv_panfrom";
    inline constexpr auto bvPanTo    = "bv_panto";
    inline constexpr auto bvTail     = "bv_tail";

    inline constexpr auto stRepeats  = "st_repeats";
    inline constexpr auto stRate     = "st_rate";
    inline constexpr auto stGate     = "st_gate";
    inline constexpr auto stFadeIn   = "st_fadein";
    inline constexpr auto stPan      = "st_pan";
    inline constexpr auto stPanMode  = "st_panmode";
    inline constexpr auto stTrim     = "st_trim";
    inline constexpr auto stPitch    = "st_pitch";
    inline constexpr auto stChOn     = "st_ch_on";
    inline constexpr auto stChDepth  = "st_ch_depth";
    inline constexpr auto stChMix    = "st_ch_mix";
    inline constexpr auto stPhOn     = "st_ph_on";
    inline constexpr auto stPhTone   = "st_ph_tone";
    inline constexpr auto stPhMix    = "st_ph_mix";
    inline constexpr auto stBvOn     = "st_bv_on";
    inline constexpr auto stBvSize   = "st_bv_size";
    inline constexpr auto stBvMix    = "st_bv_mix";
}

class BackVoxProcessor : public juce::AudioProcessor,
                         private juce::AudioProcessorValueTreeState::Listener
{
public:
    enum class Mode { backverb = 0, stutter = 1 };
    enum class PlaySource { none = 0, word = 1, result = 2 };
    enum class CaptureState { idle = 0, armed = 1, recording = 2 };

    static constexpr double maxCaptureSeconds = 60.0;

    BackVoxProcessor();
    ~BackVoxProcessor() override;

    //==============================================================================
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override                      { return true; }

    const juce::String getName() const override          { return JucePlugin_Name; }
    bool acceptsMidi() const override                    { return false; }
    bool producesMidi() const override                   { return false; }
    bool isMidiEffect() const override                   { return false; }
    double getTailLengthSeconds() const override         { return 0.0; }

    int getNumPrograms() override                        { return 1; }
    int getCurrentProgram() override                     { return 0; }
    void setCurrentProgram (int) override                {}
    const juce::String getProgramName (int) override     { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    //==============================================================================
    // Message-thread API used by the editor.
    Mode getMode() const;
    void setMode (Mode);

    void toggleCapture();
    CaptureState getCaptureState() const noexcept        { return (CaptureState) captureState.load(); }
    int getCaptureLength() const noexcept                { return captureLength.load(); }
    const juce::AudioBuffer<float>& getCaptureBuffer() const noexcept { return captureBuffer; }
    double getCaptureSampleRate() const noexcept         { return currentSampleRate; }
    double getCaptureStartPpq() const noexcept           { return captureStartPpq.load(); }

    juce::Range<int> getSelection() const noexcept       { return { selStart.load(), selEnd.load() }; }
    void setSelection (juce::Range<int>);
    void detectWordAt (int samplePosition);

    void play (PlaySource);
    void stopPlayback()                                  { playSource.store ((int) PlaySource::none); }
    PlaySource getPlaySource() const noexcept            { return (PlaySource) playSource.load(); }
    int getPlayPosition() const noexcept                 { return playPos.load(); }

    // Re-renders the result if anything changed. Cheap no-op otherwise.
    void renderIfNeeded();
    bool hasResult() const noexcept                      { return resultLength.load() > 0; }
    int getResultLeadIn() const noexcept                 { return resultLeadIn.load(); }
    int getResultLength() const noexcept                 { return resultLength.load(); }
    int getPreviewLength() const noexcept                { return previewBuffer.getNumSamples(); }

    // Writes the current result to ~/Music/SauceVox FX and returns the file. The WAV holds only the
    // effect (no original word), ending where the word starts unless a tail keeps it ringing.
    juce::File exportResult();

    double getEffectiveBpm() const;
    bool hostProvidesTempo() const noexcept              { return hostHasTempo.load(); }
    int getTimeSigNumerator() const noexcept             { return timeSigNum.load(); }
    int getTimeSigDenominator() const noexcept           { return timeSigDen.load(); }
    double getSamplesPerBeat() const;

    // Song position (in quarter notes) where the exported file should start, if known.
    std::optional<double> getDropPositionPpq() const;
    juce::String describeDropPosition() const;

    juce::AudioProcessorValueTreeState apvts;
    PresetManager presets { apvts };

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void parameterChanged (const juce::String&, float) override  { renderDirty = true; }
    float param (const char* id) const                           { return apvts.getRawParameterValue (id)->load(); }
    double noteLengthInBeats (const char* choiceId, bool stutterRates) const;
    juce::AudioBuffer<float> copySelectedWord() const;

    double currentSampleRate = 44100.0;

    // Capture (audio thread writes, message thread reads up to captureLength).
    juce::AudioBuffer<float> captureBuffer;
    std::atomic<int> captureState { (int) CaptureState::idle };
    std::atomic<int> captureLength { 0 };
    std::atomic<double> captureStartPpq { -1.0 };
    std::atomic<bool> captureFinished { false };
    std::atomic<int> selStart { 0 }, selEnd { 0 };

    // Transport info from host.
    std::atomic<double> hostBpm { 120.0 };
    std::atomic<bool> hostHasTempo { false };
    std::atomic<int> timeSigNum { 4 }, timeSigDen { 4 };

    // Playback of the word or the rendered result, swapped under a spin lock
    // that the audio thread only ever try-locks.
    juce::SpinLock playLock;
    juce::AudioBuffer<float> resultBuffer, previewBuffer, wordBuffer;
    std::atomic<int> resultLength { 0 }, resultLeadIn { 0 };
    std::atomic<int> playSource { (int) PlaySource::none };
    std::atomic<int> playPos { 0 };

    std::atomic<bool> renderDirty { true };
    int exportCounter = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BackVoxProcessor)
};
