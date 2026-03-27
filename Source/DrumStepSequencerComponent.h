#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <array>
#include <cstdint>
#include <functional>

class DrumStepSequencerComponent final : public juce::Component
{
public:
  static constexpr int kNumLanes = 8;

  DrumStepSequencerComponent();
  ~DrumStepSequencerComponent() override;

  void paint(juce::Graphics& g) override;
  void resized() override;

  void mouseDown(const juce::MouseEvent& event) override;
  void mouseDrag(const juce::MouseEvent& event) override;
  void mouseUp(const juce::MouseEvent& event) override;

  void setStepCount(int steps);
  int getStepCount() const noexcept;

  void setLaneMask(int lane, uint32_t mask);
  uint32_t getLaneMask(int lane) const noexcept;

  void setLaneAccentMask(int lane, uint32_t mask);
  uint32_t getLaneAccentMask(int lane) const noexcept;

  void setLaneLabels(const std::array<juce::String, kNumLanes>& labels);
  const std::array<juce::String, kNumLanes>& getLaneLabels() const noexcept;

  void setPlayheadStep(int step);
  int getPlayheadStep() const noexcept;

  std::function<void()> onEditGestureStart;
  std::function<void()> onEditGestureEnd;
  std::function<void(int lane, uint32_t mask, uint32_t accentMask)> onLaneStateChanged;

  static uint32_t rotateLeft(uint32_t mask, int stepCount) noexcept;
  static uint32_t rotateRight(uint32_t mask, int stepCount) noexcept;
  static uint32_t maskForSteps(int stepCount) noexcept;

private:
  struct Cell
  {
    int lane = -1;
    int step = -1;
  };

  juce::Rectangle<int> getContentBounds() const noexcept;
  juce::Rectangle<int> getGridBounds() const noexcept;
  juce::Rectangle<int> getHeaderBounds() const noexcept;
  juce::Rectangle<int> getLaneLabelBounds(int lane) const noexcept;
  juce::Rectangle<int> getCellBounds(int lane, int step) const noexcept;

  Cell hitTestCell(juce::Point<float> position) const noexcept;

  bool isStepOn(int lane, int step) const noexcept;
  int getStepLevel(int lane, int step) const noexcept;
  void setStepLevel(int lane, int step, int level);
  void emitLaneChanged(int lane);

  int stepCount_ = 16;
  std::array<uint32_t, kNumLanes> laneMasks_{};
  std::array<uint32_t, kNumLanes> laneAccentMasks_{};
  std::array<juce::String, kNumLanes> laneLabels_{};

  int playheadStep_ = -1;

  int dragLastLane_ = -1;
  int dragLastStep_ = -1;
  int dragPaintLevel_ = 0;

  JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(DrumStepSequencerComponent)
};
