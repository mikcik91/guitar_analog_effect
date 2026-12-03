cmake_minimum_required (VERSION 3.22)

project (GuitarAnalogEffect VERSION 0.2.0 LANGUAGES C CXX)

set (CMAKE_CXX_STANDARD 20)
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
# DSP core: everything under include/dsp + src/dsp, shared by plugin, CLI and
# tests. Matrix assembly happens only inside prepare(); the audio thread runs
# the fixed-topology per-sample solver.
add_library (dk_dsp_core STATIC
    src/dsp/dk_wrapper.cpp
    src/dsp/effect_chain.cpp)

target_include_directories (dk_dsp_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)

target_link_libraries (dk_dsp_core PUBLIC
    juce_dkmethod
    juce::juce_dsp)

#==============================================================================
# Plugin
juce_add_plugin (DkEffect
    COMPANY_NAME "mikol"
    PLUGIN_MANUFACTURER_CODE Mkol
    PLUGIN_CODE DKfx
    FORMATS VST3 Standalone
    PRODUCT_NAME "DK Effect"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE)

juce_generate_juce_header (DkEffect)

target_sources (DkEffect PRIVATE
    src/plugin/plugin_processor.cpp
    src/plugin/plugin_editor.cpp
    src/plugin/parameters.cpp)

target_compile_definitions (DkEffect PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0)

target_link_libraries (DkEffect
    PRIVATE
        dk_dsp_core
        juce::juce_audio_utils
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags)

#==============================================================================
# Headless CLI
juce_add_console_app (dk_cli PRODUCT_NAME "dk_cli")
target_sources (dk_cli PRIVATE src/cli/main.cpp)
target_include_directories (dk_cli PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries (dk_cli
    PRIVATE
        dk_dsp_core
        juce::juce_audio_formats
        juce::juce_graphics
        juce::juce_recommended_config_flags)

#==============================================================================
# Tests
FetchContent_Declare (googletest
    GIT_REPOSITORY https://github.com/google/googletest.git
    GIT_TAG v1.14.0
    GIT_SHALLOW TRUE)
set (gtest_force_shared_crt ON CACHE INTERNAL "")
FetchContent_MakeAvailable (googletest)

enable_testing()
add_executable (dk_tests
    tests/test_effect_chain.cpp
    tests/test_dk_wrapper.cpp
    tests/test_envelope_sag.cpp
    tests/test_effect_chain_dsp.cpp
    tests/test_apvts_state.cpp
    src/plugin/parameters.cpp)
target_link_libraries (dk_tests
    PRIVATE
        dk_dsp_core
        juce::juce_audio_processors
        gtest_main
        juce::juce_recommended_config_flags)
target_include_directories (dk_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
include (GoogleTest)
# PRE_TEST: discover test cases when ctest runs, not at build time; an
# ASan-instrumented binary must not execute as a build-side-effect.
gtest_discover_tests (dk_tests DISCOVERY_MODE PRE_TEST)
