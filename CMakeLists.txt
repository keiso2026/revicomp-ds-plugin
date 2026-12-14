cmake_minimum_required(VERSION 3.22)
set(CMAKE_OSX_DEPLOYMENT_TARGET "10.13" CACHE STRING "Minimum macOS version")
project(ReviCompDS VERSION 1.0.0)
include(FetchContent)
FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.10 GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)
juce_add_plugin(ReviCompDS
    COMPANY_NAME "keiso"
    COMPANY_COPYRIGHT "Copyright (c) 2026 keiso"
    BUNDLE_ID "com.keiso.revicompds"
    PLUGIN_MANUFACTURER_CODE Keis
    PLUGIN_CODE RCDS
    FORMATS VST3 AU Standalone
    PRODUCT_NAME "ReviComp DS"
    DESCRIPTION "Versatile compressor with switched ratios incl. Crush and a 10:1 opto-style mode, Dist 2 / Dist 3 colour, detector Audio HP and Band Emphasis, Aggressive curve"
    IS_SYNTH FALSE NEEDS_MIDI_INPUT FALSE NEEDS_MIDI_OUTPUT FALSE IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Fx Dynamics
    AU_MAIN_TYPE kAudioUnitType_Effect)
juce_generate_juce_header(ReviCompDS)
target_sources(ReviCompDS PRIVATE Source/PluginProcessor.cpp Source/PluginEditor.cpp Source/ParameterSnapshot.h Source/CompDSDSP.h)
target_compile_definitions(ReviCompDS PUBLIC JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0)
target_link_libraries(ReviCompDS PRIVATE juce::juce_audio_utils juce::juce_audio_processors juce::juce_dsp juce::juce_gui_basics PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)
option(REVICOMPDS_BUILD_TESTS "Build the ReviComp DS DSP test harness" OFF)
if(REVICOMPDS_BUILD_TESTS)
    juce_add_console_app(ReviCompDSTest PRODUCT_NAME "ReviCompDSTest" VERSION 1.0.0)
    juce_generate_juce_header(ReviCompDSTest)
    target_sources(ReviCompDSTest PRIVATE Test/TestMain.cpp Source/PluginProcessor.cpp Source/PluginEditor.cpp Source/ParameterSnapshot.h Source/CompDSDSP.h)
    target_compile_definitions(ReviCompDSTest PRIVATE JUCE_MODAL_LOOPS_PERMITTED=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JucePlugin_Name="ReviComp DS" JucePlugin_Desc="Versatile compressor" JucePlugin_Manufacturer="keiso" JucePlugin_ManufacturerCode=0x4b656973 JucePlugin_PluginCode=0x52434453 JucePlugin_VersionString="1.0.0")
    target_link_libraries(ReviCompDSTest PRIVATE juce::juce_audio_utils juce::juce_audio_processors juce::juce_dsp juce::juce_gui_basics PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
endif()
