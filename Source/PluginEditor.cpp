#include "PluginProcessor.h"
#include "PluginEditor.h"

GuitarAnalogEffectAudioProcessorEditor::GuitarAnalogEffectAudioProcessorEditor (GuitarAnalogEffectAudioProcessor& p) :
    AudioProcessorEditor (&p),
    processor (p),
    driveAtt (processor.getValueTreeState(), "drive", drive),
    volumeAtt (processor.getValueTreeState(), "volume", volume)
{
    drive.setSliderStyle (Slider::RotaryHorizontalVerticalDrag);
    drive.setTextBoxStyle (Slider::TextBoxBelow, false, 40, 20);
    volume.setSliderStyle (Slider::RotaryHorizontalVerticalDrag);
    volume.setTextBoxStyle (Slider::TextBoxBelow, false, 40, 20);

    addAndMakeVisible (drive);
    addAndMakeVisible (volume);

    setSize (400, 250);
}

GuitarAnalogEffectAudioProcessorEditor::~GuitarAnalogEffectAudioProcessorEditor()
{
}

void GuitarAnalogEffectAudioProcessorEditor::resized()
{
    auto bounds = getLocalBounds();
    auto w = bounds.getWidth();

    drive.setBounds (bounds.removeFromLeft (w / 2).withSizeKeepingCentre (150, 150));
    volume.setBounds (bounds.removeFromRight (w / 2).withSizeKeepingCentre (150, 150));
}
