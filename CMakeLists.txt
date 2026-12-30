cmake_minimum_required(VERSION 3.22)

# Universal binary on macOS (Apple Silicon + Intel) unless overridden:
#   cmake -B build -DCMAKE_OSX_ARCHITECTURES=arm64   # native only, faster
if(APPLE AND NOT DEFINED CMAKE_OSX_ARCHITECTURES)
    set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "macOS architectures")
endif()
if(APPLE AND NOT DEFINED CMAKE_OSX_DEPLOYMENT_TARGET)
    set(CMAKE_OSX_DEPLOYMENT_TARGET "10.13" CACHE STRING "Minimum macOS version")
endif()

project(EitiFormant VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Static MSVC runtime on Windows so the .vst3 needs no VC++ redistributable:
if(MSVC)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

# AU is macOS-only; Windows (and Linux) build VST3 only:
if(APPLE)
    set(EITI_PLUGIN_FORMATS VST3 AU)
else()
    set(EITI_PLUGIN_FORMATS VST3)
endif()

include(FetchContent)
FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 8.0.4
    GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)

juce_add_plugin(EitiFormant
    COMPANY_NAME "EITI"
    COMPANY_WEBSITE "https://eitibeats.netlify.app"
    PLUGIN_MANUFACTURER_CODE Eiti
    PLUGIN_CODE Efm1
    FORMATS ${EITI_PLUGIN_FORMATS}
    PRODUCT_NAME "EITI Formant"
    BUNDLE_ID com.eiti.formant
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Fx
    AU_MAIN_TYPE kAudioUnitType_Effect)

juce_add_binary_data(EitiFormantData SOURCES
    Assets/background.jpg
    Assets/knob-fixed.png
    Assets/knob-rotor.png)

target_sources(EitiFormant PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp)

target_compile_definitions(EitiFormant PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(EitiFormant
    PRIVATE
        juce::juce_audio_utils
        EitiFormantData
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)
