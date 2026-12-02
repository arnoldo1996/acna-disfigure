cmake_minimum_required(VERSION 3.22)

project(ACNA_DISFIGURE VERSION 0.8.1 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

# Prefer the local JUCE checkout (works offline); otherwise fetch JUCE 8.0.6.
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/JUCE/CMakeLists.txt")
    add_subdirectory(JUCE)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 8.0.6
        GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

# ---------------------------------------------------------------------------
# Core: audio identity, editing, DSP and playback. No plugin or GUI dependency.
# ---------------------------------------------------------------------------
set(ACNA_CORE_SOURCES
    Source/Core/AudioSource.cpp
    Source/Core/DestructiveOps.cpp
    Source/Core/EditHistory.cpp
    Source/Core/PeakCache.cpp
    Source/Core/RegionManager.cpp
    Source/Audio/AudioEngine.cpp
    Source/DSP/Granular/GranularEngine.cpp
    Source/DSP/Spectral/SpectralProcessor.cpp
    Source/DSP/Spectral/SpectralRegionEditor.cpp
    Source/DSP/Matrix/EffectsRack.cpp
    Source/DSP/Matrix/ModMatrix.cpp
    Source/DSP/Matrix/GraphRack.cpp
    Source/DSP/Stretch/StretchEngine.cpp
    Source/DSP/Stretch/StretchRenderJob.cpp
    Source/DSP/Analysis/SpectralAnalysis.cpp
    Source/DSP/Analysis/SpectralDecomposer.cpp
    Source/DSP/Analysis/DecomposeJob.cpp
)

add_library(ACNA_CORE STATIC ${ACNA_CORE_SOURCES})

target_include_directories(ACNA_CORE PUBLIC Source)

target_compile_definitions(ACNA_CORE PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
)

target_link_libraries(ACNA_CORE
    PUBLIC
        juce::juce_audio_basics
        juce::juce_audio_formats
        juce::juce_dsp
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags
)

# ---------------------------------------------------------------------------
# Interface: JUCE components only. Depends on the plugin layer for state.
# ---------------------------------------------------------------------------
set(ACNA_UI_SOURCES
    Source/Interface/AcnaLookAndFeel.cpp
    Source/Interface/EnginePanel.cpp
    Source/Interface/EnginePanels.cpp
    Source/Interface/EngineTabs.cpp
    Source/Interface/HeaderBar.cpp
    Source/Interface/LabeledKnob.cpp
    Source/Interface/MainComponent.cpp
    Source/Interface/TransportBar.cpp
    Source/Interface/VoiceBar.cpp
    Source/Interface/WaveformView.cpp
)

# ---------------------------------------------------------------------------
# Plugin: VST3 + standalone.
# ---------------------------------------------------------------------------
juce_add_plugin(ACNA_DISFIGURE
    COMPANY_NAME "ACNA Audio"
    BUNDLE_ID "audio.acna.disfigure"
    PLUGIN_MANUFACTURER_CODE Acna
    PLUGIN_CODE AcDf
    FORMATS VST3 Standalone
    PRODUCT_NAME "ACNA DISFIGURE"
    PLUGIN_CATEGORY "Instrument"
    VST3_CATEGORIES "Instrument"
    DESCRIPTION "Spectral manipulation environment - waveform, stretch, granular, spectral, matrix"
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    COPY_PLUGIN_AFTER_BUILD TRUE
    ICON_BIG "${CMAKE_CURRENT_SOURCE_DIR}/Assets/acna-icon.png"
    ICON_SMALL "${CMAKE_CURRENT_SOURCE_DIR}/Assets/acna-icon.png"
    )

target_sources(ACNA_DISFIGURE PRIVATE
    Source/Plugin/PluginProcessor.cpp
    Source/Plugin/PluginEditor.cpp
    ${ACNA_UI_SOURCES}
)

target_include_directories(ACNA_DISFIGURE PRIVATE Source Source/Interface)

target_compile_definitions(ACNA_DISFIGURE PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_VST3_EMULATE_MIDI_CC_WITH_PARAMETERS=0
)

target_link_libraries(ACNA_DISFIGURE
    PRIVATE
        ACNA_CORE
        juce::juce_audio_utils
        juce::juce_audio_processors
        juce::juce_audio_formats
        juce::juce_dsp
        juce::juce_gui_extra
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags
)

# ---------------------------------------------------------------------------
# Tests and headless preview
# ---------------------------------------------------------------------------
option(ACNA_BUILD_TESTS "Build the ACNA test and preview executables" ON)

if(ACNA_BUILD_TESTS)
    juce_add_console_app(ACNA_CORE_TESTS PRODUCT_NAME "ACNA Core Tests")
    target_sources(ACNA_CORE_TESTS PRIVATE Tests/CoreTests.cpp)
    target_include_directories(ACNA_CORE_TESTS PRIVATE Tests)
    target_link_libraries(ACNA_CORE_TESTS PRIVATE ACNA_CORE)

    juce_add_console_app(ACNA_DSP_TESTS PRODUCT_NAME "ACNA DSP Tests")
    target_sources(ACNA_DSP_TESTS PRIVATE Tests/DSPTests.cpp)
    target_include_directories(ACNA_DSP_TESTS PRIVATE Tests)
    target_link_libraries(ACNA_DSP_TESTS PRIVATE ACNA_CORE)

    juce_add_console_app(ACNA_PROCESSOR_TEST PRODUCT_NAME "ACNA Processor Test")
    target_sources(ACNA_PROCESSOR_TEST PRIVATE
        Source/Plugin/PluginProcessor.cpp
        Source/Plugin/PluginEditor.cpp
        ${ACNA_UI_SOURCES}
        Tests/ProcessorTest.cpp)
    target_include_directories(ACNA_PROCESSOR_TEST PRIVATE Source Source/Interface Tests)
    target_compile_definitions(ACNA_PROCESSOR_TEST PRIVATE
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_MODAL_LOOPS_PERMITTED=1)
    target_link_libraries(ACNA_PROCESSOR_TEST PRIVATE
        ACNA_CORE
        juce::juce_audio_utils
        juce::juce_audio_processors
        juce::juce_audio_formats
        juce::juce_dsp
        juce::juce_gui_extra
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)

    juce_add_console_app(ACNA_UI_PREVIEW PRODUCT_NAME "ACNA UI Preview")
    target_sources(ACNA_UI_PREVIEW PRIVATE
        Source/Plugin/PluginProcessor.cpp
        Source/Plugin/PluginEditor.cpp
        ${ACNA_UI_SOURCES}
        Tests/UIPreview.cpp)
    target_include_directories(ACNA_UI_PREVIEW PRIVATE Source Source/Interface Tests)
    target_compile_definitions(ACNA_UI_PREVIEW PRIVATE
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_MODAL_LOOPS_PERMITTED=1)
    target_link_libraries(ACNA_UI_PREVIEW PRIVATE
        ACNA_CORE
        juce::juce_audio_utils
        juce::juce_audio_processors
        juce::juce_audio_formats
        juce::juce_dsp
        juce::juce_gui_extra
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)

    juce_add_console_app(ACNA_VST3_HOST_TEST PRODUCT_NAME "ACNA VST3 Host Test")
    target_sources(ACNA_VST3_HOST_TEST PRIVATE Tests/VST3HostTest.cpp)
    target_compile_definitions(ACNA_VST3_HOST_TEST PRIVATE
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_PLUGINHOST_VST3=1)
    target_link_libraries(ACNA_VST3_HOST_TEST PRIVATE
        juce::juce_audio_utils
        juce::juce_audio_processors
        juce::juce_audio_formats
        juce::juce_gui_extra
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)
endif()
