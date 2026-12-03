#include "plugin_editor.hpp"
#include "parameters.hpp"

namespace {
constexpr int   editorWidth  = 640;
constexpr int   editorHeight = 260;
constexpr float timerHz      = 30.0f;

void styleVerticalSlider(juce::Slider& slider) {
    slider.setSliderStyle(juce::Slider::LinearVertical);
    slider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 70, 18);
}
} // namespace

DkEffectAudioProcessorEditor::DkEffectAudioProcessorEditor(DkEffectAudioProcessor& p)
    : AudioProcessorEditor(&p), processorRef(p),
      sliderAttachments{{{p.apvts, dkparams::ids::drive, driveSlider},
                         {p.apvts, dkparams::ids::sag, sagSlider},
                         {p.apvts, dkparams::ids::morph, morphSlider},
                         {p.apvts, dkparams::ids::sub, subSlider},
                         {p.apvts, dkparams::ids::gate, gateSlider},
                         {p.apvts, dkparams::ids::tone, toneSlider},
                         {p.apvts, dkparams::ids::output, outputSlider}}} {
    for (auto* slider : {&driveSlider, &sagSlider, &morphSlider, &subSlider, &gateSlider,
                         &toneSlider, &outputSlider}) {
        styleVerticalSlider(*slider);
        // SliderAttachment overrides textFromValueFunction with the parameter's
        // own formatter, which prints full float precision; replace it again.
        slider->textFromValueFunction = [](double value) { return juce::String(value, 1); };
        // The attachment already rendered the initial text with its own
        // formatter; re-render with ours.
        slider->updateText();
    }

    oversamplingBox.addItemList({"Off", "2x", "4x"}, 1);
    oversamplingAttachment.emplace(p.apvts, dkparams::ids::oversampling, oversamplingBox);

    const char*      names[]    = {"Drive", "Sag",  "Morph",  "Sub",
                                   "Gate",  "Tone", "Output", "Oversampling"};
    juce::Component* controls[] = {&driveSlider, &sagSlider,  &morphSlider,  &subSlider,
                                   &gateSlider,  &toneSlider, &outputSlider, &oversamplingBox};

    for (size_t i = 0; i < cells.size(); ++i)
        cells[i] = std::make_unique<ControlCell>(names[i], *controls[i]);
    for (auto& cell : cells)
        addAndMakeVisible(*cell);

    telemetryLabel.setJustificationType(juce::Justification::centred);
    telemetryLabel.setFont(juce::FontOptions(13.0f));
    addAndMakeVisible(telemetryLabel);

    setSize(editorWidth, editorHeight);
    startTimerHz((int)timerHz);
}

void DkEffectAudioProcessorEditor::timerCallback() {
    const float peak   = processorRef.lastPeak.load(std::memory_order_relaxed);
    const float peakDb = peak > 0.0001f ? juce::Decibels::gainToDecibels(peak) : -100.0f;
    telemetryLabel.setText(juce::String::formatted("peak %.1f dB", peakDb),
                           juce::dontSendNotification);
}

void DkEffectAudioProcessorEditor::paint(juce::Graphics& g) {
    g.fillAll(getLookAndFeel().findColour(juce::ResizableWindow::backgroundColourId));
}

void DkEffectAudioProcessorEditor::resized() {
    juce::FlexBox main;
    main.flexDirection = juce::FlexBox::Direction::column;

    juce::FlexBox rows[2];
    for (auto& row : rows) {
        row.flexDirection = juce::FlexBox::Direction::row;
        row.alignItems    = juce::FlexBox::AlignItems::stretch;
    }

    for (size_t i = 0; i < cells.size(); ++i)
        rows[i < 4 ? 0 : 1].items.add(
            juce::FlexItem(*cells[i]).withFlex(1.0f).withMargin(juce::FlexItem::Margin{4.0f}));

    main.items.add(juce::FlexItem(rows[0]).withFlex(1.0f));
    main.items.add(juce::FlexItem(rows[1]).withFlex(1.0f));
    main.items.add(
        juce::FlexItem(telemetryLabel).withHeight(22.0f).withMargin(juce::FlexItem::Margin{2.0f}));

    main.performLayout(getLocalBounds().toFloat().reduced(6.0f));
}
