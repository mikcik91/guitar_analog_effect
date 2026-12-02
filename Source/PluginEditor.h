#pragma once

#include <JuceHeader.h>
#include "PluginProcessor.h"

class GuitarAnalogEffectAudioProcessorEditor  : public AudioProcessorEditor
{
public:
    GuitarAnalogEffectAudioProcessorEditor (GuitarAnalogEffectAudioProcessor&);
    ~GuitarAnalogEffectAudioProcessorEditor();

    void resized() override;

private:
    GuitarAnalogEffectAudioProcessor& processor;

    Slider drive, volume;
    AudioProcessorValueTreeState::SliderAttachment driveAtt, volumeAtt;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (GuitarAnalogEffectAudioProcessorEditor)
};
