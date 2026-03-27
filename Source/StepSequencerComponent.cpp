#include "StepSequencerComponent.h"

#include "UiLookAndFeel.h"

StepSequencerComponent::StepSequencerComponent()
{
  setInterceptsMouseClicks(true, true);
  setMouseCursor(juce::MouseCursor::PointingHandCursor);
}

StepSequencerComponent::~StepSequencerComponent() = default;

void StepSequencerComponent::paint(juce::Graphics& g)
{
  const auto bounds = getLocalBounds();

  g.setColour(UiLookAndFeel::colPanel2());
  g.fillRoundedRectangle(bounds.toFloat(), 4.0f);
  g.setColour(UiLookAndFeel::colStroke());
  g.drawRoundedRectangle(bounds.toFloat().reduced(0.5f), 4.0f, 1.0f);

  for (int i = 0; i < kNumSteps; ++i)
  {
    auto cell = getStepBounds(i);

    const bool on = isStepOn(i);
    const auto fill = on ? UiLookAndFeel::colAccent().withAlpha(0.18f) : UiLookAndFeel::colBg();
    const auto stroke = on ? UiLookAndFeel::colAccent().withAlpha(0.85f) : UiLookAndFeel::colStroke();

    g.setColour(fill);
    g.fillRoundedRectangle(cell.toFloat(), 4.0f);

    g.setColour(stroke);
    g.drawRoundedRectangle(cell.toFloat(), 4.0f, 1.0f);

    g.setColour(UiLookAndFeel::colMuted());
    g.setFont(juce::Font(juce::FontOptions(11.0f)));
    g.drawText(juce::String(i + 1), cell.reduced(2), juce::Justification::centredBottom, false);
  }
}

void StepSequencerComponent::resized()
{
}

void StepSequencerComponent::mouseDown(const juce::MouseEvent& event)
{
  const auto stepIndex = getStepIndexAt(event.position);
  if (stepIndex < 0)
    return;

  dragLastStep_ = stepIndex;

  const bool isRightClick = event.mods.isRightButtonDown() || event.mods.isCtrlDown();
  if (isRightClick)
  {
    dragPaintValue_ = false;
    setStep(stepIndex, false);
  }
  else
  {
    const bool next = !isStepOn(stepIndex);
    dragPaintValue_ = next;
    setStep(stepIndex, next);
  }

  sendPatternChanged();
  repaint();
}

void StepSequencerComponent::mouseDrag(const juce::MouseEvent& event)
{
  const auto stepIndex = getStepIndexAt(event.position);
  if (stepIndex < 0 || stepIndex == dragLastStep_)
    return;

  dragLastStep_ = stepIndex;

  if (isStepOn(stepIndex) != dragPaintValue_)
  {
    setStep(stepIndex, dragPaintValue_);
    sendPatternChanged();
    repaint();
  }
}

void StepSequencerComponent::mouseUp(const juce::MouseEvent&)
{
  dragLastStep_ = -1;
}

void StepSequencerComponent::setPatternMask(uint16_t mask)
{
  mask_ = mask;
  repaint();
}

uint16_t StepSequencerComponent::getPatternMask() const noexcept
{
  return mask_;
}

uint16_t StepSequencerComponent::rotateLeft(uint16_t mask) noexcept
{
  const auto m = static_cast<uint32_t>(mask);
  return static_cast<uint16_t>(((m << 1u) & 0xffffu) | ((m >> 15u) & 0x1u));
}

uint16_t StepSequencerComponent::rotateRight(uint16_t mask) noexcept
{
  const auto m = static_cast<uint32_t>(mask);
  return static_cast<uint16_t>((m >> 1u) | ((m & 0x1u) << 15u));
}

int StepSequencerComponent::getStepIndexAt(juce::Point<float> position) const noexcept
{
  for (int i = 0; i < kNumSteps; ++i)
  {
    if (getStepBounds(i).toFloat().contains(position))
      return i;
  }

  return -1;
}

juce::Rectangle<int> StepSequencerComponent::getStepBounds(int stepIndex) const noexcept
{
  const auto bounds = getLocalBounds().reduced(10, 10);
  const int gap = 6;

  const int totalGap = gap * (kNumSteps - 1);
  const int cellW = (bounds.getWidth() - totalGap) / kNumSteps;
  const int cellH = juce::jmin(bounds.getHeight(), 64);

  const int x = bounds.getX() + stepIndex * (cellW + gap);
  const int y = bounds.getCentreY() - (cellH / 2);

  return {x, y, cellW, cellH};
}

bool StepSequencerComponent::isStepOn(int stepIndex) const noexcept
{
  if (stepIndex < 0 || stepIndex >= kNumSteps)
    return false;

  return (mask_ & (static_cast<uint16_t>(1u) << static_cast<uint16_t>(stepIndex))) != 0;
}

void StepSequencerComponent::setStep(int stepIndex, bool on)
{
  if (stepIndex < 0 || stepIndex >= kNumSteps)
    return;

  const auto bit = static_cast<uint16_t>(1u) << static_cast<uint16_t>(stepIndex);
  if (on)
    mask_ |= bit;
  else
    mask_ &= static_cast<uint16_t>(~bit);
}

void StepSequencerComponent::sendPatternChanged()
{
  if (onPatternChanged != nullptr)
    onPatternChanged(mask_);
}
