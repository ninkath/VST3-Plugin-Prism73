cmake_minimum_required(VERSION 3.22)

project(Prism73 VERSION 1.0.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Link the MSVC runtime statically, so the plugin works on PCs without the
# Visual C++ redistributable installed.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

# JUCE is downloaded automatically the first time CMake runs.
include(FetchContent)
FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG        9.0.7
    GIT_SHALLOW    TRUE)
FetchContent_MakeAvailable(JUCE)

juce_add_plugin(Prism73
    COMPANY_NAME                "Homebrew"
    PLUGIN_MANUFACTURER_CODE    Hmbr
    PLUGIN_CODE                 Pr73
    FORMATS                     VST3 Standalone
    PRODUCT_NAME                "PRISM 73"
    VST3_CATEGORIES             Fx Distortion Delay Modulation
    IS_SYNTH                    FALSE
    NEEDS_MIDI_INPUT            FALSE
    NEEDS_MIDI_OUTPUT           FALSE
    COPY_PLUGIN_AFTER_BUILD     FALSE
    NEEDS_WEB_BROWSER           FALSE
    NEEDS_CURL                  FALSE)

set(PRISM_DSP
    Source/DSP/Rig.cpp
    Source/DSP/Drive.cpp
    Source/DSP/Modulation.cpp)

target_sources(Prism73 PRIVATE
    ${PRISM_DSP}
    Source/GUI/StompLookAndFeel.cpp
    Source/GUI/StompComponents.cpp
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp)

target_compile_definitions(Prism73
    PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0
        JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(Prism73
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# Optional developer tests (DSP measurements and a GUI screenshot).
option(PRISM_BUILD_TESTS "Build PRISM 73 test programs" OFF)
if(PRISM_BUILD_TESTS)
    add_subdirectory(tests)
endif()
