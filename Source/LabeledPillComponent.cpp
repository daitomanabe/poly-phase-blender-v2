#include "LabeledPillComponent.h"

#include "UiLookAndFeel.h"

LabeledPillComponent::LabeledPillComponent()
{
  label_.setEditable(false, false, false);
  label_.setJustificationType(juce::Justification::centredLeft);
  label_.setColour(juce::Label::textColourId, UiLookAndFeel::colMuted());
  label_.setFont(juce::Font(juce::FontOptions(12.0f, juce::Font::bold)));

  addAndMakeVisible(label_);
}

LabeledPillComponent::LabeledPillComponent(const juce::String& labelText)
    : LabeledPillComponent()
{
  setLabelText(labelText);
}

LabeledPillComponent::~LabeledPillComponent() = default;

void LabeledPillComponent::setLabelText(const juce::String& text)
{
  label_.setText(text, juce::dontSendNotification);
  repaint();
  resized();
}

void LabeledPillComponent::setContentComponent(juce::Component* component)
{
  if (content_ == component)
    return;

  content_ = component;
  if (content_ != nullptr)
    addAndMakeVisible(content_);

  resized();
}

juce::Label& LabeledPillComponent::getLabel() noexcept
{
  return label_;
}

juce::Component* LabeledPillComponent::getContentComponent() const noexcept
{
  return content_;
}

void LabeledPillComponent::paint(juce::Graphics& g)
{
  const auto bounds = getLocalBounds().toFloat();
  const float r = 4.0f;

  g.setColour(UiLookAndFeel::colPanel2());
  g.fillRoundedRectangle(bounds, r);

  g.setColour(UiLookAndFeel::colStroke());
  g.drawRoundedRectangle(bounds.reduced(0.5f), r, 1.0f);
}

void LabeledPillComponent::resized()
{
  auto b = getLocalBounds().reduced(10, 4);

  const auto labelFont = label_.getFont();
  const int labelW = juce::jlimit(38, 90, juce::GlyphArrangement::getStringWidthInt(labelFont, label_.getText()) + 10);

  label_.setBounds(b.removeFromLeft(labelW));

  if (content_ != nullptr)
  {
    b.removeFromLeft(8);
    content_->setBounds(b);
  }
}
