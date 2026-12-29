cmake_minimum_required(VERSION 3.25)

set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "macOS architectures (Universal)")
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Minimum macOS version")
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

include(cmake/GitVersion.cmake)
subforge_get_version(SUBFORGE_VERSION SUBFORGE_VERSION_FULL)

project(SubForge VERSION ${SUBFORGE_VERSION} LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(SUBFORGE_COPY_PLUGIN "Copy built plug-ins to the system plug-in folders after building" OFF)
option(SUBFORGE_BUILD_TESTS "Build the Catch2 test suite" ON)
option(SUBFORGE_LTO "Link-time optimisation for the plug-in (Release)" ON)
set(SUBFORGE_VST3_COPY_DIR "" CACHE PATH "Optional VST3 copy destination")

set(SF_COMPANY_NAME      "SubForgeAudio")
set(SF_PRODUCT_NAME      "SubForge")
set(SF_BUNDLE_ID         "com.subforgeaudio.subforge")
set(SF_MANUFACTURER_CODE "Sfau")
set(SF_PLUGIN_CODE       "Sbfg")

add_subdirectory(external/JUCE)

configure_file(source/BuildInfo.h.in "${CMAKE_CURRENT_BINARY_DIR}/generated/BuildInfo.h" @ONLY)

set(SUBFORGE_JUCE_DEFINITIONS
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_STRICT_REFCOUNTEDPOINTER=1
    JUCE_USE_WEBP=0
    JUCE_USE_FLAC=0
    JUCE_USE_OGGVORBIS=0
    JUCE_USE_MP3AUDIOFORMAT=0
    JUCE_USE_WINDOWS_MEDIA_FORMAT=0)

juce_add_binary_data(subforge_assets
    HEADER_NAME SubForgeAssets.h
    NAMESPACE assets
    SOURCES
        resources/fonts/InterRegular.ttf
        resources/fonts/InterSemiBold.ttf
        resources/fonts/InterBold.ttf
        resources/fonts/JetBrainsMonoRegular.ttf
        resources/fonts/JetBrainsMonoSemiBold.ttf)
set_target_properties(subforge_assets PROPERTIES POSITION_INDEPENDENT_CODE ON)

set(SUBFORGE_CORE_SOURCES
    source/PluginProcessor.cpp
    source/PluginEditor.cpp
    source/dsp/WavetableBank.cpp
    source/dsp/WavetableEditor.cpp
    source/dsp/Oscillator.cpp
    source/dsp/Filter.cpp
    source/dsp/Modulators.cpp
    source/dsp/ModMatrix.cpp
    source/dsp/BassFxRack.cpp
    source/dsp/SynthEngine.cpp
    source/state/Parameters.cpp
    source/state/FactoryPresets.cpp
    source/state/GenrePresets.cpp
    source/theory/MusicTheory.cpp
    source/theory/PatternModel.cpp
    source/theory/MelodyGenerator.cpp
    source/seq/ArpSequencerEngine.cpp
    source/gui/Theme.cpp
    source/gui/LookAndFeel.cpp
    source/gui/ModKnob.cpp
    source/gui/WavetableView.cpp
    source/gui/FilterView.cpp
    source/gui/ModulatorViews.cpp
    source/gui/ScopeSpectrum.cpp
    source/gui/FxRackView.cpp
    source/gui/ModMatrixView.cpp
    source/gui/BassLabView.cpp
    source/gui/ParamPanel.cpp
    source/gui/WavetableEditorView.cpp
    source/gui/ArpSeqView.cpp)

add_library(subforge_core INTERFACE)
target_sources(subforge_core INTERFACE ${SUBFORGE_CORE_SOURCES})
target_include_directories(subforge_core INTERFACE
    "${CMAKE_CURRENT_SOURCE_DIR}/source"
    "${CMAKE_CURRENT_BINARY_DIR}/generated")
target_compile_definitions(subforge_core INTERFACE ${SUBFORGE_JUCE_DEFINITIONS})
target_link_libraries(subforge_core INTERFACE
    subforge_assets
    juce::juce_audio_utils
    juce::juce_audio_formats
    juce::juce_dsp)

function(subforge_strict_warnings)
    foreach(src IN LISTS ARGN)
        if(MSVC)
            set_source_files_properties(${src} PROPERTIES COMPILE_OPTIONS "/WX;/external:anglebrackets;/external:W0")
        else()
            set_source_files_properties(${src} PROPERTIES COMPILE_OPTIONS "-Werror")
        endif()
    endforeach()
endfunction()

if(SUBFORGE_VST3_COPY_DIR)
    set_property(DIRECTORY PROPERTY JUCE_VST3_COPY_DIR "${SUBFORGE_VST3_COPY_DIR}")
endif()

juce_add_plugin(SubForge
    VERSION                     ${PROJECT_VERSION}
    COMPANY_NAME                "${SF_COMPANY_NAME}"
    PRODUCT_NAME                "${SF_PRODUCT_NAME}"
    BUNDLE_ID                   "${SF_BUNDLE_ID}"
    DESCRIPTION                 "Bassline Wavetable Synthesizer"
    PLUGIN_MANUFACTURER_CODE    ${SF_MANUFACTURER_CODE}
    PLUGIN_CODE                 ${SF_PLUGIN_CODE}
    FORMATS                     AU VST3 Standalone
    IS_SYNTH                    TRUE
    NEEDS_MIDI_INPUT            TRUE
    NEEDS_MIDI_OUTPUT           FALSE
    IS_MIDI_EFFECT              FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    VST3_CATEGORIES             Instrument Synth
    AU_MAIN_TYPE                kAudioUnitType_MusicDevice
    HARDENED_RUNTIME_ENABLED    TRUE
    COPY_PLUGIN_AFTER_BUILD     ${SUBFORGE_COPY_PLUGIN})

target_sources(SubForge PRIVATE source/PluginEntry.cpp)
target_compile_definitions(SubForge PUBLIC ${SUBFORGE_JUCE_DEFINITIONS})
target_link_libraries(SubForge
    PRIVATE
        subforge_core
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)

if(SUBFORGE_LTO)
    target_link_libraries(SubForge PUBLIC juce::juce_recommended_lto_flags)
endif()

subforge_strict_warnings(${SUBFORGE_CORE_SOURCES} source/PluginEntry.cpp)

if(SUBFORGE_BUILD_TESTS)
    add_subdirectory(external/Catch2)

    set(SUBFORGE_TEST_SOURCES
        tests/JuceTestEnvironment.cpp
        tests/DspTests.cpp
        tests/SynthTests.cpp
        tests/GuiTests.cpp
        tests/SeqArpTests.cpp)

    juce_add_console_app(SubForgeTests PRODUCT_NAME "SubForgeTests")
    target_sources(SubForgeTests PRIVATE ${SUBFORGE_TEST_SOURCES})
    target_compile_definitions(SubForgeTests PRIVATE ${SUBFORGE_JUCE_DEFINITIONS})
    target_link_libraries(SubForgeTests
        PRIVATE
            subforge_core
            Catch2::Catch2WithMain
            juce::juce_recommended_config_flags
            juce::juce_recommended_warning_flags)

    subforge_strict_warnings(${SUBFORGE_TEST_SOURCES})

    enable_testing()
    include("${CMAKE_CURRENT_SOURCE_DIR}/external/Catch2/extras/Catch.cmake")
    catch_discover_tests(SubForgeTests DISCOVERY_MODE PRE_TEST)
endif()
