cmake_minimum_required(VERSION 3.22)
project(Scrapyard VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(APPLE)
    set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Minimum macOS version")
endif()

option(SCRAPYARD_COPY_AFTER_BUILD "Install the VST3 into the system plug-in folder after building" ON)
option(SCRAPYARD_BUILD_TESTS "Build the headless DSP test" ON)

# ---- JUCE: use ./JUCE if present, otherwise download it ----
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/JUCE/CMakeLists.txt")
    add_subdirectory(JUCE)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 8.0.9
        GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

# ---- DSP core: plain C++, no JUCE ----
add_library(scrapyard_dsp STATIC
    Source/dsp/Materials.cpp
    Source/dsp/ModalPadVoice.cpp
    Source/dsp/Granulator.cpp
    Source/dsp/Pattern.cpp
    Source/dsp/Babble.cpp
    Source/dsp/ScrapyardEngine.cpp)
target_include_directories(scrapyard_dsp PUBLIC Source/dsp)
set_target_properties(scrapyard_dsp PROPERTIES POSITION_INDEPENDENT_CODE ON)

# ---- The plug-in ----
juce_add_plugin(Scrapyard
    COMPANY_NAME "Scrapyard Audio"
    BUNDLE_ID com.scrapyardaudio.scrapyard
    PLUGIN_MANUFACTURER_CODE Scry
    PLUGIN_CODE Scyd
    FORMATS VST3
    PRODUCT_NAME "Scrapyard"
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    VST3_CATEGORIES Instrument Drum
    COPY_PLUGIN_AFTER_BUILD ${SCRAPYARD_COPY_AFTER_BUILD})

target_sources(Scrapyard PRIVATE
    Source/plugin/PluginProcessor.cpp
    Source/ui/PluginEditor.cpp)

target_compile_definitions(Scrapyard PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_VST3_EMULATE_MIDI_CC_WITH_PARAMETERS=0
    JUCE_USE_MP3AUDIOFORMAT=1
    JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(Scrapyard
    PRIVATE
        scrapyard_dsp
        juce::juce_audio_utils
        juce::juce_audio_formats
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# ---- Headless DSP test ----
if(SCRAPYARD_BUILD_TESTS)
    add_executable(scrapyard_engine_test tests/EngineRenderTest.cpp)
    target_link_libraries(scrapyard_engine_test PRIVATE scrapyard_dsp)
    enable_testing()
    add_test(NAME engine_render COMMAND scrapyard_engine_test)
endif()

# ---- Host test: loads the built VST3 like a DAW (desktop platforms) ----
option(SCRAPYARD_BUILD_HOST_TEST "Build the VST3 host test" OFF)
if(SCRAPYARD_BUILD_HOST_TEST)
    juce_add_console_app(scrapyard_host_test PRODUCT_NAME "ScrapyardHostTest")
    target_sources(scrapyard_host_test PRIVATE tests/HostTest.cpp)
    target_compile_definitions(scrapyard_host_test PRIVATE
        JUCE_PLUGINHOST_VST3=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_DISPLAY_SPLASH_SCREEN=0)
    target_link_libraries(scrapyard_host_test PRIVATE
        juce::juce_audio_processors juce::juce_gui_basics juce::juce_recommended_config_flags)
endif()
if(SCRAPYARD_BUILD_HOST_TEST)
    juce_add_console_app(scrapyard_editor_snapshot PRODUCT_NAME "ScrapyardEditorSnapshot")
    target_sources(scrapyard_editor_snapshot PRIVATE tests/EditorSnapshot.cpp
        Source/plugin/PluginProcessor.cpp Source/ui/PluginEditor.cpp)
    target_compile_definitions(scrapyard_editor_snapshot PRIVATE JucePlugin_Name="Scrapyard" JUCE_USE_MP3AUDIOFORMAT=1
        JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_DISPLAY_SPLASH_SCREEN=0)
    target_link_libraries(scrapyard_editor_snapshot PRIVATE scrapyard_dsp
        juce::juce_audio_utils juce::juce_audio_formats juce::juce_recommended_config_flags)
endif()
