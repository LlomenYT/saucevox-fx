#include "Presets.h"
#include "PluginProcessor.h"

namespace
{
    struct FactoryPreset
    {
        const char* name;
        int mode;
        std::vector<std::pair<const char*, float>> values; // plain values; choice params use their index
    };

    // Swell lengths: 0 1/16, 1 1/8, 2 1/4, 3 1/2, 4 1 Bar, 5 2 Bars, 6 4 Bars
    // Rates: 0 1/4, 1 1/8, 2 1/8T, 3 1/16, 4 1/16T, 5 1/32, 6 1/32T, 7 1/64. Repeats: index = count - 1.
    const std::vector<FactoryPreset>& factoryPresets()
    {
        using namespace ParamIDs;
        static const std::vector<FactoryPreset> list
        {
        { "Classic Swell", 0, {} },
        { "Trap Long Tail", 0, { { bvDecay, 12.0f }, { bvSize, 0.95f }, { bvLength, 4 }, { bvTail, 0.7f }, { bvWet, 0.9f },
                                 { bvHighCut, 7000.0f }, { bvLowCut, 180.0f }, { bvModDepth, 0.5f } } },
        { "Swell L > R", 0, { { bvPanFrom, -1.0f }, { bvPanTo, 1.0f }, { bvLength, 3 }, { bvDecay, 5.0f }, { bvWidth, 0.6f } } },
        { "Wide R > L Wash", 0, { { bvPanFrom, 1.0f }, { bvPanTo, -1.0f }, { bvLength, 4 }, { bvDecay, 7.0f }, { bvTail, 0.35f },
                                  { bvWidth, 1.0f }, { bvSize, 0.85f } } },
        { "Drill Dark Swell", 0, { { bvDecay, 6.0f }, { bvSize, 0.8f }, { bvHighCut, 3500.0f }, { bvLowCut, 250.0f },
                                   { bvLength, 2 }, { bvPredelay, 40.0f }, { bvWet, 0.85f } } },
        { "Ghost Choir", 0, { { bvDecay, 16.0f }, { bvSize, 1.0f }, { bvModDepth, 0.9f }, { bvModRate, 1.4f }, { bvLength, 5 },
                              { bvWet, 1.0f }, { bvDry, 0.75f }, { bvDiff, 0.95f }, { bvTail, 0.5f } } },
        { "Tight Pre-Word", 0, { { bvLength, 1 }, { bvDecay, 1.2f }, { bvSize, 0.35f }, { bvWet, 0.7f }, { bvHighCut, 12000.0f } } },
        { "Snap 1/16 Flick", 0, { { bvLength, 0 }, { bvDecay, 0.6f }, { bvSize, 0.25f }, { bvWet, 0.65f }, { bvDiff, 0.5f },
                                  { bvHighCut, 14000.0f }, { bvLowCut, 300.0f } } },
        { "Quarter Suck", 0, { { bvLength, 2 }, { bvDecay, 2.5f }, { bvSize, 0.5f }, { bvWet, 0.8f }, { bvHighCut, 10000.0f } } },
        { "Pop Air Riser", 0, { { bvLength, 4 }, { bvDecay, 4.0f }, { bvSize, 0.75f }, { bvLowCut, 900.0f }, { bvHighCut, 18000.0f },
                                { bvWidth, 1.0f }, { bvWet, 0.75f } } },
        { "Cathedral 2 Bars", 0, { { bvLength, 5 }, { bvDecay, 14.0f }, { bvSize, 1.0f }, { bvPredelay, 120.0f }, { bvDiff, 0.9f },
                                   { bvHighCut, 8000.0f }, { bvWet, 0.9f } } },
        { "Shoegaze Wall", 0, { { bvLength, 6 }, { bvDecay, 20.0f }, { bvSize, 1.0f }, { bvDiff, 1.0f }, { bvModDepth, 0.7f },
                                { bvModRate, 0.3f }, { bvTail, 0.6f }, { bvWet, 1.0f }, { bvHighCut, 6500.0f } } },
        { "Lo-Fi Tape Swell", 0, { { bvLength, 3 }, { bvDecay, 4.5f }, { bvSize, 0.6f }, { bvLowCut, 400.0f }, { bvHighCut, 2800.0f },
                                   { bvModDepth, 0.85f }, { bvModRate, 3.5f }, { bvWidth, 0.5f } } },
        { "Mono Center Swell", 0, { { bvLength, 3 }, { bvDecay, 3.5f }, { bvWidth, 0.05f }, { bvSize, 0.6f }, { bvWet, 0.85f } } },
        { "Slow Pan Wander", 0, { { bvLength, 6 }, { bvDecay, 9.0f }, { bvSize, 0.9f }, { bvPanFrom, -0.7f }, { bvPanTo, 0.7f },
                                  { bvModDepth, 0.6f }, { bvModRate, 0.2f } } },
        { "Bleed Into Word", 0, { { bvChoke, 0 }, { bvLength, 3 }, { bvDecay, 5.0f }, { bvSize, 0.8f }, { bvTail, 0.25f },
                                  { bvWet, 0.8f } } },
        { "Ambient Pad Tail", 0, { { bvLength, 5 }, { bvDecay, 18.0f }, { bvSize, 0.95f }, { bvModDepth, 0.6f }, { bvHighCut, 6000.0f },
                                   { bvTail, 0.8f }, { bvDiff, 0.95f } } },
        { "Hall Pre-Delay Kick", 0, { { bvLength, 3 }, { bvDecay, 6.0f }, { bvSize, 0.85f }, { bvPredelay, 250.0f }, { bvLowCut, 200.0f } } },
        { "Dark Drill Bar", 0, { { bvLength, 4 }, { bvDecay, 9.0f }, { bvSize, 0.9f }, { bvHighCut, 2500.0f }, { bvLowCut, 300.0f },
                                 { bvPredelay, 60.0f }, { bvWet, 0.95f }, { bvPanFrom, 0.4f }, { bvPanTo, -0.4f } } },

        { "Classic 1/32", 1, {} },
        { "Trap Triplet Roll", 1, { { stRate, 4 }, { stRepeats, 5 }, { stFadeIn, 0.8f }, { stGate, 0.8f } } },
        { "Pan Sweep L > R", 1, { { stPanMode, 1 }, { stPan, 1.0f }, { stRepeats, 7 }, { stRate, 5 }, { stFadeIn, 0.4f } } },
        { "Chopped Trim", 1, { { stGate, 0.5f }, { stTrim, 0.8f }, { stRepeats, 7 }, { stRate, 3 }, { stFadeIn, 0.2f } } },
        { "Phone Drill", 1, { { stPhOn, 1 }, { stPhTone, 0.35f }, { stPhMix, 0.85f }, { stRepeats, 3 }, { stRate, 3 },
                              { stFadeIn, 0.6f }, { stPan, 0.5f } } },
        { "Pitch Riser", 1, { { stPitch, 12.0f }, { stRepeats, 15 }, { stRate, 7 }, { stFadeIn, 1.0f }, { stTrim, 0.3f } } },
        { "Backverb Stutter", 1, { { stBvOn, 1 }, { stBvSize, 0.8f }, { stBvMix, 0.75f }, { stChOn, 1 }, { stChDepth, 0.4f },
                                   { stChMix, 0.4f }, { stRepeats, 5 }, { stRate, 5 }, { stPanMode, 2 }, { stPan, 0.8f } } },
        };
        return list;
    }

    juce::File& folderOverride()
    {
        static juce::File f;
        return f;
    }

    const char* modeFolderName (int mode)   { return mode == 0 ? "Backverb" : "Stutter"; }
}

//==============================================================================
PresetManager::PresetManager (juce::AudioProcessorValueTreeState& state) : apvts (state) {}

juce::File PresetManager::getUserFolder()
{
    if (folderOverride() != juce::File())
        return folderOverride();

    return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory)
               .getChildFile ("skinboy.pro").getChildFile ("SauceVox FX").getChildFile ("Presets");
}

juce::File PresetManager::getUserFolder (int mode)
{
    return getUserFolder().getChildFile (modeFolderName (mode));
}

void PresetManager::overrideUserFolder (const juce::File& f)
{
    folderOverride() = f;
}

bool PresetManager::isGlobal (const juce::String& id)
{
    // Tempo settings belong to the session, not to a sound.
    return id == ParamIDs::sync || id == ParamIDs::bpm;
}

std::vector<PresetManager::Preset> PresetManager::getPresets (int mode) const
{
    std::vector<Preset> list;
    for (const auto& f : factoryPresets())
        if (f.mode == mode)
            list.push_back ({ f.name, mode, true, {} });

    auto files = getUserFolder (mode).findChildFiles (juce::File::findFiles, false, juce::String ("*") + fileExtension);
    files.sort();
    for (const auto& file : files)
        list.push_back ({ file.getFileNameWithoutExtension(), mode, false, file });

    return list;
}

void PresetManager::setValue (const juce::String& id, float value)
{
    if (auto* p = apvts.getParameter (id))
        p->setValueNotifyingHost (p->convertTo0to1 (value));
}

void PresetManager::resetToDefaults()
{
    for (auto* p : apvts.processor.getParameters())
        if (auto* withId = dynamic_cast<juce::RangedAudioParameter*> (p))
            if (! isGlobal (withId->paramID))
                withId->setValueNotifyingHost (withId->getDefaultValue());
}

void PresetManager::load (const Preset& preset)
{
    if (preset.factory)
    {
        for (const auto& f : factoryPresets())
        {
            if (preset.name != f.name || f.mode != preset.mode)
                continue;

            resetToDefaults();
            setValue (ParamIDs::mode, (float) f.mode);
            for (const auto& [id, value] : f.values)
                setValue (id, value);
            setCurrentName (f.name);
            return;
        }
        return;
    }

    const auto xml = juce::XmlDocument::parse (preset.file);
    if (xml == nullptr || ! xml->hasTagName ("SauceVoxPreset"))
        return;

    resetToDefaults();
    for (auto* child : xml->getChildWithTagNameIterator ("PARAM"))
    {
        const auto id = child->getStringAttribute ("id");
        if (! isGlobal (id))
            setValue (id, (float) child->getDoubleAttribute ("value"));
    }
    setCurrentName (preset.name);
}

juce::File PresetManager::save (const juce::String& rawName, int mode)
{
    const auto name = juce::File::createLegalFileName (rawName.trim());
    if (name.isEmpty())
        return {};

    auto folder = getUserFolder (mode);
    if (! folder.createDirectory())
        return {};

    juce::XmlElement xml ("SauceVoxPreset");
    xml.setAttribute ("name", name);
    xml.setAttribute ("mode", modeFolderName (mode));

    for (auto* p : apvts.processor.getParameters())
    {
        if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (p))
        {
            if (isGlobal (ranged->paramID))
                continue;

            auto* e = xml.createNewChildElement ("PARAM");
            e->setAttribute ("id", ranged->paramID);
            e->setAttribute ("value", ranged->convertFrom0to1 (ranged->getValue()));
        }
    }

    auto file = folder.getChildFile (name + fileExtension);
    if (! xml.writeTo (file))
        return {};

    setCurrentName (name);
    return file;
}

void PresetManager::step (int delta, int mode)
{
    const auto list = getPresets (mode);
    if (list.empty())
        return;

    int index = -1;
    for (int i = 0; i < (int) list.size(); ++i)
        if (list[(size_t) i].name == getCurrentName())
            index = i;

    const int n = (int) list.size();
    index = index < 0 ? (delta > 0 ? 0 : n - 1) : ((index + delta) % n + n) % n;
    load (list[(size_t) index]);
}

juce::String PresetManager::getCurrentName() const
{
    return apvts.state.getProperty ("preset", "Init").toString();
}

void PresetManager::setCurrentName (const juce::String& name)
{
    apvts.state.setProperty ("preset", name, nullptr);
}
