#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

class LabeledPillComponent final : public juce::Component
{
public:
  LabeledPillComponent();
  explicit LabeledPillComponent(const juce::String& labelText);
  ~LabeledPillComponent() override;

  void paint(juce::Graphics& g) override;
  void resized() override;

  void setLabelText(const juce::String& text);
  void setContentComponent(juce::Component* component);

  juce::Label& getLabel() noexcept;
  juce::Component* getContentComponent() const noexcept;

private:
  juce::Label label_;
  juce::Component* content_ = nullptr;

  JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(LabeledPillComponent)
};

