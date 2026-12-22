cmake_minimum_required(VERSION 3.22)
set(CMAKE_OSX_DEPLOYMENT_TARGET "10.13" CACHE STRING "")
project(halosampler VERSION 1.4.0)

# juce 7.0.12 (the last version that still builds with mingw).
# point JUCE_DIR at a checkout, or leave it empty and cmake fetches it.
set(JUCE_DIR "" CACHE PATH "path to a JUCE 7.0.12 checkout (optional)")
if(JUCE_DIR)
    add_subdirectory(${JUCE_DIR} juce)
else()
    include(FetchContent)
    FetchContent_Declare(juce
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 7.0.12
        GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(juce)
    if(APPLE)
        # the macos 15 sdk removed CGWindowListCreateImage. juce only uses it for native window
        # snapshots, which halosampler never takes, so stub that one call out
        set(_f "${juce_SOURCE_DIR}/modules/juce_gui_basics/native/juce_Windowing_mac.mm")
        file(READ "${_f}" _src)
        string(REGEX REPLACE "= CGWindowListCreateImage \\([^;]*;" "= nullptr;" _new "${_src}")
        if(NOT _new STREQUAL _src)
            file(WRITE "${_f}" "${_new}")
        endif()
    endif()
endif()

if(WIN32)
    set(HALO_FORMATS VST3)
elseif(APPLE)
    set(HALO_FORMATS VST3 AU Standalone)
else()
    set(HALO_FORMATS VST3 Standalone)
endif()

juce_add_plugin(halosampler
    COMPANY_NAME "nulea"
    COMPANY_WEBSITE ""
    PRODUCT_NAME "halosampler"
    PLUGIN_MANUFACTURER_CODE Nule
    PLUGIN_CODE Halo
    FORMATS ${HALO_FORMATS}
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    BUNDLE_ID com.nulea.halosampler
    AU_MAIN_TYPE kAudioUnitType_Effect
    VST3_CATEGORIES Fx Analyzer Tools
    VST3_AUTO_MANIFEST FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE)

juce_add_binary_data(halo_assets SOURCES Assets/angels_left.png Assets/angels_right.png)

target_sources(halosampler PRIVATE
    Source/Analysis.cpp
    Source/Engine.cpp
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp)

target_compile_definitions(halosampler PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_USE_MP3AUDIOFORMAT=1
    JUCE_DISPLAY_SPLASH_SCREEN=0)

option(HALO_DEV_HOOKS "environment-variable hooks for headless screenshots" OFF)
target_compile_definitions(halosampler PUBLIC HALO_DEV_HOOKS=$<BOOL:${HALO_DEV_HOOKS}>)

if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    # juce needs curl for https on linux. loaded at runtime, so there's no hard dependency
    target_compile_definitions(halosampler PUBLIC JUCE_USE_CURL=1 JUCE_LOAD_CURL_SYMBOLS_LAZILY=1)
    target_link_options(halosampler PUBLIC -static-libgcc -static-libstdc++)
else()
    target_compile_definitions(halosampler PUBLIC JUCE_USE_CURL=0)
endif()

target_link_libraries(halosampler
    PRIVATE juce::juce_audio_utils juce::juce_dsp juce::juce_cryptography halo_assets
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)

if(MINGW)
    target_link_options(halosampler PRIVATE -static -static-libgcc -static-libstdc++ -s)
    target_link_options(halosampler_VST3 PRIVATE -static -static-libgcc -static-libstdc++ -s)
endif()
