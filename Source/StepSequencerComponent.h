#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <cstdint>
#include <functional>

class StepSequencerComponent final : public juce::Component
{
public:
  static constexpr int kNumSteps = 16;

  StepSequencerComponent();
  ~StepSequencerComponent() override;

  void paint(juce::Graphics& g) override;
  void resized() override;

  void mouseDown(const juce::MouseEvent& event) override;
  void mouseDrag(const juce::MouseEvent& event) override;
  void mouseUp(const juce::MouseEvent& event) override;

  void setPatternMask(uint16_t mask);
  uint16_t getPatternMask() const noexcept;

  std::function<void(uint16_t)> onPatternChanged;

  static uint16_t rotateLeft(uint16_t mask) noexcept;
  static uint16_t rotateRight(uint16_t mask) noexcept;

private:
  int getStepIndexAt(juce::Point<float> position) const noexcept;
  juce::Rectangle<int> getStepBounds(int stepIndex) const noexcept;

  bool isStepOn(int stepIndex) const noexcept;
  void setStep(int stepIndex, bool on);

  void sendPatternChanged();

  uint16_t mask_{0};

  int dragLastStep_ = -1;
  bool dragPaintValue_ = false;

  JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(StepSequencerComponent)
};
