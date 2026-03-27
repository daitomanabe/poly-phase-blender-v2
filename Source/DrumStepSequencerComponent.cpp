#include "DrumStepSequencerComponent.h"

#include "UiLookAndFeel.h"

namespace
{
constexpr int kOuterPad = 10;
constexpr int kHeaderHeight = 18;
constexpr int kLaneLabelWidth = 56;
constexpr int kCellGap = 4;

juce::Colour laneAccent(int lane)
{
  // Subtle per-lane tint (808-ish vibe).
  static const juce::Colour colours[] = {
      juce::Colour{0xff62d2a2}, // BD
      juce::Colour{0xffff6b6b}, // SD
      juce::Colour{0xff6c8ebf}, // CH
      juce::Colour{0xfff6c453}, // OH
      juce::Colour{0xffb38bff}, // LT
      juce::Colour{0xff4dd6ff}, // MT
      juce::Colour{0xfff59cff}, // CP
      juce::Colour{0xffb0bec5}, // RS
  };

  return colours[juce::jlimit(0, 7, lane)];
}
} // namespace

DrumStepSequencerComponent::DrumStepSequencerComponent()
{
  setInterceptsMouseClicks(true, true);
  setMouseCursor(juce::MouseCursor::PointingHandCursor);
  setWantsKeyboardFocus(true);

  laneLabels_ = {"BD", "SD", "CH", "OH", "LT", "MT", "CP", "RS"};
}

DrumStepSequencerComponent::~DrumStepSequencerComponent() = default;

void DrumStepSequencerComponent::paint(juce::Graphics& g)
{
  const auto bounds = getLocalBounds();

  g.setColour(UiLookAndFeel::colPanel());
  g.fillRoundedRectangle(bounds.toFloat(), 4.0f);
  g.setColour(UiLookAndFeel::colStroke());
  g.drawRoundedRectangle(bounds.toFloat().reduced(0.5f), 4.0f, 1.0f);

  const auto content = getContentBounds();
  const auto header = getHeaderBounds();
  const auto grid = getGridBounds();

  g.setColour(UiLookAndFeel::colPanel2());
  g.fillRoundedRectangle(content.toFloat(), 4.0f);

  if (playheadStep_ >= 0 && playheadStep_ < stepCount_)
  {
    auto column = getCellBounds(0, playheadStep_);
    column.setY(grid.getY());
    column.setHeight(grid.getHeight());
    column = column.expanded(kCellGap / 2, 0).getIntersection(grid);

    g.setColour(UiLookAndFeel::colText().withAlpha(0.035f));
    g.fillRect(column);
  }

  // Header step numbers
  g.setColour(UiLookAndFeel::colMuted());
  g.setFont(juce::Font(juce::FontOptions(11.0f, juce::Font::bold)));

  for (int step = 0; step < stepCount_; ++step)
  {
    auto cell = getCellBounds(0, step);
    cell.setY(header.getY());
    cell.setHeight(header.getHeight());

    const bool isMajor = (stepCount_ == 16) ? (step % 4 == 0) : (step % 6 == 0);
    if (isMajor)
      g.setColour(UiLookAndFeel::colText().withAlpha(0.90f));
    else
      g.setColour(UiLookAndFeel::colFaint());

    g.drawText(juce::String(step + 1), cell, juce::Justification::centred, false);
  }

  // Vertical grouping lines
  g.setColour(UiLookAndFeel::colStroke());
  for (int step = 0; step <= stepCount_; ++step)
  {
    const bool isMajor = (stepCount_ == 16) ? (step % 4 == 0) : (step % 6 == 0);
    if (!isMajor || step == 0 || step == stepCount_)
      continue;

    auto cell = getCellBounds(0, step);
    const int x = cell.getX() - (kCellGap / 2);
    g.drawLine(static_cast<float>(x), static_cast<float>(grid.getY()), static_cast<float>(x), static_cast<float>(grid.getBottom()));
  }

  // Lane labels + cells
  for (int lane = 0; lane < kNumLanes; ++lane)
  {
    auto labelBounds = getLaneLabelBounds(lane);

    const auto tint = laneAccent(lane);
    g.setColour(tint.withAlpha(0.18f));
    g.fillRoundedRectangle(labelBounds.toFloat(), 4.0f);

    g.setColour(UiLookAndFeel::colText());
    g.setFont(juce::Font(juce::FontOptions(12.0f, juce::Font::bold)));
    g.drawText(laneLabels_[static_cast<size_t>(lane)], labelBounds.reduced(6, 0), juce::Justification::centredLeft, false);

    for (int step = 0; step < stepCount_; ++step)
    {
      const auto bit = 1u << static_cast<uint32_t>(step);
      const bool accented = (laneAccentMasks_[static_cast<size_t>(lane)] & bit) != 0u;
      const bool on = isStepOn(lane, step) || accented;
      auto cell = getCellBounds(lane, step);

      const auto fill = on ? tint.withAlpha(accented ? 0.42f : 0.25f) : UiLookAndFeel::colBg();
      const auto stroke = on ? tint.withAlpha(accented ? 0.95f : 0.75f) : UiLookAndFeel::colStroke();

      g.setColour(fill);
      g.fillRoundedRectangle(cell.toFloat(), 4.0f);

      g.setColour(stroke);
      g.drawRoundedRectangle(cell.toFloat(), 4.0f, 1.0f);

      if (accented)
      {
        auto dot = cell.toFloat().reduced(cell.getWidth() * 0.32f, cell.getHeight() * 0.32f);
        g.setColour(tint.withAlpha(0.9f));
        g.fillEllipse(dot);
      }
    }
  }

  if (playheadStep_ >= 0 && playheadStep_ < stepCount_)
  {
    g.setColour(UiLookAndFeel::colText().withAlpha(0.75f));

    auto headerCell = getCellBounds(0, playheadStep_);
    headerCell.setY(header.getY());
    headerCell.setHeight(header.getHeight());
    g.drawRoundedRectangle(headerCell.toFloat().reduced(0.5f, 0.5f), 4.0f, 2.0f);

    for (int lane = 0; lane < kNumLanes; ++lane)
    {
      auto cell = getCellBounds(lane, playheadStep_);
      g.drawRoundedRectangle(cell.toFloat().reduced(0.5f, 0.5f), 4.0f, 2.0f);
    }
  }
}

void DrumStepSequencerComponent::resized()
{
}

void DrumStepSequencerComponent::mouseDown(const juce::MouseEvent& event)
{
  const auto cell = hitTestCell(event.position);
  if (cell.lane < 0 || cell.step < 0)
    return;

  grabKeyboardFocus();

  if (onEditGestureStart != nullptr)
    onEditGestureStart();

  dragLastLane_ = cell.lane;
  dragLastStep_ = cell.step;

  const bool isRightClick = event.mods.isRightButtonDown() || event.mods.isCtrlDown();
  if (isRightClick)
  {
    dragPaintLevel_ = 0;
    setStepLevel(cell.lane, cell.step, 0);
  }
  else
  {
    const int current = getStepLevel(cell.lane, cell.step);
    const int next = (current + 1) % 3;
    dragPaintLevel_ = next;
    setStepLevel(cell.lane, cell.step, next);
  }

  emitLaneChanged(cell.lane);
  repaint();
}

void DrumStepSequencerComponent::mouseDrag(const juce::MouseEvent& event)
{
  const auto cell = hitTestCell(event.position);
  if (cell.lane < 0 || cell.step < 0)
    return;

  if (cell.lane == dragLastLane_ && cell.step == dragLastStep_)
    return;

  dragLastLane_ = cell.lane;
  dragLastStep_ = cell.step;

  if (getStepLevel(cell.lane, cell.step) != dragPaintLevel_)
  {
    setStepLevel(cell.lane, cell.step, dragPaintLevel_);
    emitLaneChanged(cell.lane);
    repaint();
  }
}

void DrumStepSequencerComponent::mouseUp(const juce::MouseEvent&)
{
  dragLastLane_ = -1;
  dragLastStep_ = -1;

  if (onEditGestureEnd != nullptr)
    onEditGestureEnd();
}

void DrumStepSequencerComponent::setStepCount(int steps)
{
  const int clamped = (steps <= 16) ? 16 : 24;
  if (stepCount_ == clamped)
    return;

  stepCount_ = clamped;
  const auto active = maskForSteps(stepCount_);
  for (auto& lane : laneMasks_)
    lane &= active;
  for (auto& lane : laneAccentMasks_)
    lane &= active;
  for (int lane = 0; lane < kNumLanes; ++lane)
    laneAccentMasks_[static_cast<size_t>(lane)] &= laneMasks_[static_cast<size_t>(lane)];

  playheadStep_ = juce::jlimit(-1, stepCount_ - 1, playheadStep_);
  repaint();
}

int DrumStepSequencerComponent::getStepCount() const noexcept
{
  return stepCount_;
}

void DrumStepSequencerComponent::setLaneMask(int lane, uint32_t mask)
{
  if (lane < 0 || lane >= kNumLanes)
    return;

  laneMasks_[static_cast<size_t>(lane)] = mask & maskForSteps(stepCount_);
  laneAccentMasks_[static_cast<size_t>(lane)] &= laneMasks_[static_cast<size_t>(lane)];
  repaint();
}

uint32_t DrumStepSequencerComponent::getLaneMask(int lane) const noexcept
{
  if (lane < 0 || lane >= kNumLanes)
    return 0;
  return laneMasks_[static_cast<size_t>(lane)];
}

void DrumStepSequencerComponent::setLaneAccentMask(int lane, uint32_t mask)
{
  if (lane < 0 || lane >= kNumLanes)
    return;

  laneAccentMasks_[static_cast<size_t>(lane)] = mask & maskForSteps(stepCount_);
  laneMasks_[static_cast<size_t>(lane)] |= laneAccentMasks_[static_cast<size_t>(lane)];
  repaint();
}

uint32_t DrumStepSequencerComponent::getLaneAccentMask(int lane) const noexcept
{
  if (lane < 0 || lane >= kNumLanes)
    return 0;
  return laneAccentMasks_[static_cast<size_t>(lane)];
}

void DrumStepSequencerComponent::setLaneLabels(const std::array<juce::String, kNumLanes>& labels)
{
  laneLabels_ = labels;
  repaint();
}

const std::array<juce::String, DrumStepSequencerComponent::kNumLanes>& DrumStepSequencerComponent::getLaneLabels() const noexcept
{
  return laneLabels_;
}

void DrumStepSequencerComponent::setPlayheadStep(int step)
{
  const int clamped = juce::jlimit(-1, stepCount_ - 1, step);
  if (playheadStep_ == clamped)
    return;
  playheadStep_ = clamped;
  repaint();
}

int DrumStepSequencerComponent::getPlayheadStep() const noexcept
{
  return playheadStep_;
}

uint32_t DrumStepSequencerComponent::rotateLeft(uint32_t mask, int stepCount) noexcept
{
  const auto active = maskForSteps(stepCount);
  const uint32_t m = mask & active;
  const uint32_t msb = (m >> (stepCount - 1)) & 0x1u;
  return ((m << 1u) & active) | msb;
}

uint32_t DrumStepSequencerComponent::rotateRight(uint32_t mask, int stepCount) noexcept
{
  const auto active = maskForSteps(stepCount);
  const uint32_t m = mask & active;
  const uint32_t lsb = m & 0x1u;
  return (m >> 1u) | (lsb << (stepCount - 1));
}

uint32_t DrumStepSequencerComponent::maskForSteps(int stepCount) noexcept
{
  const int steps = (stepCount <= 16) ? 16 : 24;
  return (steps >= 32) ? 0xffffffffu : ((1u << static_cast<uint32_t>(steps)) - 1u);
}

juce::Rectangle<int> DrumStepSequencerComponent::getContentBounds() const noexcept
{
  return getLocalBounds().reduced(kOuterPad, kOuterPad);
}

juce::Rectangle<int> DrumStepSequencerComponent::getHeaderBounds() const noexcept
{
  auto content = getContentBounds();
  content.removeFromLeft(kLaneLabelWidth + kCellGap);
  return content.removeFromTop(kHeaderHeight);
}

juce::Rectangle<int> DrumStepSequencerComponent::getGridBounds() const noexcept
{
  auto content = getContentBounds();
  content.removeFromTop(kHeaderHeight + kCellGap);
  return content;
}

juce::Rectangle<int> DrumStepSequencerComponent::getLaneLabelBounds(int lane) const noexcept
{
  auto grid = getGridBounds();
  const int rowH = (grid.getHeight() - (kCellGap * (kNumLanes - 1))) / kNumLanes;
  // DAW-style: put BD at the bottom (lane 0) and go up from there.
  const int row = (kNumLanes - 1) - lane;
  const int y = grid.getY() + row * (rowH + kCellGap);
  return {getContentBounds().getX(), y, kLaneLabelWidth, rowH};
}

juce::Rectangle<int> DrumStepSequencerComponent::getCellBounds(int lane, int step) const noexcept
{
  auto grid = getGridBounds();
  const int rowH = (grid.getHeight() - (kCellGap * (kNumLanes - 1))) / kNumLanes;

  const int gridX = getContentBounds().getX() + kLaneLabelWidth + kCellGap;
  const int gridW = getContentBounds().getRight() - gridX;
  const int cellW = (gridW - (kCellGap * (stepCount_ - 1))) / stepCount_;

  const int x = gridX + step * (cellW + kCellGap);
  // DAW-style: put BD at the bottom (lane 0) and go up from there.
  const int row = (kNumLanes - 1) - lane;
  const int y = grid.getY() + row * (rowH + kCellGap);

  return {x, y, cellW, rowH};
}

DrumStepSequencerComponent::Cell DrumStepSequencerComponent::hitTestCell(juce::Point<float> position) const noexcept
{
  const auto grid = getGridBounds().toFloat();
  if (!grid.contains(position))
    return {};

  for (int lane = 0; lane < kNumLanes; ++lane)
  {
    for (int step = 0; step < stepCount_; ++step)
    {
      if (getCellBounds(lane, step).toFloat().contains(position))
        return {lane, step};
    }
  }

  return {};
}

bool DrumStepSequencerComponent::isStepOn(int lane, int step) const noexcept
{
  if (lane < 0 || lane >= kNumLanes || step < 0 || step >= stepCount_)
    return false;

  const auto bit = 1u << static_cast<uint32_t>(step);
  return (laneMasks_[static_cast<size_t>(lane)] & bit) != 0u;
}

int DrumStepSequencerComponent::getStepLevel(int lane, int step) const noexcept
{
  if (lane < 0 || lane >= kNumLanes || step < 0 || step >= stepCount_)
    return 0;

  const auto bit = 1u << static_cast<uint32_t>(step);
  const auto laneIndex = static_cast<size_t>(lane);

  if ((laneAccentMasks_[laneIndex] & bit) != 0u)
    return 2;
  if ((laneMasks_[laneIndex] & bit) != 0u)
    return 1;
  return 0;
}

void DrumStepSequencerComponent::setStepLevel(int lane, int step, int level)
{
  if (lane < 0 || lane >= kNumLanes || step < 0 || step >= stepCount_)
    return;

  const auto bit = 1u << static_cast<uint32_t>(step);
  const auto laneIndex = static_cast<size_t>(lane);

  level = juce::jlimit(0, 2, level);

  auto& mask = laneMasks_[laneIndex];
  auto& accents = laneAccentMasks_[laneIndex];

  switch (level)
  {
    case 0:
      mask &= ~bit;
      accents &= ~bit;
      break;
    case 1:
      mask |= bit;
      accents &= ~bit;
      break;
    case 2:
      mask |= bit;
      accents |= bit;
      break;
    default:
      break;
  }

  mask &= maskForSteps(stepCount_);
  accents &= maskForSteps(stepCount_);
  accents &= mask;
}

void DrumStepSequencerComponent::emitLaneChanged(int lane)
{
  if (onLaneStateChanged != nullptr)
    onLaneStateChanged(lane, laneMasks_[static_cast<size_t>(lane)], laneAccentMasks_[static_cast<size_t>(lane)]);
}
