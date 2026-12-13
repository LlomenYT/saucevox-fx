// Offline test harness for SauceVox FX: drives the processor like a host would,
// checks zero latency / transparency, renders both modes and snapshots the UI.
#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <juce_audio_formats/juce_audio_formats.h>

namespace
{
    int failures = 0;

    void check (bool ok, const juce::String& what)
    {
        std::cout << (ok ? "  [ OK ] " : "  [FAIL] ") << what << std::endl;
        if (! ok) ++failures;
    }

    struct MockPlayHead : juce::AudioPlayHead
    {
        bool playing = true;
        double ppq = 0.0;

        juce::Optional<PositionInfo> getPosition() const override
        {
            PositionInfo info;
            info.setBpm (120.0);
            info.setTimeSignature (TimeSignature { 4, 4 });
            info.setIsPlaying (playing);
            info.setPpqPosition (ppq);
            return info;
        }
    };

    // Three sung "words" with a harmonic voice-like tone.
    juce::AudioBuffer<float> makeVocal (double sr, double seconds)
    {
        juce::AudioBuffer<float> b (2, (int) (sr * seconds));
        b.clear();
        const std::pair<double, double> words[] = { { 0.5, 0.8 }, { 1.2, 1.6 }, { 2.0, 2.3 } };
        juce::Random rng (1);

        for (int i = 0; i < b.getNumSamples(); ++i)
        {
            const double t = i / sr;
            float v = 0.0f;
            for (auto [s, e] : words)
            {
                if (t < s || t > e) continue;
                const double env = juce::jmin (1.0, (t - s) / 0.02) * juce::jmin (1.0, (e - t) / 0.04);
                const double f0 = 220.0 * (1.0 + 0.01 * std::sin (2.0 * juce::MathConstants<double>::pi * 5.0 * t));
                for (int h = 1; h <= 6; ++h)
                    v += (float) (env * 0.5 / h * std::sin (2.0 * juce::MathConstants<double>::pi * f0 * h * t));
            }
            v += (rng.nextFloat() - 0.5f) * 1.0e-4f;
            b.setSample (0, i, v);
            b.setSample (1, i, v * 0.9f);
        }
        return b;
    }

    float rms (const juce::AudioBuffer<float>& b, int start, int len)
    {
        return b.getRMSLevel (0, start, len);
    }

    bool allFinite (const juce::AudioBuffer<float>& b)
    {
        for (int ch = 0; ch < b.getNumChannels(); ++ch)
            for (int i = 0; i < b.getNumSamples(); ++i)
                if (! std::isfinite (b.getSample (ch, i))) return false;
        return true;
    }

    void runHost (BackVoxProcessor& p, MockPlayHead& ph, const juce::AudioBuffer<float>& src, int block,
                  juce::AudioBuffer<float>* out = nullptr)
    {
        juce::MidiBuffer midi;
        juce::AudioBuffer<float> io (2, block);
        if (out) out->setSize (2, src.getNumSamples());

        for (int pos = 0; pos < src.getNumSamples(); pos += block)
        {
            const int n = juce::jmin (block, src.getNumSamples() - pos);
            io.setSize (2, n, false, false, true);
            for (int ch = 0; ch < 2; ++ch) io.copyFrom (ch, 0, src, ch, pos, n);
            p.processBlock (io, midi);
            if (out) for (int ch = 0; ch < 2; ++ch) out->copyFrom (ch, pos, io, ch, 0, n);
            ph.ppq += n / 48000.0 * 2.0; // 120 bpm
        }
    }

    void snapshot (juce::Component& c, const juce::File& file)
    {
        auto img = c.createComponentSnapshot (c.getLocalBounds(), true, 2.0f);
        file.deleteFile();
        juce::FileOutputStream os (file);
        juce::PNGImageFormat().writeImageToStream (img, os);
        std::cout << "  snapshot -> " << file.getFullPathName() << std::endl;
    }
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    const juce::File outDir = argc > 1 ? juce::File (argv[1]) : juce::File::getCurrentWorkingDirectory();
    outDir.createDirectory();

    PresetManager::overrideUserFolder (outDir.getChildFile ("UserPresets"));
    outDir.getChildFile ("UserPresets").deleteRecursively();

    const double sr = 48000.0;
    const int block = 512;
    BackVoxProcessor p;
    MockPlayHead ph;
    p.setPlayHead (&ph);
    p.setPlayConfigDetails (2, 2, sr, block);
    p.prepareToPlay (sr, block);

    std::cout << "Latency / transparency" << std::endl;
    check (p.getLatencySamples() == 0, "reported latency is 0 samples");

    auto vocal = makeVocal (sr, 3.0);
    juce::AudioBuffer<float> passOut;
    runHost (p, ph, vocal, block, &passOut);
    {
        bool identical = true;
        for (int ch = 0; ch < 2; ++ch)
            for (int i = 0; i < vocal.getNumSamples(); ++i)
                identical &= passOut.getSample (ch, i) == vocal.getSample (ch, i);
        check (identical, "idle pass-through is bit-identical (no delay, no colouring)");
    }

    std::cout << "Capture" << std::endl;
    ph.ppq = 16.0; // bar 5
    p.toggleCapture();
    check (p.getCaptureState() == BackVoxProcessor::CaptureState::armed, "capture arms");
    runHost (p, ph, vocal, block, &passOut);
    check (p.getCaptureState() == BackVoxProcessor::CaptureState::recording, "records while transport plays");
    {
        bool identical = true;
        for (int i = 0; i < vocal.getNumSamples(); ++i)
            identical &= passOut.getSample (0, i) == vocal.getSample (0, i);
        check (identical, "pass-through stays bit-identical while capturing");
    }
    ph.playing = false;
    juce::AudioBuffer<float> silence (2, block);
    silence.clear();
    runHost (p, ph, silence, block);
    check (p.getCaptureState() == BackVoxProcessor::CaptureState::idle, "stopping the transport finishes the capture");
    check (p.getCaptureLength() == vocal.getNumSamples(), "captured length matches (" + juce::String (p.getCaptureLength()) + ")");

    p.renderIfNeeded();
    auto sel = p.getSelection();
    std::cout << "  detected word: " << sel.getStart() / sr << " s .. " << sel.getEnd() / sr << " s" << std::endl;
    check (std::abs (sel.getStart() / sr - 0.5) < 0.03 && std::abs (sel.getEnd() / sr - 0.8) < 0.06, "auto word detection finds the first word");

    p.detectWordAt ((int) (1.4 * sr));
    sel = p.getSelection();
    check (std::abs (sel.getStart() / sr - 1.2) < 0.03 && std::abs (sel.getEnd() / sr - 1.6) < 0.06, "click detection finds the second word");
    p.detectWordAt (0);

    std::cout << "Backverb" << std::endl;
    p.setMode (BackVoxProcessor::Mode::backverb);
    auto t0 = juce::Time::getMillisecondCounterHiRes();
    p.renderIfNeeded();
    std::cout << "  render time " << juce::Time::getMillisecondCounterHiRes() - t0 << " ms" << std::endl;
    sel = p.getSelection();
    check (p.getResultLeadIn() == 48000, "1/2 swell at 120 bpm = 48000 samples lead-in");
    check (p.getResultLength() == p.getResultLeadIn(), "choked result is only the swell (ends on the word start)");
    check (p.getPreviewLength() == p.getResultLeadIn() + sel.getLength(), "preview = swell + word");
    {
        auto file = p.exportResult();
        check (file.existsAsFile(), "export writes a WAV");
        juce::AudioFormatManager fm;
        fm.registerBasicFormats();
        std::unique_ptr<juce::AudioFormatReader> reader (fm.createReaderFor (file));
        check (reader != nullptr && (int) reader->lengthInSamples == p.getResultLength() && reader->numChannels == 2,
               "WAV is stereo and has the right length");

        juce::AudioBuffer<float> res (2, (int) reader->lengthInSamples);
        reader->read (&res, 0, res.getNumSamples(), 0, true, true);
        reader.reset();
        const int lead = p.getResultLeadIn();
        const float early = rms (res, 0, lead / 4), late = rms (res, lead * 3 / 4, lead / 4);
        std::cout << "  swell rms first quarter " << early << ", last quarter " << late << std::endl;
        check (late > early * 2.0f && late > 0.005f, "swell builds up into the word");
        check (allFinite (res) && res.getMagnitude (0, res.getNumSamples()) <= 1.0f, "no NaN / no clipping");
        check (std::abs (res.getSample (0, lead - 1)) < 1.0e-3f && std::abs (res.getSample (1, lead - 1)) < 1.0e-3f,
               "swell is closed by the last sample (clean cut on the grid)");
        file.copyFileTo (outDir.getChildFile ("backverb_test.wav"));
        file.deleteFile();
        std::cout << "  drop position: " << p.describeDropPosition() << std::endl;
        check (p.describeDropPosition() == "Bar 4  Beat 4.00", "drop position: word at bar 5 beat 2, minus 2 beats of swell");
    }

    std::cout << "Preview playback" << std::endl;
    {
        p.play (BackVoxProcessor::PlaySource::result);
        ph.playing = false;
        juce::AudioBuffer<float> out;
        juce::AudioBuffer<float> zeros (2, p.getPreviewLength() + block * 2);
        zeros.clear();
        runHost (p, ph, zeros, block, &out);
        auto file = p.exportResult();
        juce::AudioFormatManager fm; fm.registerBasicFormats();
        std::unique_ptr<juce::AudioFormatReader> reader (fm.createReaderFor (file));
        juce::AudioBuffer<float> res (2, (int) reader->lengthInSamples);
        reader->read (&res, 0, res.getNumSamples(), 0, true, true);
        reader.reset(); file.deleteFile();
        float maxErr = 0.0f;
        for (int i = 0; i < res.getNumSamples(); ++i)
            maxErr = juce::jmax (maxErr, std::abs (out.getSample (0, i) - res.getSample (0, i)));
        check (maxErr < 1.0e-4f, "preview swell matches the rendered WAV (err " + juce::String (maxErr) + ")");
        check (rms (out, res.getNumSamples(), p.getSelection().getLength()) > 0.05f, "preview plays the dry word after the swell");
        check (p.getPlaySource() == BackVoxProcessor::PlaySource::none, "preview stops at the end");
    }

    std::cout << "Stutter" << std::endl;
    p.setMode (BackVoxProcessor::Mode::stutter);
    p.renderIfNeeded();
    check (p.getResultLeadIn() == 12000, "4 x 1/32 at 120 bpm = 12000 samples lead-in (" + juce::String (p.getResultLeadIn()) + ")");
    check (p.getResultLength() == p.getResultLeadIn(), "stutter WAV ends exactly where the word starts");
    {
        auto file = p.exportResult();
        file.copyFileTo (outDir.getChildFile ("stutter_test.wav"));
        file.deleteFile();
    }
    for (auto id : { ParamIDs::stChOn, ParamIDs::stPhOn, ParamIDs::stBvOn })
        p.apvts.getParameter (id)->setValueNotifyingHost (1.0f);
    t0 = juce::Time::getMillisecondCounterHiRes();
    p.renderIfNeeded();
    std::cout << "  render time (all fx) " << juce::Time::getMillisecondCounterHiRes() - t0 << " ms" << std::endl;
    check (p.getResultLeadIn() == 12000 + 24000, "backverb fx adds one beat of swell");
    {
        auto file = p.exportResult();
        juce::AudioFormatManager fm; fm.registerBasicFormats();
        std::unique_ptr<juce::AudioFormatReader> reader (fm.createReaderFor (file));
        juce::AudioBuffer<float> res (2, (int) reader->lengthInSamples);
        reader->read (&res, 0, res.getNumSamples(), 0, true, true);
        reader.reset();
        check (allFinite (res) && rms (res, 24000, 12000) > 0.01f, "stutter with chorus+phone+backverb renders audio");
        file.copyFileTo (outDir.getChildFile ("stutter_fx_test.wav"));
        file.deleteFile();
    }
    for (auto id : { ParamIDs::stChOn, ParamIDs::stPhOn, ParamIDs::stBvOn })
        p.apvts.getParameter (id)->setValueNotifyingHost (0.0f);

    std::cout << "Presets" << std::endl;
    {
        auto readResult = [&p]
        {
            auto file = p.exportResult();
            juce::AudioFormatManager fm; fm.registerBasicFormats();
            std::unique_ptr<juce::AudioFormatReader> reader (fm.createReaderFor (file));
            juce::AudioBuffer<float> res (2, (int) reader->lengthInSamples);
            reader->read (&res, 0, res.getNumSamples(), 0, true, true);
            reader.reset();
            file.deleteFile();
            return res;
        };
        auto findPreset = [&p] (int mode, const juce::String& name)
        {
            for (auto& pr : p.presets.getPresets (mode))
                if (pr.name == name) return pr;
            return PresetManager::Preset {};
        };
        auto value = [&p] (const char* id) { return p.apvts.getRawParameterValue (id)->load(); };

        check (p.presets.getPresets (0).size() == 19 && p.presets.getPresets (1).size() == 7, "19 backverb + 7 stutter factory presets");

        p.presets.load (findPreset (0, "Trap Long Tail"));
        p.renderIfNeeded();
        check (p.getMode() == BackVoxProcessor::Mode::backverb && std::abs (value (ParamIDs::bvDecay) - 12.0f) < 0.01f,
               "factory preset switches mode and sets values");
        const int wordLen = p.getSelection().getLength();
        check (p.getResultLeadIn() == 96000, "Trap Long Tail: 1 bar swell");
        check (p.getResultLength() > p.getResultLeadIn() + wordLen + (int) sr * 5, "Trap Long Tail: long forward tail after the word");
        {
            // Tail on, dry knob up: the WAV still must not contain the word itself.
            p.apvts.getParameter (ParamIDs::bvTail)->setValueNotifyingHost (0.0f);
            p.apvts.getParameter (ParamIDs::bvChoke)->setValueNotifyingHost (0.0f);
            p.apvts.getParameter (ParamIDs::bvWet)->setValueNotifyingHost (0.0f);
            p.renderIfNeeded();
            auto res = readResult();
            check (res.getMagnitude (0, res.getNumSamples()) < 1.0e-6f, "no dry word in the WAV, even with choke off");
            p.presets.load (findPreset (0, "Trap Long Tail"));
            p.renderIfNeeded();
        }
        {
            auto res = readResult();
            const int tailStart = p.getResultLeadIn() + wordLen + (int) sr;
            check (allFinite (res) && rms (res, tailStart, (int) sr) > 0.002f, "tail rings out after the word");
        }

        p.presets.load (findPreset (0, "Swell L > R"));
        p.renderIfNeeded();
        {
            auto res = readResult();
            const int lead = p.getResultLeadIn();
            const float startL = res.getRMSLevel (0, lead / 8, lead / 8), startR = res.getRMSLevel (1, lead / 8, lead / 8);
            const float endL = res.getRMSLevel (0, lead * 7 / 8, lead / 8), endR = res.getRMSLevel (1, lead * 7 / 8, lead / 8);
            std::cout << "  swell L/R start " << startL << "/" << startR << "  end " << endL << "/" << endR << std::endl;
            check (startL > startR * 2.0f && endR > endL * 2.0f, "Swell L > R moves the swell from left to right");
        }

        p.presets.load (findPreset (1, "Pan Sweep L > R"));
        p.renderIfNeeded();
        {
            auto res = readResult();
            const int step = 3000; // 1/32 at 120 bpm
            check (p.getResultLeadIn() == 8 * step, "Pan Sweep: 8 x 1/32");
            const float firstL = res.getRMSLevel (0, 0, step), firstR = res.getRMSLevel (1, 0, step);
            const float lastL = res.getRMSLevel (0, 7 * step, step), lastR = res.getRMSLevel (1, 7 * step, step);
            check (firstL > firstR * 3.0f && lastR > lastL * 3.0f, "stutter hits pan from left to right");
        }

        p.presets.load (findPreset (1, "Chopped Trim"));
        p.renderIfNeeded();
        {
            auto res = readResult();
            const int step = 6000; // 1/16
            const float head = res.getRMSLevel (0, step + 200, step / 6), end = res.getRMSLevel (0, step + step / 3, step / 6);
            check (head > end * 2.0f, "trim makes each hit decay (choppier stutter)");
        }

        for (auto* name : { "Pitch Riser", "Phone Drill", "Backverb Stutter", "Trap Triplet Roll", "Classic 1/32" })
        {
            p.presets.load (findPreset (1, name));
            p.renderIfNeeded();
            auto res = readResult();
            check (allFinite (res) && res.getMagnitude (0, res.getNumSamples()) <= 1.0f && rms (res, 0, p.getResultLeadIn()) > 0.005f,
                   juce::String ("stutter preset renders: ") + name);
        }
        for (const auto& preset : p.presets.getPresets (0))
        {
            const auto name = preset.name;
            p.presets.load (preset);
            p.renderIfNeeded();
            auto res = readResult();
            check (allFinite (res) && res.getMagnitude (0, res.getNumSamples()) <= 1.0f && rms (res, 0, p.getResultLeadIn()) > 0.001f,
                   juce::String ("backverb preset renders: ") + name);
        }

        // User presets.
        p.presets.load (findPreset (1, "Pitch Riser"));
        p.apvts.getParameter (ParamIDs::stGate)->setValueNotifyingHost (p.apvts.getParameter (ParamIDs::stGate)->convertTo0to1 (0.42f));
        auto saved = p.presets.save ("My Riser", 1);
        check (saved.existsAsFile() && saved.getParentDirectory().getFileName() == "Stutter", "user preset saved to Presets/Stutter");
        check (p.presets.getPresets (1).size() == 8 && p.presets.getPresets (1).back().name == "My Riser", "user preset appears in the list");
        p.presets.load (findPreset (0, "Classic Swell"));
        p.presets.load (findPreset (1, "My Riser"));
        check (p.getMode() == BackVoxProcessor::Mode::stutter && std::abs (value (ParamIDs::stGate) - 0.42f) < 0.01f
               && std::abs (value (ParamIDs::stPitch) - 12.0f) < 0.01f, "user preset restores its values");
        p.presets.step (1, 1);
        check (p.presets.getCurrentName() == "Classic 1/32", "next wraps around the list");
        p.presets.step (-1, 1);
        check (p.presets.getCurrentName() == "My Riser", "previous goes back");
        check (PresetManager::getUserFolder (1).getFullPathName().isNotEmpty(), "user folder resolves");

        p.presets.load (findPreset (1, "Classic 1/32"));
        p.renderIfNeeded();
    }

    std::cout << "State" << std::endl;
    {
        juce::MemoryBlock mb;
        p.getStateInformation (mb);
        BackVoxProcessor p2;
        p2.setStateInformation (mb.getData(), (int) mb.getSize());
        check (p2.getMode() == BackVoxProcessor::Mode::stutter, "mode survives save/load");
    }

    std::cout << "UI" << std::endl;
    {
        std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor());
        p.setMode (BackVoxProcessor::Mode::backverb);
        p.renderIfNeeded();
        juce::MessageManager::getInstance()->runDispatchLoopUntil (200);
        snapshot (*ed, outDir.getChildFile ("ui_backverb.png"));
        p.setMode (BackVoxProcessor::Mode::stutter);
        p.apvts.getParameter (ParamIDs::stBvOn)->setValueNotifyingHost (1.0f);
        juce::MessageManager::getInstance()->runDispatchLoopUntil (200);
        snapshot (*ed, outDir.getChildFile ("ui_stutter.png"));
        p.presets.load (PresetManager::Preset { "Swell L > R", 0, true, {} });
        juce::MessageManager::getInstance()->runDispatchLoopUntil (200);
        snapshot (*ed, outDir.getChildFile ("ui_backverb_preset.png"));
        if (auto* overlay = dynamic_cast<ui::SavePresetOverlay*> (ed->getChildComponent (ed->getNumChildComponents() - 1)))
        {
            overlay->show();
            snapshot (*ed, outDir.getChildFile ("ui_save.png"));
            overlay->setVisible (false);
        }
        p.apvts.getParameter (ParamIDs::stBvOn)->setValueNotifyingHost (0.0f);
        p.setMode (BackVoxProcessor::Mode::backverb);
        juce::MessageManager::getInstance()->runDispatchLoopUntil (100);
    }

    p.setPlayHead (nullptr);
    std::cout << (failures == 0 ? "\nALL TESTS PASSED" : "\nFAILURES: " + std::to_string (failures)) << std::endl;
    return failures == 0 ? 0 : 1;
}
