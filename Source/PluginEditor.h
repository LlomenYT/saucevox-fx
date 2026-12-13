#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_extra/juce_gui_extra.h>
#include "PluginProcessor.h"

namespace ui
{
    namespace colours
    {
        const juce::Colour background  { 0xff0d0d13 };
        const juce::Colour panel       { 0xff15151e };
        const juce::Colour panelBorder { 0xff262635 };
        const juce::Colour knobBody    { 0xff09090d };
        const juce::Colour track       { 0xff2a2a3a };
        const juce::Colour text        { 0xffe9e9f2 };
        const juce::Colour textDim     { 0xff8a8aa3 };
        const juce::Colour record      { 0xffff4d5e };
        const juce::Colour backverb    { 0xff9d8bff };
        const juce::Colour stutter     { 0xff3fd6ec };
    }

    juce::Font font (float height, bool bold = false, float kerning = 0.0f);

    class LookAndFeel : public juce::LookAndFeel_V4
    {
    public:
        LookAndFeel();
        void setAccent (juce::Colour);
        juce::Colour accent = colours::backverb;

        void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos,
                               float startAngle, float endAngle, juce::Slider&) override;
        void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool highlighted, bool down) override;
        void drawComboBox (juce::Graphics&, int w, int h, bool down, int, int, int, int, juce::ComboBox&) override;
        void positionComboBoxText (juce::ComboBox&, juce::Label&) override;
        juce::Font getComboBoxFont (juce::ComboBox&) override       { return font (14.0f, true); }
        juce::Font getPopupMenuFont() override                       { return font (14.0f); }
        void drawPopupMenuBackground (juce::Graphics&, int w, int h) override;
        void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool highlighted, bool down) override;
        juce::Font getTextButtonFont (juce::TextButton&, int) override { return font (12.5f, true, 0.15f); }
    };

    // Rotary knob with the name above and the value below, Valhalla style.
    class Knob : public juce::Component
    {
    public:
        Knob (juce::AudioProcessorValueTreeState&, const juce::String& paramId, const juce::String& name, bool big = false);
        void paint (juce::Graphics&) override;
        void resized() override;

    private:
        juce::Slider slider;
        juce::RangedAudioParameter* parameter;
        juce::String name;
        bool big;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
    };

    class Choice : public juce::Component
    {
    public:
        Choice (juce::AudioProcessorValueTreeState&, const juce::String& paramId, const juce::String& name);
        void paint (juce::Graphics&) override;
        void resized() override;

    private:
        juce::ComboBox box;
        juce::String name;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> attachment;
    };

    // Pill switch; optionally with a caption so it can sit in a control row.
    class Switch : public juce::Component
    {
    public:
        Switch (juce::AudioProcessorValueTreeState&, const juce::String& paramId, const juce::String& caption = {});
        void paint (juce::Graphics&) override;
        void resized() override;

    private:
        juce::ToggleButton button;
        juce::String caption;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> attachment;
    };

    class ActionButton : public juce::Button
    {
    public:
        enum class Icon { record, play, speaker, download };

        ActionButton (const juce::String& label, const juce::String& subtitle, Icon);
        void paintButton (juce::Graphics&, bool highlighted, bool down) override;

        juce::String label, subtitle;
        Icon icon;
        bool primary = false, active = false, blinking = false;
        juce::Colour activeColour = colours::backverb;
    };

    class DragButton : public ActionButton
    {
    public:
        DragButton();
        void mouseDown (const juce::MouseEvent&) override;
        void mouseDrag (const juce::MouseEvent&) override;
        bool wasDragged() const noexcept { return dragStarted; }

        std::function<juce::File()> createFile;
        std::function<void (const juce::File&)> onDragStarted;

    private:
        bool dragStarted = false;
    };

    class ModeSwitch : public juce::Component
    {
    public:
        explicit ModeSwitch (BackVoxProcessor&);
        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;

    private:
        BackVoxProcessor& vox;
    };

    // Tempo readout. Drag to set a manual tempo, double-click to return to host sync.
    class TempoBox : public juce::Component
    {
    public:
        explicit TempoBox (BackVoxProcessor&);
        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseDrag (const juce::MouseEvent&) override;
        void mouseDoubleClick (const juce::MouseEvent&) override;

    private:
        BackVoxProcessor& vox;
        float dragStartBpm = 120.0f;
    };

    // Preset browser: < [name] > SAVE. Clicking the name opens the full list.
    class PresetBar : public juce::Component
    {
    public:
        explicit PresetBar (BackVoxProcessor&);
        void paint (juce::Graphics&) override;
        void resized() override;
        void mouseDown (const juce::MouseEvent&) override;

        std::function<void()> onSaveRequested;

    private:
        void showMenu();

        BackVoxProcessor& vox;
        juce::Rectangle<int> prevArea, nameArea, nextArea, saveArea;
    };

    // Inline "save preset" panel; avoids native pop-up windows, which some hosts handle badly.
    class SavePresetOverlay : public juce::Component
    {
    public:
        explicit SavePresetOverlay (BackVoxProcessor&);
        void show();
        void paint (juce::Graphics&) override;
        void resized() override;

        std::function<void (const juce::File&)> onSaved;

    private:
        void commit();
        juce::Rectangle<int> panelBounds() const;

        BackVoxProcessor& vox;
        juce::TextEditor nameEditor;
        juce::TextButton saveButton { "SAVE" }, cancelButton { "CANCEL" };
    };

    class WaveformView : public juce::Component
    {
    public:
        explicit WaveformView (BackVoxProcessor&);
        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseDrag (const juce::MouseEvent&) override;
        void mouseUp (const juce::MouseEvent&) override;
        void mouseDoubleClick (const juce::MouseEvent&) override;
        void mouseMove (const juce::MouseEvent&) override;

    private:
        enum class DragMode { none, start, end, create };

        juce::Rectangle<float> waveArea() const;
        int visibleSamples() const;
        float sampleToX (double sample) const;
        int xToSample (float x) const;
        void rebuildPeaks();

        BackVoxProcessor& vox;
        std::vector<std::pair<float, float>> peaks;
        int peaksForLength = -1, peaksForWidth = -1;
        DragMode dragMode = DragMode::none;
        int anchorSample = 0;
    };
}

//==============================================================================
class BackVoxEditor : public juce::AudioProcessorEditor,
                      private juce::Timer
{
public:
    explicit BackVoxEditor (BackVoxProcessor&);
    ~BackVoxEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    struct Section
    {
        juce::Rectangle<int> bounds;
        juce::String title;
    };

    void timerCallback() override;
    void updateMode();
    void layoutRow (juce::Rectangle<int> area, std::initializer_list<juce::Component*> items);
    juce::Rectangle<int> addSection (juce::Rectangle<int> bounds, const juce::String& title, juce::Component* headerSwitch = nullptr);
    void showStatus (const juce::String&);
    juce::String sourceDescription() const;

    BackVoxProcessor& vox;
    ui::LookAndFeel lnf;

    ui::ModeSwitch modeSwitch { vox };
    ui::PresetBar presetBar { vox };
    ui::TempoBox tempoBox { vox };
    ui::WaveformView waveform { vox };

    ui::ActionButton captureButton { "CAPTURE", "Record from your DAW", ui::ActionButton::Icon::record };
    ui::ActionButton playWordButton { "PLAY WORD", "Hear the selection", ui::ActionButton::Icon::speaker };
    ui::ActionButton previewButton { "PREVIEW", "Listen to result", ui::ActionButton::Icon::play };
    ui::DragButton dragButton;

    // Backverb page
    ui::Knob bvWet, bvDry, bvTail, bvDecay, bvSize, bvPredelay, bvWidth, bvDiff, bvLowCut, bvHighCut, bvModRate, bvModDepth,
             bvPanFrom, bvPanTo;
    ui::Choice bvLength;
    ui::Switch bvChoke;

    // Stutter page
    ui::Choice stRepeats, stRate, stPanMode;
    ui::Knob stGate, stTrim, stFadeIn, stPan, stPitch;
    ui::Switch stChOn, stPhOn, stBvOn;
    ui::Knob stChDepth, stChMix, stPhTone, stPhMix, stBvSize, stBvMix;

    ui::Knob output;
    ui::SavePresetOverlay saveOverlay { vox };

    std::vector<Section> sections;
    std::vector<juce::Component*> backverbControls, stutterControls;

    BackVoxProcessor::Mode shownMode { BackVoxProcessor::Mode::backverb };
    juce::String status;
    juce::uint32 statusTime = 0;
    juce::String lastFooter, lastSource;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BackVoxEditor)
};
