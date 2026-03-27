#include "ModeToggleComponent.h"

#include "UiLookAndFeel.h"

#include <cmath>

ModeToggleComponent::ModeToggleComponent(PolyPhaseBlenderAudioProcessor& processorToUse)
    : processor(processorToUse)
{
  setInterceptsMouseClicks(true, true);
  setMouseCursor(juce::MouseCursor::PointingHandCursor);
  startTimerHz(20);
}

ModeToggleComponent::~ModeToggleComponent() = default;

int ModeToggleComponent::getModeIndex() const
{
  return static_cast<int>(std::round(processor.apvts.getRawParameterValue("mode")->load()));
}

void ModeToggleComponent::setModeIndex(int index)
{
  auto* param = processor.apvts.getParameter("mode");
  if (param == nullptr)
    return;

  const auto normalized = param->convertTo0to1(static_cast<float>(index));
  param->beginChangeGesture();
  param->setValueNotifyingHost(normalized);
  param->endChangeGesture();
}

void ModeToggleComponent::paint(juce::Graphics& g)
{
  auto bounds = getLocalBounds().toFloat();
  const float r = 4.0f;

  g.setColour(UiLookAndFeel::colStroke());
  g.drawRoundedRectangle(bounds.reduced(0.5f), r, 1.0f);

  const int modeIndex = lastModeIndex_ >= 0 ? lastModeIndex_ : getModeIndex();
  const bool isSync = (modeIndex == 0);

  const auto leftSeg = bounds.removeFromLeft(bounds.getWidth() * 0.5f);
  const auto rightSeg = bounds;

  const auto highlight = UiLookAndFeel::colWarn().withAlpha(0.14f);

  g.setColour(highlight);
  g.fillRoundedRectangle(isSync ? leftSeg.reduced(1.0f) : rightSeg.reduced(1.0f), std::max(0.0f, r - 1.0f));

  g.setFont(juce::Font(juce::FontOptions(12.0f, juce::Font::bold)));

  g.setColour(isSync ? UiLookAndFeel::colText() : UiLookAndFeel::colMuted());
  g.drawFittedText("Sync", leftSeg.toNearestInt(), juce::Justification::centred, 1);

  g.setColour(!isSync ? UiLookAndFeel::colText() : UiLookAndFeel::colMuted());
  g.drawFittedText("Phase", rightSeg.toNearestInt(), juce::Justification::centred, 1);
}

void ModeToggleComponent::mouseDown(const juce::MouseEvent& event)
{
  const auto b = getLocalBounds();
  const int midX = b.getX() + (b.getWidth() / 2);
  const int nextIndex = (event.position.x < static_cast<float>(midX)) ? 0 : 1;
  setModeIndex(nextIndex);
}

void ModeToggleComponent::resized()
{
}

void ModeToggleComponent::timerCallback()
{
  const int idx = getModeIndex();
  if (idx != lastModeIndex_)
  {
    lastModeIndex_ = idx;
    repaint();
  }
}
