#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include "PluginProcessor.h"

class ModeToggleComponent final : public juce::Component, private juce::Timer
{
public:
  explicit ModeToggleComponent(PolyPhaseBlenderAudioProcessor& processorToUse);
  ~ModeToggleComponent() override;

  void paint(juce::Graphics& g) override;
  void mouseDown(const juce::MouseEvent& event) override;
  void resized() override;

private:
  void timerCallback() override;

  void setModeIndex(int index);
  int getModeIndex() const;

  PolyPhaseBlenderAudioProcessor& processor;
  int lastModeIndex_ = -1;

  JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ModeToggleComponent)
};

