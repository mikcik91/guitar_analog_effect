#pragma once

#include <JuceHeader.h>

#include "plugin_processor.hpp"

/** Plugin UI: eight labelled controls in two FlexBox rows, plus a telemetry
    label fed by a 30 Hz timer reading the audio thread's atomic peak. */
class DkEffectAudioProcessorEditor : public juce::AudioProcessorEditor, private juce::Timer {
  public:
    explicit DkEffectAudioProcessorEditor(DkEffectAudioProcessor&);
    ~DkEffectAudioProcessorEditor() override = default;

    void paint(juce::Graphics&) override;
    void resized() override;

  private:
    /** One vertical cell: label above its control. */
    struct ControlCell {
        juce::Label      label;
        juce::Component* control = nullptr;
    };

    void timerCallback() override;

    DkEffectAudioProcessor& processorRef;

    juce::Slider driveSlider, sagSlider, morphSlider, subSlider, gateSlider, toneSlider,
        outputSlider;
    juce::ComboBox oversamplingBox;

    std::array<juce::AudioProcessorValueTreeState::SliderAttachment, 7>   sliderAttachments;
    std::optional<juce::AudioProcessorValueTreeState::ComboBoxAttachment> oversamplingAttachment;

    std::array<ControlCell, 8> cells;
    juce::Label                telemetryLabel;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(DkEffectAudioProcessorEditor)
};
