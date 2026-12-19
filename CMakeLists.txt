cmake_minimum_required(VERSION 3.22)

# macOS: build for Apple Silicon by default (pass -DCMAKE_OSX_ARCHITECTURES="arm64;x86_64" for a universal build)
if(APPLE)
    if(NOT CMAKE_OSX_ARCHITECTURES)
        set(CMAKE_OSX_ARCHITECTURES "arm64" CACHE STRING "" FORCE)
    endif()
    set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Minimum macOS version")
endif()

project(BlofeldEditor VERSION 0.1.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(FetchContent)

# When cross-compiling (e.g. MinGW from Linux) the VST3 manifest helper can't be run.
if(CMAKE_CROSSCOMPILING)
    set(VENOM_AUTO_MANIFEST FALSE)
else()
    set(VENOM_AUTO_MANIFEST TRUE)
endif()
FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 9.0.5
    GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)

if(APPLE)
    set(VENOM_FORMATS VST3 AU Standalone)      # AU for Logic / GarageBand; Ableton uses VST3 or AU
else()
    set(VENOM_FORMATS VST3 Standalone)
endif()

juce_add_plugin(BlofeldEditor
    COMPANY_NAME "StudioAlienFX"
    PLUGIN_MANUFACTURER_CODE Safx
    PLUGIN_CODE Blf1
    PRODUCT_NAME "Blofeld Editor"
    FORMATS ${VENOM_FORMATS}
    BUNDLE_ID com.studioalienfx.blofeldeditor
    AU_MAIN_TYPE kAudioUnitType_MusicDevice
    HARDENED_RUNTIME_ENABLED FALSE
    IS_SYNTH TRUE                 # loads on a MIDI track in Ableton
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    COPY_PLUGIN_AFTER_BUILD FALSE # set TRUE to auto-copy to C:/Program Files/Common Files/VST3 (needs admin)
    VST3_CATEGORIES Instrument Synth
    VST3_AUTO_MANIFEST ${VENOM_AUTO_MANIFEST})

target_sources(BlofeldEditor PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/Widgets.cpp
    Source/ArpStepPage.cpp
    Source/LibraryPage.cpp
    Source/BlofeldSysEx.cpp
    Source/BlofeldModel.cpp
    Source/BlofeldMidiIO.cpp)

target_compile_definitions(BlofeldEditor PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0)

target_link_libraries(BlofeldEditor
    PRIVATE
        juce::juce_audio_utils
        juce::juce_audio_processors
        juce::juce_audio_devices
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# MinGW (cross-compile from Linux, JUCE 7 only): link the runtime statically so the
# .vst3 has no libstdc++/winpthread DLL dependencies.
if(MINGW)
    target_link_options(BlofeldEditor PRIVATE -static -static-libgcc -static-libstdc++)
    target_link_options(BlofeldEditor_VST3 PRIVATE -static -static-libgcc -static-libstdc++)
    target_link_options(BlofeldEditor_Standalone PRIVATE -static -static-libgcc -static-libstdc++)
endif()

# --- tiny test for the SysEx layer (no hardware needed) ---
juce_add_console_app(BlofeldSysExTest PRODUCT_NAME "BlofeldSysExTest")
target_sources(BlofeldSysExTest PRIVATE Tests/SysExTest.cpp Source/BlofeldSysEx.cpp Source/BlofeldModel.cpp)
target_compile_definitions(BlofeldSysExTest PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
target_link_libraries(BlofeldSysExTest PRIVATE juce::juce_audio_basics juce::juce_core
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
