#include "plugin_editor.hpp"
#include "parameters.hpp"

namespace dkui {

//==============================================================================
LookAndFeel::LookAndFeel() {
    setColour(juce::ResizableWindow::backgroundColourId, colours::background);
    setColour(juce::Label::textColourId, colours::text);
    setColour(juce::Slider::textBoxTextColourId, colours::text);
    setColour(juce::Slider::textBoxBackgroundColourId, colours::panel);
    setColour(juce::Slider::textBoxOutlineColourId, colours::border);
    setColour(juce::Slider::textBoxHighlightColourId, colours::accent.withAlpha(0.3f));
    setColour(juce::ComboBox::textColourId, colours::text);
    setColour(juce::ComboBox::backgroundColourId, colours::panel);
    setColour(juce::ComboBox::outlineColourId, colours::border);
    setColour(juce::ComboBox::arrowColourId, colours::accent);
    setColour(juce::ComboBox::buttonColourId, juce::Colours::transparentBlack);
    setColour(juce::PopupMenu::backgroundColourId, colours::panel);
    setColour(juce::PopupMenu::textColourId, colours::text);
    setColour(juce::PopupMenu::highlightedBackgroundColourId, colours::accent.withAlpha(0.25f));
    setColour(juce::PopupMenu::highlightedTextColourId, colours::title);
}

void LookAndFeel::drawRotarySlider(juce::Graphics& g, int x, int y, int width, int height,
                                   float sliderPos, float rotaryStartAngle, float rotaryEndAngle,
                                   juce::Slider&) {
    const auto  bounds = juce::Rectangle<float>(x, y, width, height).toFloat().reduced(4.0f);
    const float radius = juce::jmin(bounds.getWidth(), bounds.getHeight()) * 0.5f;
    const auto  centre = bounds.getCentre();
    const float angle  = rotaryStartAngle + sliderPos * (rotaryEndAngle - rotaryStartAngle);
    const float lineW  = 3.0f;

    // Track arc.
    juce::Path track;
    track.addCentredArc(centre.x, centre.y, radius, radius, 0.0f, rotaryStartAngle, rotaryEndAngle,
                        true);
    g.setColour(colours::knobTrack);
    g.strokePath(track, juce::PathStrokeType(lineW, juce::PathStrokeType::curved,
                                             juce::PathStrokeType::rounded));

    // Value arc.
    if (sliderPos > 0.001f) {
        juce::Path value;
        value.addCentredArc(centre.x, centre.y, radius, radius, 0.0f, rotaryStartAngle, angle,
                            true);
        g.setColour(colours::accent);
        g.strokePath(value, juce::PathStrokeType(lineW, juce::PathStrokeType::curved,
                                                 juce::PathStrokeType::rounded));
    }

    // Knob body with pointer.
    const float bodyRadius = radius * 0.62f;
    g.setColour(colours::knobBody);
    g.fillEllipse(centre.x - bodyRadius, centre.y - bodyRadius, bodyRadius * 2.0f,
                  bodyRadius * 2.0f);
    g.setColour(colours::border);
    g.drawEllipse(centre.x - bodyRadius, centre.y - bodyRadius, bodyRadius * 2.0f,
                  bodyRadius * 2.0f, 1.0f);

    juce::Path pointer;
    pointer.addRectangle(-lineW * 0.5f, -bodyRadius, lineW, bodyRadius * 0.55f);
    g.setColour(colours::title);
    g.fillPath(pointer, juce::AffineTransform::rotation(angle).translated(centre.x, centre.y));
}

void LookAndFeel::drawComboBox(juce::Graphics& g, int width, int height, bool isButtonDown, int,
                               int, int, int, juce::ComboBox&                 box) {
    const auto bounds = juce::Rectangle<float>(0, 0, width, height).reduced(1.0f);
    const auto corner = 4.0f;

    g.setColour(isButtonDown ? colours::accent.withAlpha(0.15f)
                             : box.findColour(juce::ComboBox::backgroundColourId));
    g.fillRoundedRectangle(bounds, corner);
    g.setColour(box.findColour(juce::ComboBox::outlineColourId));
    g.drawRoundedRectangle(bounds, corner, 1.0f);

    // Accent arrow.
    const float arrowSize   = 8.0f;
    const auto  arrowCentre = juce::Point<float>(bounds.getRight() - 14.0f, bounds.getCentreY());
    juce::Path  arrow;
    arrow.addTriangle(arrowCentre.x - arrowSize * 0.5f, arrowCentre.y - arrowSize * 0.3f,
                      arrowCentre.x + arrowSize * 0.5f, arrowCentre.y - arrowSize * 0.3f,
                      arrowCentre.x, arrowCentre.y + arrowSize * 0.4f);
    g.setColour(colours::accent);
    g.fillPath(arrow);
}

void LookAndFeel::positionComboBoxText(juce::ComboBox& box, juce::Label& label) {
    // The combo's internal label renders the text; keep it clear of the
    // arrow on the right.
    label.setBounds(8, 1, box.getWidth() - 30, box.getHeight() - 2);
    label.setFont(juce::FontOptions(13.0f));
    label.setJustificationType(juce::Justification::centredLeft);
    label.setColour(juce::Label::textColourId, box.findColour(juce::ComboBox::textColourId));
}

void MeterBar::paint(juce::Graphics& g) {
    auto       bounds = getLocalBounds().toFloat().reduced(1.0f);
    const auto corner = 3.0f;

    g.setColour(colours::background.darker(0.3f));
    g.fillRoundedRectangle(bounds, corner);
    g.setColour(colours::border);
    g.drawRoundedRectangle(bounds, corner, 1.0f);

    const auto fill = bounds.reduced(2.0f);
    if (level > 0.0f) {
        g.setGradientFill(juce::ColourGradient(colours::meterLow, fill.getX(), fill.getCentreY(),
                                               colours::meterHigh, fill.getRight(),
                                               fill.getCentreY(), false));
        g.fillRoundedRectangle(fill.withWidth(fill.getWidth() * level), corner);
    }

    g.setColour(colours::title);
    g.setFont(juce::FontOptions(12.0f));
    g.drawText(readout, bounds, juce::Justification::centred);
}

} // namespace dkui

//==============================================================================
DkEffectAudioProcessorEditor::DkEffectAudioProcessorEditor(DkEffectAudioProcessor& p)
    : AudioProcessorEditor(&p), processorRef(p),
      sliderAttachments{{{p.apvts, dkparams::ids::drive, driveSlider},
                         {p.apvts, dkparams::ids::sag, sagSlider},
                         {p.apvts, dkparams::ids::morph, morphSlider},
                         {p.apvts, dkparams::ids::sub, subSlider},
                         {p.apvts, dkparams::ids::gate, gateSlider},
                         {p.apvts, dkparams::ids::tone, toneSlider},
                         {p.apvts, dkparams::ids::output, outputSlider}}} {
    setLookAndFeel(&uiLookAndFeel);

    for (auto* slider : {&driveSlider, &sagSlider, &morphSlider, &subSlider, &gateSlider,
                         &toneSlider, &outputSlider}) {
        slider->setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
        slider->setTextBoxStyle(juce::Slider::TextBoxBelow, false, 64, 16);
        slider->setRotaryParameters(juce::MathConstants<float>::pi * 1.25f,
                                    juce::MathConstants<float>::pi * 2.75f, true);
        // SliderAttachment overrides textFromValueFunction with the parameter's
        // own formatter, which prints full float precision; replace it again.
        slider->textFromValueFunction = [](double value) { return juce::String(value, 1); };
        // The attachment already rendered the initial text with its own
        // formatter; re-render with ours.
        slider->updateText();
    }

    oversamplingBox.addItemList({"Off", "2x", "4x"}, 1);
    oversamplingBox.setJustificationType(juce::Justification::centredLeft);
    oversamplingAttachment.emplace(p.apvts, dkparams::ids::oversampling, oversamplingBox);

    const char*      names[]    = {"Drive", "Sag",  "Morph",  "Sub",
                                   "Gate",  "Tone", "Output", "Oversampling"};
    juce::Component* controls[] = {&driveSlider, &sagSlider,  &morphSlider,  &subSlider,
                                   &gateSlider,  &toneSlider, &outputSlider, &oversamplingBox};

    for (size_t i = 0; i < cells.size(); ++i)
        cells[i] = std::make_unique<dkui::ControlCell>(names[i], *controls[i],
                                                       i == cells.size() - 1 ? 32 : 0);
    for (auto& cell : cells)
        addAndMakeVisible(*cell);

    addAndMakeVisible(meterBar);

    setSize(640, 300);
    startTimerHz(30);
}

void DkEffectAudioProcessorEditor::timerCallback() {
    const float peak   = processorRef.lastPeak.load(std::memory_order_relaxed);
    const float peakDb = peak > 0.0001f ? juce::Decibels::gainToDecibels(peak) : -100.0f;
    // -60 dB floor maps to 0, 0 dB to 1.
    const float normalized = juce::jlimit(0.0f, 1.0f, (peakDb + 60.0f) / 60.0f);
    meterBar.setLevel(normalized, juce::String::formatted("peak %.1f dB", peakDb));
}

void DkEffectAudioProcessorEditor::paint(juce::Graphics& g) {
    auto bounds = getLocalBounds().toFloat();

    g.setGradientFill(juce::ColourGradient(dkui::colours::backgroundTop, 0.0f, 0.0f,
                                           dkui::colours::background, 0.0f, bounds.getHeight(),
                                           false));
    g.fillAll();

    const auto header = bounds.removeFromTop(44.0f);

    g.setColour(dkui::colours::title);
    g.setFont(juce::FontOptions(21.0f, juce::Font::bold));
    g.drawText("DK EFFECT", header.withTrimmedLeft(16.0f), juce::Justification::centredLeft);

    g.setColour(dkui::colours::text);
    g.setFont(juce::FontOptions(12.0f));
    g.drawText("DK-Method analog circuit modelling", header.withTrimmedRight(16.0f),
               juce::Justification::centredRight);

    g.setColour(dkui::colours::accent);
    g.fillRect(0.0f, header.getBottom() - 2.0f, bounds.getWidth(), 2.0f);
}

void DkEffectAudioProcessorEditor::resized() {
    auto area = getLocalBounds().reduced(8, 4);
    area.removeFromTop(44);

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
    main.items.add(juce::FlexItem(meterBar).withHeight(20.0f).withMargin({4.0f, 0.0f, 2.0f, 0.0f}));

    main.performLayout(area.toFloat());
}
