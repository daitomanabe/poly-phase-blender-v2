#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include <memory>

#include "PluginProcessor.h"
#include "ConcentricRingsComponent.h"
#include "ModeToggleComponent.h"
#include "LabeledPillComponent.h"

class PerformanceTabComponent final : public juce::Component, private juce::Timer
{
public:
  explicit PerformanceTabComponent(PolyPhaseBlenderAudioProcessor&);
  ~PerformanceTabComponent() override;

  void paint(juce::Graphics& g) override;
  void resized() override;

private:
  void timerCallback() override;

  void updateHostStatusLabel();
  void updateTransportControls();
  void updateMidiDeviceLabel();
  void updateCustomRatioUi();
  void updateCrossfaderValueLabel();
  void updateDensityValueLabel();
  void updateVelocityValueLabel();
  void updateGateValueLabel();
  void updateNoteNameLabel();

  void showCustomRatioCallout();

  static juce::String noteNumberToName(int midiNoteNumber);

  PolyPhaseBlenderAudioProcessor& processor;

  class SliderAndRightLabelComponent final : public juce::Component
  {
  public:
    SliderAndRightLabelComponent() = default;
    void setComponents(juce::Slider* slider, juce::Label* rightLabel, int rightLabelWidth = 52);
    void resized() override;

  private:
    juce::Slider* slider_ = nullptr;
    juce::Label* rightLabel_ = nullptr;
    int rightLabelWidth_ = 52;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SliderAndRightLabelComponent)
  };

  class RatioPillContentComponent final : public juce::Component
  {
  public:
    RatioPillContentComponent() = default;
    void setComponents(juce::ComboBox* ratioBox, juce::TextButton* editButton);
    void resized() override;

  private:
    juce::ComboBox* ratioBox_ = nullptr;
    juce::TextButton* editButton_ = nullptr;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(RatioPillContentComponent)
  };

  juce::Label hostStatusLabel_;

  juce::TextButton playButton_{"Play (Internal)"};

  juce::ComboBox clockBox_;
  LabeledPillComponent clockPill_{"Clock"};

  juce::Slider bpmSlider_;
  LabeledPillComponent bpmPill_{"BPM"};

  juce::Label midiDeviceLabel_;
  LabeledPillComponent midiDevicePill_{"MIDI Device"};

  ModeToggleComponent modeToggle_;
  LabeledPillComponent modePill_{"Mode"};

  juce::ComboBox ratioBox_;
  juce::TextButton ratioEditButton_{"Edit"};
  RatioPillContentComponent ratioPillContent_;
  LabeledPillComponent ratioPill_{"Ratio"};

  juce::ComboBox loopBox_;
  LabeledPillComponent loopPill_{"Loop"};

  ConcentricRingsComponent rings_;

  juce::Label crossfaderLabel_;
  LabeledPillComponent crossfaderValuePill_{"X ="};
  juce::Label crossfaderValueLabel_;
  juce::Slider crossfaderSlider_;
  juce::Label crossfaderBaseLabel_;
  juce::Label crossfaderCompoundLabel_;

  juce::Label densityLabel_;
  LabeledPillComponent densityValuePill_{"Density ="};
  juce::Label densityValueLabel_;
  juce::Slider densitySlider_;

  juce::Label outputLabel_;
  LabeledPillComponent notePill_{"Kit Root"};
  SliderAndRightLabelComponent notePillContent_;
  juce::Slider noteSlider_;
  juce::Label noteNameLabel_;

  LabeledPillComponent velocityPill_{"Velocity"};
  SliderAndRightLabelComponent velocityPillContent_;
  juce::Slider velocitySlider_;
  juce::Label velocityValueLabel_;

  LabeledPillComponent gatePill_{"Gate"};
  SliderAndRightLabelComponent gatePillContent_;
  juce::Slider gateSlider_;
  juce::Label gateValueLabel_;

  LabeledPillComponent seedPill_{"Seed"};
  juce::Slider seedSlider_;
  juce::TextButton reseedButton_{"Reseed"};

  using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;
  using ComboBoxAttachment = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
  using ButtonAttachment = juce::AudioProcessorValueTreeState::ButtonAttachment;

  std::unique_ptr<ButtonAttachment> internalPlayAttachment_;
  std::unique_ptr<ComboBoxAttachment> clockAttachment_;
  std::unique_ptr<SliderAttachment> internalBpmAttachment_;

  std::unique_ptr<ComboBoxAttachment> ratioAttachment_;
  std::unique_ptr<ComboBoxAttachment> loopAttachment_;
  std::unique_ptr<SliderAttachment> crossfaderAttachment_;
  std::unique_ptr<SliderAttachment> densityAttachment_;
  std::unique_ptr<SliderAttachment> noteAttachment_;
  std::unique_ptr<SliderAttachment> velocityAttachment_;
  std::unique_ptr<SliderAttachment> gateAttachment_;
  std::unique_ptr<SliderAttachment> seedAttachment_;

  JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PerformanceTabComponent)
};
