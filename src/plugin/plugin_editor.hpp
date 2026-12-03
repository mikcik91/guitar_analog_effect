#pragma once

#include <JuceHeader.h>

#include "plugin_processor.hpp"

/** One labelled control cell: a real child Component so it can live in a
    FlexBox directly (nested FlexBox items must not outlive the layout). */
class ControlCell : public juce::Component {
  public:
    ControlCell(const juce::String& name, juce::Component& controlComponent)
        : control(controlComponent) {
        label.setText(name, juce::dontSendNotification);
        label.setJustificationType(juce::Justification::centred);
        addAndMakeVisible(label);
        addAndMakeVisible(control);
    }

    void resized() override {
        auto bounds = getLocalBounds();
        label.setBounds(bounds.removeFromTop(20));
        control.setBounds(bounds.reduced(0, 4));
    }

  private:
    juce::Label      label;
    juce::Component& control;
};

/** Plugin UI: eight labelled controls in two FlexBox rows, plus a telemetry
    label fed by a 30 Hz timer reading the audio thread's atomic peak. */
class DkEffectAudioProcessorEditor : public juce::AudioProcessorEditor, private juce::Timer {
  public:
    explicit DkEffectAudioProcessorEditor(DkEffectAudioProcessor&);
    ~DkEffectAudioProcessorEditor() override = default;

    void paint(juce::Graphics&) override;
    void resized() override;

  private:
    void timerCallback() override;

    DkEffectAudioProcessor& processorRef;

    juce::Slider driveSlider, sagSlider, morphSlider, subSlider, gateSlider, toneSlider,
        outputSlider;
    juce::ComboBox oversamplingBox;

    std::array<juce::AudioProcessorValueTreeState::SliderAttachment, 7>   sliderAttachments;
    std::optional<juce::AudioProcessorValueTreeState::ComboBoxAttachment> oversamplingAttachment;

    std::array<std::unique_ptr<ControlCell>, 8> cells;
    juce::Label                                 telemetryLabel;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(DkEffectAudioProcessorEditor)
};
