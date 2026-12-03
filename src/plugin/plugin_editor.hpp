#pragma once

#include <JuceHeader.h>

#include "plugin_processor.hpp"

namespace dkui {

/** Palette shared by the custom widgets. */
namespace colours {
inline const juce::Colour background{0xff101014};
inline const juce::Colour backgroundTop{0xff17171c};
inline const juce::Colour panel{0xff1b1b21};
inline const juce::Colour border{0xff33343c};
inline const juce::Colour accent{0xffff9330};
inline const juce::Colour title{0xfff2f2f2};
inline const juce::Colour text{0xffb9bcc4};
inline const juce::Colour knobBody{0xff232429};
inline const juce::Colour knobTrack{0xff2c2d33};
inline const juce::Colour meterLow{0xff3fae6a};
inline const juce::Colour meterHigh{0xffe05252};
} // namespace colours

/** Rotary knobs and combo box: dark charcoal with an amber value arc. */
class LookAndFeel : public juce::LookAndFeel_V4 {
  public:
    LookAndFeel();

    void drawRotarySlider(juce::Graphics& g, int x, int y, int width, int height, float sliderPos,
                          float rotaryStartAngle, float rotaryEndAngle, juce::Slider&) override;

    void drawComboBox(juce::Graphics& g, int width, int height, bool isButtonDown, int, int, int,
                      int, juce::ComboBox&) override;

    /** Positions the combo's internal text label; drawComboBox draws only
        the box and arrow, the label renders the text. */
    void positionComboBoxText(juce::ComboBox& box, juce::Label& label) override;
};

/** Horizontal peak meter with an overlaid dB readout. */
class MeterBar : public juce::Component {
  public:
    void setLevel(float normalized, const juce::String& readoutDecibels) {
        level   = normalized;
        readout = readoutDecibels;
        repaint();
    }

    void paint(juce::Graphics&) override;

  private:
    float        level   = 0.0f;
    juce::String readout = "peak -100.0 dB";
};

/** One labelled control cell: a real child Component so it can live in a
    FlexBox directly (nested FlexBox items must not outlive the layout). */
class ControlCell : public juce::Component {
  public:
    /** maxControlHeight > 0 centers the control with a fixed height instead
        of stretching it over the cell (used for the combo box). */
    ControlCell(const juce::String& name, juce::Component& controlComponent,
                int maxControlHeight = 0)
        : control(controlComponent), fixedControlHeight(maxControlHeight) {
        label.setText(name, juce::dontSendNotification);
        label.setJustificationType(juce::Justification::centred);
        label.setFont(juce::FontOptions(13.0f, juce::Font::bold));
        addAndMakeVisible(label);
        addAndMakeVisible(control);
    }

    void resized() override {
        auto bounds = getLocalBounds();
        label.setBounds(bounds.removeFromTop(18));
        bounds.reduce(0, 4);
        if (fixedControlHeight > 0 && bounds.getHeight() > fixedControlHeight)
            control.setBounds(bounds.withSizeKeepingCentre(bounds.getWidth(), fixedControlHeight));
        else
            control.setBounds(bounds);
    }

  private:
    juce::Label      label;
    juce::Component& control;
    int              fixedControlHeight = 0;
};

} // namespace dkui

/** Plugin UI: eight labelled rotary controls in two FlexBox rows, a header
    and a peak meter fed by a 30 Hz timer reading the audio thread's atomic
    peak. */
class DkEffectAudioProcessorEditor : public juce::AudioProcessorEditor, private juce::Timer {
  public:
    explicit DkEffectAudioProcessorEditor(DkEffectAudioProcessor&);
    ~DkEffectAudioProcessorEditor() override = default;

    void paint(juce::Graphics&) override;
    void resized() override;

  private:
    void timerCallback() override;

    /** Declared first so it outlives every component that references it. */
    dkui::LookAndFeel uiLookAndFeel;

    DkEffectAudioProcessor& processorRef;

    juce::Slider driveSlider, sagSlider, morphSlider, subSlider, gateSlider, toneSlider,
        outputSlider;
    juce::ComboBox oversamplingBox;

    std::array<juce::AudioProcessorValueTreeState::SliderAttachment, 7>   sliderAttachments;
    std::optional<juce::AudioProcessorValueTreeState::ComboBoxAttachment> oversamplingAttachment;

    std::array<std::unique_ptr<dkui::ControlCell>, 8> cells;
    dkui::MeterBar                                    meterBar;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(DkEffectAudioProcessorEditor)
};
