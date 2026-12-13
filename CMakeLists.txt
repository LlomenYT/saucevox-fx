cmake_minimum_required(VERSION 3.22)

set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Minimum macOS version")
set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "Universal binary")

project(SauceVoxFX VERSION 1.2.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_subdirectory(JUCE)

juce_add_plugin(SauceVoxFX
    COMPANY_NAME "skinboy.pro"
    COMPANY_WEBSITE "https://skinboy.pro"
    BUNDLE_ID "pro.skinboy.saucevoxfx"
    PLUGIN_MANUFACTURER_CODE Skbp
    PLUGIN_CODE Svfx
    FORMATS VST3 AU Standalone
    PRODUCT_NAME "SauceVox FX"
    DESCRIPTION "Vocal backverb and stutter generator"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    VST3_CATEGORIES Fx Reverb
    AU_MAIN_TYPE kAudioUnitType_Effect
    COPY_PLUGIN_AFTER_BUILD TRUE)

target_sources(SauceVoxFX PRIVATE
    Source/DSP.cpp
    Source/Presets.cpp
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp)

target_compile_definitions(SauceVoxFX PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(SauceVoxFX
    PRIVATE
        juce::juce_audio_utils
        juce::juce_audio_formats
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# Offline test harness: renders both modes, checks zero latency and snapshots the UI.
option(SAUCEVOX_BUILD_TESTS "Build the SauceVox FX test harness" ON)
if(SAUCEVOX_BUILD_TESTS)
    juce_add_console_app(SauceVoxTests PRODUCT_NAME "SauceVoxTests")
    target_sources(SauceVoxTests PRIVATE
        Tests/TestMain.cpp
        Source/DSP.cpp
        Source/Presets.cpp
        Source/PluginProcessor.cpp
        Source/PluginEditor.cpp)
    target_include_directories(SauceVoxTests PRIVATE Source)
    target_compile_definitions(SauceVoxTests PRIVATE
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JucePlugin_Name="SauceVox FX"
        JucePlugin_VersionString="1.2.0"
        JucePlugin_IsSynth=0
        JucePlugin_WantsMidiInput=0
        JucePlugin_ProducesMidiOutput=0
        JucePlugin_IsMidiEffect=0
        JUCE_MODAL_LOOPS_PERMITTED=1)
    target_link_libraries(SauceVoxTests PRIVATE
        juce::juce_audio_utils
        juce::juce_audio_formats
        juce::juce_recommended_config_flags)
endif()
