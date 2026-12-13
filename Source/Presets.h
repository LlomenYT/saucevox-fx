#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

// Factory presets live in code; user presets are XML files in
// ~/Documents/skinboy.pro/SauceVox FX/Presets/<Mode>/.
class PresetManager
{
public:
    struct Preset
    {
        juce::String name;
        int mode = 0;          // 0 backverb, 1 stutter
        bool factory = true;
        juce::File file;
    };

    static constexpr auto fileExtension = ".svxpreset";

    explicit PresetManager (juce::AudioProcessorValueTreeState&);

    static juce::File getUserFolder();
    static juce::File getUserFolder (int mode);
    static void overrideUserFolder (const juce::File&);   // used by the test harness

    std::vector<Preset> getPresets (int mode) const;
    void load (const Preset&);
    juce::File save (const juce::String& name, int mode);
    void step (int delta, int mode);

    juce::String getCurrentName() const;

private:
    void resetToDefaults();
    void setValue (const juce::String& paramId, float value);
    void setCurrentName (const juce::String&);
    static bool isGlobal (const juce::String& paramId);

    juce::AudioProcessorValueTreeState& apvts;
};
