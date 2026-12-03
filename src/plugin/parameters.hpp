#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

namespace dkparams {

/** Parameter identifiers shared by the processor, the editor and the tests;
    a renamed id fails the editor/test builds instead of silently breaking
    attachments or assertions. */
namespace ids {
inline constexpr const char* drive        = "drive";
inline constexpr const char* sag          = "sag";
inline constexpr const char* morph        = "morph";
inline constexpr const char* sub          = "sub";
inline constexpr const char* gate         = "gate";
inline constexpr const char* tone         = "tone";
inline constexpr const char* output       = "output";
inline constexpr const char* oversampling = "oversampling";
} // namespace ids

/** Default values shared by the layout and the CLI. */
struct Defaults {
    static constexpr float driveDecibels  = 12.0f;
    static constexpr float sag            = 0.5f;
    static constexpr float morph          = 0.0f;
    static constexpr float sub            = 0.0f;
    static constexpr float gate           = 0.0f;
    static constexpr float tone           = 0.7f;
    static constexpr float outputDecibels = -6.0f;
    static constexpr int   oversampling   = 0;
};

/** The single source of truth for the APVTS layout (8 parameters). */
juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

} // namespace dkparams
