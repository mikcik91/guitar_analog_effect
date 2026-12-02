cmake_minimum_required (VERSION 3.22)

project (GuitarAnalogEffect VERSION 0.1.0 LANGUAGES C CXX)

set (CMAKE_CXX_STANDARD 17)
set (CMAKE_CXX_STANDARD_REQUIRED ON)

include (FetchContent)

#==============================================================================
# JUCE
FetchContent_Declare (JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 8.0.9
    GIT_SHALLOW TRUE)
FetchContent_MakeAvailable (JUCE)

#==============================================================================
# Armadillo (headers only, no BLAS/LAPACK needed by this project)
FetchContent_Declare (armadillo
    GIT_REPOSITORY https://gitlab.com/armadillo-lib/armadillo-code.git
    GIT_TAG bedcdb49f44751f77f55d57b448dbd0862f778bf
    GIT_SHALLOW TRUE)
FetchContent_GetProperties (armadillo)
if (NOT armadillo_POPULATED)
    FetchContent_Populate (armadillo)
endif()

#==============================================================================
# DK-Method module (vendored, GPLv3 - see modules/juce_dkmethod/LICENSE)
juce_add_module (${CMAKE_CURRENT_SOURCE_DIR}/modules/juce_dkmethod)

target_include_directories (juce_dkmethod INTERFACE ${armadillo_SOURCE_DIR}/include)
target_compile_definitions (juce_dkmethod INTERFACE ARMA_DONT_USE_WRAPPER)

#==============================================================================
# Plugin
juce_add_plugin (GuitarAnalogEffect
    COMPANY_NAME "mikol"
    PLUGIN_MANUFACTURER_CODE Mkol
    PLUGIN_CODE Gafx
    FORMATS VST3 Standalone
    PRODUCT_NAME "Guitar Analog Effect"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE)

juce_generate_juce_header (GuitarAnalogEffect)

target_sources (GuitarAnalogEffect PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp)

target_compile_definitions (GuitarAnalogEffect PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0)

target_link_libraries (GuitarAnalogEffect
    PRIVATE
        juce::juce_audio_utils
        juce_dkmethod
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags)
