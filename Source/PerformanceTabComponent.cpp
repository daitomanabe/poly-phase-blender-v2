#include "PerformanceTabComponent.h"

#include "UiLookAndFeel.h"

#include <cmath>
#include <limits>

namespace
{
class CustomRatioEditorComponent final : public juce::Component
{
public:
  explicit CustomRatioEditorComponent(juce::AudioProcessorValueTreeState& apvts)
  {
    aPill_.setContentComponent(&aSlider_);
    bPill_.setContentComponent(&bSlider_);

    aSlider_.setSliderStyle(juce::Slider::LinearHorizontal);
    aSlider_.setTextBoxStyle(juce::Slider::TextBoxRight, false, 60, 22);
    aSlider_.setNumDecimalPlacesToDisplay(0);

    bSlider_.setSliderStyle(juce::Slider::LinearHorizontal);
    bSlider_.setTextBoxStyle(juce::Slider::TextBoxRight, false, 60, 22);
    bSlider_.setNumDecimalPlacesToDisplay(0);

    addAndMakeVisible(aPill_);
    addAndMakeVisible(bPill_);

    aAttachment_ = std::make_unique<SliderAttachment>(apvts, "customRatioNumerator", aSlider_);
    bAttachment_ = std::make_unique<SliderAttachment>(apvts, "customRatioDenominator", bSlider_);

    setSize(260, 104);
  }

  void resized() override
  {
    auto bounds = getLocalBounds().reduced(10);
    aPill_.setBounds(bounds.removeFromTop(44).reduced(0, 4));
    bounds.removeFromTop(8);
    bPill_.setBounds(bounds.removeFromTop(44).reduced(0, 4));
  }

private:
  using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;

  LabeledPillComponent aPill_{"A"};
  juce::Slider aSlider_;
  LabeledPillComponent bPill_{"B"};
  juce::Slider bSlider_;

  std::unique_ptr<SliderAttachment> aAttachment_;
  std::unique_ptr<SliderAttachment> bAttachment_;

  JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(CustomRatioEditorComponent)
};
} // namespace

void PerformanceTabComponent::SliderAndRightLabelComponent::setComponents(juce::Slider* slider,
                                                                          juce::Label* rightLabel,
                                                                          int rightLabelWidth)
{
  slider_ = slider;
  rightLabel_ = rightLabel;
  rightLabelWidth_ = rightLabelWidth;

  if (slider_ != nullptr)
    addAndMakeVisible(slider_);
  if (rightLabel_ != nullptr)
    addAndMakeVisible(rightLabel_);

  resized();
}

void PerformanceTabComponent::SliderAndRightLabelComponent::resized()
{
  auto b = getLocalBounds();

  if (rightLabel_ != nullptr)
  {
    const int w = juce::jmax(0, rightLabelWidth_);
    rightLabel_->setBounds(b.removeFromRight(w));
    b.removeFromRight(8);
  }

  if (slider_ != nullptr)
    slider_->setBounds(b);
}

void PerformanceTabComponent::RatioPillContentComponent::setComponents(juce::ComboBox* ratioBox, juce::TextButton* editButton)
{
  ratioBox_ = ratioBox;
  editButton_ = editButton;

  if (ratioBox_ != nullptr)
    addAndMakeVisible(ratioBox_);
  if (editButton_ != nullptr)
    addAndMakeVisible(editButton_);

  resized();
}

void PerformanceTabComponent::RatioPillContentComponent::resized()
{
  auto b = getLocalBounds();

  if (editButton_ != nullptr && editButton_->isVisible())
  {
    constexpr int kButtonW = 64;
    editButton_->setBounds(b.removeFromRight(kButtonW));
    b.removeFromRight(8);
  }

  if (ratioBox_ != nullptr)
    ratioBox_->setBounds(b);
}

PerformanceTabComponent::PerformanceTabComponent(PolyPhaseBlenderAudioProcessor& p)
    : processor(p)
    , modeToggle_(p)
    , rings_(p)
{
  hostStatusLabel_.setText("Clock: -- BPM · Stopped", juce::dontSendNotification);
  hostStatusLabel_.setColour(juce::Label::textColourId, UiLookAndFeel::colText());
  hostStatusLabel_.setJustificationType(juce::Justification::left);

  playButton_.setClickingTogglesState(true);
  playButton_.setMouseCursor(juce::MouseCursor::PointingHandCursor);

  clockPill_.setContentComponent(&clockBox_);
  clockBox_.addItem("Auto", 1);
  clockBox_.addItem("Host", 2);
  clockBox_.addItem("Internal", 3);

  bpmPill_.setContentComponent(&bpmSlider_);
  bpmSlider_.setSliderStyle(juce::Slider::LinearHorizontal);
  bpmSlider_.setTextBoxStyle(juce::Slider::TextBoxRight, false, 70, 22);
  bpmSlider_.setNumDecimalPlacesToDisplay(0);

  midiDevicePill_.setContentComponent(&midiDeviceLabel_);
  midiDeviceLabel_.setText("—", juce::dontSendNotification);
  midiDeviceLabel_.setColour(juce::Label::textColourId, UiLookAndFeel::colText());
  midiDeviceLabel_.setJustificationType(juce::Justification::centredLeft);
  midiDeviceLabel_.setFont(juce::Font(juce::FontOptions(13.0f, juce::Font::bold)));

  modePill_.setContentComponent(&modeToggle_);

  ratioPillContent_.setComponents(&ratioBox_, &ratioEditButton_);
  ratioPill_.setContentComponent(&ratioPillContent_);
  ratioBox_.addItem("1:1", 1);
  ratioBox_.addItem("3:2", 2);
  ratioBox_.addItem("4:3", 3);
  ratioBox_.addItem("5:4", 4);
  ratioBox_.addItem("2:1", 5);
  ratioBox_.addItem("3:1", 6);
  ratioBox_.addItem("5:3", 7);
  ratioBox_.addItem("Custom", 8);
  ratioEditButton_.setVisible(false);
  ratioEditButton_.onClick = [this] { showCustomRatioCallout(); };
  ratioBox_.onChange = [this] {
    updateCustomRatioUi();
    if (ratioEditButton_.isVisible() && ratioBox_.hasKeyboardFocus(true))
      showCustomRatioCallout();
  };

  loopPill_.setContentComponent(&loopBox_);
  loopBox_.addItem("Independent", 1);
  loopBox_.addItem("Mutual Reset", 2);

  crossfaderLabel_.setText("Crossfader X (Base ⇄ Compound)", juce::dontSendNotification);
  crossfaderLabel_.setColour(juce::Label::textColourId, UiLookAndFeel::colText());
  crossfaderLabel_.setJustificationType(juce::Justification::left);

  crossfaderSlider_.setSliderStyle(juce::Slider::LinearHorizontal);
  crossfaderSlider_.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);

  densityLabel_.setText("Density", juce::dontSendNotification);
  densityLabel_.setColour(juce::Label::textColourId, UiLookAndFeel::colText());
  densityLabel_.setJustificationType(juce::Justification::left);

  densitySlider_.setSliderStyle(juce::Slider::LinearVertical);
  densitySlider_.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);

  crossfaderValuePill_.setContentComponent(&crossfaderValueLabel_);
  crossfaderValueLabel_.setText("0.00", juce::dontSendNotification);
  crossfaderValueLabel_.setColour(juce::Label::textColourId, UiLookAndFeel::colText());
  crossfaderValueLabel_.setJustificationType(juce::Justification::centredRight);
  crossfaderValueLabel_.setFont(juce::Font(juce::FontOptions(14.0f, juce::Font::bold)));

  crossfaderBaseLabel_.setText("Base", juce::dontSendNotification);
  crossfaderBaseLabel_.setColour(juce::Label::textColourId, UiLookAndFeel::colMuted());
  crossfaderBaseLabel_.setJustificationType(juce::Justification::centredLeft);
  crossfaderBaseLabel_.setFont(juce::Font(juce::FontOptions(12.0f, juce::Font::bold)));

  crossfaderCompoundLabel_.setText("Compound", juce::dontSendNotification);
  crossfaderCompoundLabel_.setColour(juce::Label::textColourId, UiLookAndFeel::colMuted());
  crossfaderCompoundLabel_.setJustificationType(juce::Justification::centredRight);
  crossfaderCompoundLabel_.setFont(juce::Font(juce::FontOptions(12.0f, juce::Font::bold)));

  densityValuePill_.setContentComponent(&densityValueLabel_);
  densityValueLabel_.setText("1.00", juce::dontSendNotification);
  densityValueLabel_.setColour(juce::Label::textColourId, UiLookAndFeel::colText());
  densityValueLabel_.setJustificationType(juce::Justification::centredRight);
  densityValueLabel_.setFont(juce::Font(juce::FontOptions(14.0f, juce::Font::bold)));

  outputLabel_.setText("Output (8-lane drum map)", juce::dontSendNotification);
  outputLabel_.setColour(juce::Label::textColourId, UiLookAndFeel::colText());
  outputLabel_.setJustificationType(juce::Justification::left);

  notePillContent_.setComponents(&noteSlider_, &noteNameLabel_, 52);
  notePill_.setContentComponent(&notePillContent_);
  noteSlider_.setSliderStyle(juce::Slider::LinearHorizontal);
  noteSlider_.setTextBoxStyle(juce::Slider::TextBoxRight, false, 70, 22);
  noteSlider_.setNumDecimalPlacesToDisplay(0);
  noteNameLabel_.setText("C2", juce::dontSendNotification);
  noteNameLabel_.setColour(juce::Label::textColourId, UiLookAndFeel::colMuted());
  noteNameLabel_.setJustificationType(juce::Justification::centredRight);
  noteNameLabel_.setFont(juce::Font(juce::FontOptions(12.0f, juce::Font::bold)));

  velocitySlider_.setSliderStyle(juce::Slider::LinearHorizontal);
  velocitySlider_.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
  velocitySlider_.setNumDecimalPlacesToDisplay(0);

  gateSlider_.setSliderStyle(juce::Slider::LinearHorizontal);
  gateSlider_.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);

  velocityValueLabel_.setText("100", juce::dontSendNotification);
  velocityValueLabel_.setColour(juce::Label::textColourId, UiLookAndFeel::colMuted());
  velocityValueLabel_.setJustificationType(juce::Justification::centredRight);
  velocityValueLabel_.setFont(juce::Font(juce::FontOptions(12.0f, juce::Font::bold)));

  velocityPillContent_.setComponents(&velocitySlider_, &velocityValueLabel_, 52);
  velocityPill_.setContentComponent(&velocityPillContent_);

  gateValueLabel_.setText("50%", juce::dontSendNotification);
  gateValueLabel_.setColour(juce::Label::textColourId, UiLookAndFeel::colMuted());
  gateValueLabel_.setJustificationType(juce::Justification::centredRight);
  gateValueLabel_.setFont(juce::Font(juce::FontOptions(12.0f, juce::Font::bold)));

  gatePillContent_.setComponents(&gateSlider_, &gateValueLabel_, 52);
  gatePill_.setContentComponent(&gatePillContent_);

  seedPill_.setContentComponent(&seedSlider_);
  seedSlider_.setSliderStyle(juce::Slider::LinearHorizontal);
  seedSlider_.setTextBoxStyle(juce::Slider::TextBoxRight, false, 120, 22);
  seedSlider_.setNumDecimalPlacesToDisplay(0);

  reseedButton_.setColour(juce::TextButton::buttonColourId, UiLookAndFeel::colWarn());

  reseedButton_.onClick = [this] {
    const int next = juce::Random::getSystemRandom().nextInt(std::numeric_limits<int>::max());
    seedSlider_.setValue(next, juce::sendNotificationSync);
  };

  crossfaderSlider_.onValueChange = [this] { updateCrossfaderValueLabel(); };
  densitySlider_.onValueChange = [this] { updateDensityValueLabel(); };
  velocitySlider_.onValueChange = [this] { updateVelocityValueLabel(); };
  gateSlider_.onValueChange = [this] { updateGateValueLabel(); };

  for (auto* c : {static_cast<juce::Component*>(&hostStatusLabel_),
                 static_cast<juce::Component*>(&playButton_),
                 static_cast<juce::Component*>(&clockPill_),
                 static_cast<juce::Component*>(&bpmPill_),
                 static_cast<juce::Component*>(&midiDevicePill_),
                 static_cast<juce::Component*>(&modePill_),
                 static_cast<juce::Component*>(&ratioPill_),
                 static_cast<juce::Component*>(&loopPill_),
                 static_cast<juce::Component*>(&rings_),
                 static_cast<juce::Component*>(&crossfaderLabel_),
                 static_cast<juce::Component*>(&crossfaderValuePill_),
                 static_cast<juce::Component*>(&crossfaderSlider_),
                 static_cast<juce::Component*>(&crossfaderBaseLabel_),
                 static_cast<juce::Component*>(&crossfaderCompoundLabel_),
                 static_cast<juce::Component*>(&densityLabel_),
                 static_cast<juce::Component*>(&densityValuePill_),
                 static_cast<juce::Component*>(&densitySlider_),
                 static_cast<juce::Component*>(&outputLabel_),
                 static_cast<juce::Component*>(&notePill_),
                 static_cast<juce::Component*>(&velocityPill_),
                 static_cast<juce::Component*>(&gatePill_),
                 static_cast<juce::Component*>(&seedPill_),
                 static_cast<juce::Component*>(&reseedButton_)})
  {
    addAndMakeVisible(c);
  }

  internalPlayAttachment_ = std::make_unique<ButtonAttachment>(processor.apvts, "internalPlay", playButton_);
  clockAttachment_ = std::make_unique<ComboBoxAttachment>(processor.apvts, "clockSource", clockBox_);
  internalBpmAttachment_ = std::make_unique<SliderAttachment>(processor.apvts, "internalBpm", bpmSlider_);

  ratioAttachment_ = std::make_unique<ComboBoxAttachment>(processor.apvts, "ratioPreset", ratioBox_);
  loopAttachment_ = std::make_unique<ComboBoxAttachment>(processor.apvts, "loopControl", loopBox_);
  crossfaderAttachment_ = std::make_unique<SliderAttachment>(processor.apvts, "crossfaderX", crossfaderSlider_);
  densityAttachment_ = std::make_unique<SliderAttachment>(processor.apvts, "density", densitySlider_);
  noteAttachment_ = std::make_unique<SliderAttachment>(processor.apvts, "outputNote", noteSlider_);
  velocityAttachment_ = std::make_unique<SliderAttachment>(processor.apvts, "outputVelocity", velocitySlider_);
  gateAttachment_ = std::make_unique<SliderAttachment>(processor.apvts, "gate", gateSlider_);
  seedAttachment_ = std::make_unique<SliderAttachment>(processor.apvts, "seed", seedSlider_);

  gateSlider_.textFromValueFunction = [](double value) {
    return juce::String(static_cast<int>(std::round(value * 100.0))) + "%";
  };

  startTimerHz(10);
  updateHostStatusLabel();
  updateTransportControls();
  updateMidiDeviceLabel();
  updateCustomRatioUi();
  updateCrossfaderValueLabel();
  updateDensityValueLabel();
  updateVelocityValueLabel();
  updateGateValueLabel();
  updateNoteNameLabel();
}

PerformanceTabComponent::~PerformanceTabComponent() = default;

void PerformanceTabComponent::paint(juce::Graphics& g)
{
  g.fillAll(UiLookAndFeel::colBg());

  const auto bounds = getLocalBounds().reduced(12);
  g.setColour(UiLookAndFeel::colPanel());
  g.fillRoundedRectangle(bounds.toFloat(), 4.0f);

  g.setColour(UiLookAndFeel::colStroke());
  g.drawRoundedRectangle(bounds.toFloat(), 4.0f, 1.0f);
}

void PerformanceTabComponent::resized()
{
  auto bounds = getLocalBounds().reduced(24);

  // Top row: status + mode + ratio + loop
  {
    auto top = bounds.removeFromTop(44);
    hostStatusLabel_.setBounds(top.removeFromLeft(260));
    top.removeFromLeft(12);

    auto placePill = [&](juce::Component& pill, int width, bool addGapAfter) {
      auto area = top.removeFromLeft(width);
      pill.setBounds(area.reduced(0, 4));
      if (addGapAfter)
        top.removeFromLeft(10);
    };

    placePill(modePill_, 160, true);
    placePill(ratioPill_, 190, true);
    placePill(loopPill_, 210, false);
  }

  bounds.removeFromTop(10);

  // Transport row: play + clock + bpm
  {
    auto row = bounds.removeFromTop(44);
    playButton_.setBounds(row.removeFromLeft(150).reduced(0, 6));
    row.removeFromLeft(10);
    clockPill_.setBounds(row.removeFromLeft(240).reduced(0, 4));
    row.removeFromLeft(10);
    bpmPill_.setBounds(row.removeFromLeft(250).reduced(0, 4));
    row.removeFromLeft(10);
    midiDevicePill_.setBounds(row.reduced(0, 4));
  }

  bounds.removeFromTop(10);

  // Visualization: concentric rings
  rings_.setBounds(bounds.removeFromTop(180));

  bounds.removeFromTop(10);

  // Middle: crossfader (left) + density (right)
  auto middle = bounds.removeFromTop(150);
  auto left = middle.removeFromLeft(middle.getWidth() - 130);
  auto right = middle;

  {
    auto header = left.removeFromTop(44);
    crossfaderValuePill_.setBounds(header.removeFromRight(140).reduced(0, 4));
    header.removeFromRight(10);
    crossfaderLabel_.setBounds(header);
  }

  left.removeFromTop(10);
  crossfaderSlider_.setBounds(left.removeFromTop(46));
  left.removeFromTop(6);
  auto ends = left.removeFromTop(18);
  crossfaderBaseLabel_.setBounds(ends.removeFromLeft(ends.getWidth() / 2));
  crossfaderCompoundLabel_.setBounds(ends);

  densityLabel_.setBounds(right.removeFromTop(20));
  right.removeFromTop(8);
  densityValuePill_.setBounds(right.removeFromTop(44).reduced(0, 4));
  right.removeFromTop(8);
  densitySlider_.setBounds(right.reduced(20, 0));

  bounds.removeFromTop(14);

  // Bottom: output + seed
  outputLabel_.setBounds(bounds.removeFromTop(20));
  bounds.removeFromTop(10);

  auto row1 = bounds.removeFromTop(44);
  notePill_.setBounds(row1.removeFromLeft(420).reduced(0, 4));
  row1.removeFromLeft(10);
  velocityPill_.setBounds(row1.reduced(0, 4));

  bounds.removeFromTop(10);

  auto row2 = bounds.removeFromTop(44);
  gatePill_.setBounds(row2.removeFromLeft(520).reduced(0, 4));
  row2.removeFromLeft(10);

  auto seedRow = row2;
  reseedButton_.setBounds(seedRow.removeFromRight(90).reduced(0, 8));
  seedRow.removeFromRight(10);
  seedPill_.setBounds(seedRow.reduced(0, 4));
}

void PerformanceTabComponent::timerCallback()
{
  updateHostStatusLabel();
  updateTransportControls();
  updateMidiDeviceLabel();
  updateCustomRatioUi();
  updateCrossfaderValueLabel();
  updateDensityValueLabel();
  updateVelocityValueLabel();
  updateGateValueLabel();
  updateNoteNameLabel();
}

void PerformanceTabComponent::updateHostStatusLabel()
{
  const auto snap = processor.getUiTransportSnapshot();

  const int clockSourceIndex =
      static_cast<int>(std::round(processor.apvts.getRawParameterValue("clockSource")->load()));

  const juce::String selected =
      (clockSourceIndex == 1) ? "Host" : (clockSourceIndex == 2) ? "Internal" : "Auto";

  juce::String clockText = selected;
  if (selected == "Auto")
    clockText += snap.isInternalClock ? " (Internal)" : " (Host)";

  const auto tempo = (snap.bpm > 0.0) ? snap.bpm : 0.0;
  const auto transport = snap.isPlaying ? "Playing" : "Stopped";
  hostStatusLabel_.setText("Clock: " + clockText + " · " + juce::String(tempo, 2) + " BPM · " + transport,
                           juce::dontSendNotification);
}

void PerformanceTabComponent::updateTransportControls()
{
  const auto snap = processor.getUiTransportSnapshot();
  const bool internalEnabled = snap.isInternalClock;

  playButton_.setEnabled(internalEnabled);
  bpmSlider_.setEnabled(internalEnabled);

  const bool internalPlay = processor.apvts.getRawParameterValue("internalPlay")->load() >= 0.5f;
  playButton_.setButtonText(internalPlay ? "Stop (Internal)" : "Play (Internal)");
}

void PerformanceTabComponent::updateMidiDeviceLabel()
{
  if (processor.hasVirtualMidiOutput())
    midiDeviceLabel_.setText(processor.getVirtualMidiOutputName(), juce::dontSendNotification);
  else
    midiDeviceLabel_.setText("Unavailable", juce::dontSendNotification);
}

void PerformanceTabComponent::updateCustomRatioUi()
{
  bool shouldShow = (ratioBox_.getSelectedId() == 8);

  if (ratioBox_.getSelectedId() == 0)
  {
    const auto presetIndex = static_cast<int>(std::round(processor.apvts.getRawParameterValue("ratioPreset")->load()));
    shouldShow = (presetIndex == 7);
  }

  if (ratioEditButton_.isVisible() != shouldShow)
  {
    ratioEditButton_.setVisible(shouldShow);
    ratioPill_.resized();
  }

  if (shouldShow)
  {
    const auto a = static_cast<int>(std::round(processor.apvts.getRawParameterValue("customRatioNumerator")->load()));
    const auto b = static_cast<int>(std::round(processor.apvts.getRawParameterValue("customRatioDenominator")->load()));
    ratioEditButton_.setButtonText(juce::String(a) + ":" + juce::String(b));
  }
}

void PerformanceTabComponent::showCustomRatioCallout()
{
  auto content = std::make_unique<CustomRatioEditorComponent>(processor.apvts);
  juce::CallOutBox::launchAsynchronously(std::move(content), ratioPill_.getBounds(), this);
}

void PerformanceTabComponent::updateCrossfaderValueLabel()
{
  crossfaderValueLabel_.setText(juce::String(crossfaderSlider_.getValue(), 2), juce::dontSendNotification);
}

void PerformanceTabComponent::updateDensityValueLabel()
{
  densityValueLabel_.setText(juce::String(densitySlider_.getValue(), 2), juce::dontSendNotification);
}

void PerformanceTabComponent::updateVelocityValueLabel()
{
  const int vel = static_cast<int>(std::round(velocitySlider_.getValue()));
  velocityValueLabel_.setText(juce::String(vel), juce::dontSendNotification);
}

void PerformanceTabComponent::updateGateValueLabel()
{
  if (gateSlider_.textFromValueFunction)
    gateValueLabel_.setText(gateSlider_.textFromValueFunction(gateSlider_.getValue()), juce::dontSendNotification);
  else
    gateValueLabel_.setText(juce::String(gateSlider_.getValue(), 2), juce::dontSendNotification);
}

void PerformanceTabComponent::updateNoteNameLabel()
{
  const auto note = static_cast<int>(std::round(noteSlider_.getValue()));
  noteNameLabel_.setText(noteNumberToName(note), juce::dontSendNotification);
}

juce::String PerformanceTabComponent::noteNumberToName(int midiNoteNumber)
{
  static const char* kNames[] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};

  const int clamped = juce::jlimit(0, 127, midiNoteNumber);
  const int octave = (clamped / 12) - 1;
  const int pc = clamped % 12;

  return juce::String(kNames[pc]) + juce::String(octave);
}
