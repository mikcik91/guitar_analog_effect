#include "plugin_editor.hpp"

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
      sliderAttachments{{{p.apvts, "drive", driveSlider},
                         {p.apvts, "sag", sagSlider},
                         {p.apvts, "morph", morphSlider},
                         {p.apvts, "sub", subSlider},
                         {p.apvts, "gate", gateSlider},
                         {p.apvts, "tone", toneSlider},
                         {p.apvts, "output", outputSlider}}} {
    for (auto* slider : {&driveSlider, &sagSlider, &morphSlider, &subSlider, &gateSlider,
                         &toneSlider, &outputSlider})
        styleVerticalSlider(*slider);

    oversamplingBox.addItemList({"Off", "2x", "4x"}, 1);

    const char*      names[]    = {"Drive", "Sag",  "Morph",  "Sub",
                                   "Gate",  "Tone", "Output", "Oversampling"};
    juce::Component* controls[] = {&driveSlider, &sagSlider,  &morphSlider,  &subSlider,
                                   &gateSlider,  &toneSlider, &outputSlider, &oversamplingBox};

    for (size_t i = 0; i < cells.size(); ++i) {
        cells[i].label.setText(names[i], juce::dontSendNotification);
        cells[i].label.setJustificationType(juce::Justification::centred);
        cells[i].control = controls[i];
        addAndMakeVisible(cells[i].label);
        addAndMakeVisible(cells[i].control);
    }

    oversamplingAttachment.emplace(p.apvts, "oversampling", oversamplingBox);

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
    main.flexWrap      = juce::FlexBox::Wrap::noWrap;

    juce::FlexBox rows[2];
    for (auto& row : rows) {
        row.flexDirection = juce::FlexBox::Direction::row;
        row.flexWrap      = juce::FlexBox::Wrap::noWrap;
        row.alignItems    = juce::FlexBox::AlignItems::stretch;
    }

    // Each cell: label pinned to the top, control fills the rest.
    for (size_t i = 0; i < cells.size(); ++i) {
        auto& row  = rows[i < 4 ? 0 : 1];
        auto& cell = cells[i];

        juce::FlexBox cellBox;
        cellBox.flexDirection = juce::FlexBox::Direction::column;

        cellBox.items.add(juce::FlexItem(cell.label).withHeight(20.0f));
        cellBox.items.add(juce::FlexItem(*cell.control).withFlex(1.0f));

        row.items.add(
            juce::FlexItem(cellBox).withFlex(1.0f).withMargin(juce::FlexItem::Margin{4.0f}));
    }

    main.items.add(juce::FlexItem(rows[0]).withFlex(1.0f));
    main.items.add(juce::FlexItem(rows[1]).withFlex(1.0f));
    main.items.add(
        juce::FlexItem(telemetryLabel).withHeight(22.0f).withMargin(juce::FlexItem::Margin{2.0f}));

    main.performLayout(getLocalBounds().toFloat().reduced(6.0f));
}
