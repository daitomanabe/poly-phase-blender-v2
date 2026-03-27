#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <array>
#include <cstdint>
#include <memory>
#include <vector>

#include "PluginProcessor.h"
#include "DrumStepSequencerComponent.h"
#include "LabeledPillComponent.h"

class EditTabComponent final : public juce::Component, private juce::Timer
                          , private juce::KeyListener
{
public:
  explicit EditTabComponent(PolyPhaseBlenderAudioProcessor&);
  ~EditTabComponent() override;

  void paint(juce::Graphics& g) override;
  void resized() override;

private:
  struct PatternGeneratorControls final : public juce::Component
  {
    PatternGeneratorControls()
    {
      addAndMakeVisible(genreBox);
      addAndMakeVisible(generateButton);
    }

    void resized() override
    {
      auto b = getLocalBounds();
      constexpr int kButtonW = 56;
      generateButton.setBounds(b.removeFromRight(kButtonW).reduced(0, 2));
      b.removeFromRight(8);
      genreBox.setBounds(b);
    }

    juce::ComboBox genreBox;
    juce::TextButton generateButton{"Gen"};
  };

  void timerCallback() override;
  bool keyPressed(const juce::KeyPress& key) override;
  bool keyPressed(const juce::KeyPress& key, juce::Component* originatingComponent) override;

  void syncFromProcessorIfChanged();
  void wireUiCallbacks();
  void generatePatternForSequencer(bool isBase);
  void refreshPresetList();
  void applyPresetFromFile(const juce::File& file);
  void savePresetToFile(const juce::File& file, const juce::String& presetName);
  void savePresetAs();
  void deleteCurrentPreset();
  void showPresetActionsMenu();
  void openPresetFolder();
  void importPresetFromDisk();
  void exportPresetToDisk();
  void importPresetFile(const juce::File& file);
  void exportPresetFile(const juce::File& file);
  void importMidiToBaseFromDisk();
  void importMidiToCompoundFromDisk();
  void exportMidiBaseToDisk();
  void exportMidiCompoundToDisk();
  void exportMidiBothToDisk();
  void importMidiFileToSequencer(bool isBase, const juce::File& file);
  bool writeMidiFileFromCurrentState(const juce::File& file, bool includeBase, bool includeCompound, juce::String* errorOut);
  void setLoadedPresetSnapshotFromCurrentState();
  void updatePresetDirtyState();
  struct PresetSnapshot;
  void beginUndoGesture();
  void endUndoGesture();
  void pushUndoSnapshotIfChanged(const PresetSnapshot& before);
  void applySnapshotToCurrentState(const PresetSnapshot& snapshot);
  void undo();
  void redo();
  void clearUndoHistory();
  void updateUndoRedoButtons();

  PolyPhaseBlenderAudioProcessor& processor;

  LabeledPillComponent presetPill_{"Preset"};
  juce::ComboBox presetBox_;
  juce::TextButton presetSaveButton_{"Save"};
  juce::TextButton presetSaveAsButton_{"Save As"};
  juce::TextButton presetDeleteButton_{"Delete"};
  juce::TextButton presetActionsButton_{juce::CharPointer_UTF8("\xe2\x80\xa6")}; // …
  juce::TextButton undoButton_{"Undo"};
  juce::TextButton redoButton_{"Redo"};

  LabeledPillComponent auditionCrossfaderPill_{"X"};
  juce::Slider auditionCrossfaderSlider_;
  LabeledPillComponent auditionDensityPill_{"Density"};
  juce::Slider auditionDensitySlider_;

  juce::Label baseLabel_;
  LabeledPillComponent baseStepsPill_{"Steps"};
  juce::ComboBox baseStepsBox_;
  LabeledPillComponent baseSwingPill_{"Swing"};
  juce::Slider baseSwingSlider_;
  LabeledPillComponent baseLaybackPill_{"Layback (SD/CP/RS)"};
  juce::Slider baseLaybackSlider_;
  LabeledPillComponent baseHumanizePill_{"Humanize"};
  juce::Slider baseHumanizeSlider_;
  LabeledPillComponent baseAccentPill_{"Accent"};
  juce::Slider baseAccentSlider_;
  DrumStepSequencerComponent baseSequencer_;
  LabeledPillComponent baseGeneratorPill_{"Genre"};
  PatternGeneratorControls baseGeneratorControls_;
  juce::TextButton baseClearButton_{"Clear"};
  juce::TextButton baseShiftLeftButton_{juce::CharPointer_UTF8("\xe2\x86\x90  Shift")};  // ← Shift
  juce::TextButton baseShiftRightButton_{juce::CharPointer_UTF8("Shift  \xe2\x86\x92")}; // Shift →

  juce::Label compoundLabel_;
  LabeledPillComponent compoundStepsPill_{"Steps"};
  juce::ComboBox compoundStepsBox_;
  LabeledPillComponent compoundSwingPill_{"Swing"};
  juce::Slider compoundSwingSlider_;
  LabeledPillComponent compoundLaybackPill_{"Layback (SD/CP/RS)"};
  juce::Slider compoundLaybackSlider_;
  LabeledPillComponent compoundHumanizePill_{"Humanize"};
  juce::Slider compoundHumanizeSlider_;
  LabeledPillComponent compoundAccentPill_{"Accent"};
  juce::Slider compoundAccentSlider_;
  DrumStepSequencerComponent compoundSequencer_;
  LabeledPillComponent compoundGeneratorPill_{"Genre"};
  PatternGeneratorControls compoundGeneratorControls_;
  juce::TextButton compoundClearButton_{"Clear"};
  juce::TextButton compoundShiftLeftButton_{juce::CharPointer_UTF8("\xe2\x86\x90  Shift")};
  juce::TextButton compoundShiftRightButton_{juce::CharPointer_UTF8("Shift  \xe2\x86\x92")};

  juce::TextButton copyBaseToCompoundButton_{"Copy Base \xe2\x86\x92 Compound"};
  juce::TextButton copyCompoundToBaseButton_{"Copy Compound \xe2\x86\x92 Base"};

  using ComboBoxAttachment = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
  using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;
  std::unique_ptr<ComboBoxAttachment> baseStepsAttachment_;
  std::unique_ptr<ComboBoxAttachment> compoundStepsAttachment_;
  std::unique_ptr<SliderAttachment> auditionCrossfaderAttachment_;
  std::unique_ptr<SliderAttachment> auditionDensityAttachment_;
  std::unique_ptr<SliderAttachment> baseSwingAttachment_;
  std::unique_ptr<SliderAttachment> baseLaybackAttachment_;
  std::unique_ptr<SliderAttachment> baseHumanizeAttachment_;
  std::unique_ptr<SliderAttachment> baseAccentAttachment_;
  std::unique_ptr<SliderAttachment> compoundSwingAttachment_;
  std::unique_ptr<SliderAttachment> compoundLaybackAttachment_;
  std::unique_ptr<SliderAttachment> compoundHumanizeAttachment_;
  std::unique_ptr<SliderAttachment> compoundAccentAttachment_;

  bool presetUiUpdating_ = false;
  juce::File presetDirectory_;
  std::vector<juce::File> presetFiles_;
  juce::File currentPresetFile_;
  std::unique_ptr<juce::FileChooser> presetFileChooser_;

  struct PresetSnapshot
  {
    int baseSteps = 16;
    int compoundSteps = 24;
    int baseSwingPermille = 0;
    int compoundSwingPermille = 0;
    int baseLaybackTenthMs = 0;
    int compoundLaybackTenthMs = 0;
    int baseHumanizeTenthMs = 0;
    int compoundHumanizeTenthMs = 0;
    int baseAccentPermille = 500;
    int compoundAccentPermille = 500;
    std::array<uint32_t, PolyPhaseBlenderAudioProcessor::kNumInstruments> baseMasks{};
    std::array<uint32_t, PolyPhaseBlenderAudioProcessor::kNumInstruments> compoundMasks{};
    std::array<uint32_t, PolyPhaseBlenderAudioProcessor::kNumInstruments> baseAccentMasks{};
    std::array<uint32_t, PolyPhaseBlenderAudioProcessor::kNumInstruments> compoundAccentMasks{};

    bool operator==(const PresetSnapshot& other) const noexcept
    {
      return baseSteps == other.baseSteps && compoundSteps == other.compoundSteps
             && baseSwingPermille == other.baseSwingPermille && compoundSwingPermille == other.compoundSwingPermille
             && baseLaybackTenthMs == other.baseLaybackTenthMs && compoundLaybackTenthMs == other.compoundLaybackTenthMs
             && baseHumanizeTenthMs == other.baseHumanizeTenthMs && compoundHumanizeTenthMs == other.compoundHumanizeTenthMs
             && baseAccentPermille == other.baseAccentPermille && compoundAccentPermille == other.compoundAccentPermille
             && baseMasks == other.baseMasks && compoundMasks == other.compoundMasks
             && baseAccentMasks == other.baseAccentMasks && compoundAccentMasks == other.compoundAccentMasks;
    }

    bool operator!=(const PresetSnapshot& other) const noexcept { return !(*this == other); }
  };

  PresetSnapshot captureCurrentPresetSnapshot(bool maskToStepCounts) const;

  bool hasLoadedPresetSnapshot_ = false;
  bool presetDirty_ = false;
  PresetSnapshot loadedPresetSnapshot_{};

  static constexpr size_t kMaxUndoSteps = 128;
  bool undoTrackingSuspended_ = false;
  bool undoGestureActive_ = false;
  PresetSnapshot undoGestureStartSnapshot_{};
  std::vector<PresetSnapshot> undoStack_;
  std::vector<PresetSnapshot> redoStack_;
  bool hasLastUndoSnapshot_ = false;
  PresetSnapshot lastUndoSnapshot_{};

  std::array<uint32_t, PolyPhaseBlenderAudioProcessor::kNumInstruments> lastBaseLaneMasks_{};
  std::array<uint32_t, PolyPhaseBlenderAudioProcessor::kNumInstruments> lastCompoundLaneMasks_{};
  std::array<uint32_t, PolyPhaseBlenderAudioProcessor::kNumInstruments> lastBaseLaneAccentMasks_{};
  std::array<uint32_t, PolyPhaseBlenderAudioProcessor::kNumInstruments> lastCompoundLaneAccentMasks_{};
  int lastBaseSteps_ = 16;
  int lastCompoundSteps_ = 16;

  JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(EditTabComponent)
};
