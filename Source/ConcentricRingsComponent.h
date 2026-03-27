#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include "PluginProcessor.h"

class ConcentricRingsComponent final : public juce::Component, private juce::Timer
{
public:
  explicit ConcentricRingsComponent(PolyPhaseBlenderAudioProcessor&);
  ~ConcentricRingsComponent() override;

  void paint(juce::Graphics& g) override;
  void resized() override;

private:
  void timerCallback() override;

  PolyPhaseBlenderAudioProcessor& processor;

  JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ConcentricRingsComponent)
};

