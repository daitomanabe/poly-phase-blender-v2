#pragma once

#include <juce_audio_devices/juce_audio_devices.h>
#include <juce_audio_processors/juce_audio_processors.h>

#include <array>
#include <atomic>
#include <cstdint>
#include <vector>

class PolyPhaseBlenderAudioProcessor final : public juce::AudioProcessor
{
public:
  static constexpr int kNumSteps = 16;
  static constexpr int kNumInstruments = 8;

  struct UiTransportSnapshot
  {
    bool isPlaying = false;
    bool isInternalClock = false;
    double bpm = 120.0;
    double ppqPosition = 0.0;
    double ppqOrigin = 0.0;
    int timeSigNumerator = 4;
    int timeSigDenominator = 4;
    int baseStepIndex = -1;
    int compoundStepIndex = -1;
  };

  PolyPhaseBlenderAudioProcessor();
  ~PolyPhaseBlenderAudioProcessor() override;

  const juce::String getName() const override;

  bool acceptsMidi() const override;
  bool producesMidi() const override;
  bool isMidiEffect() const override;
  double getTailLengthSeconds() const override;

  int getNumPrograms() override;
  int getCurrentProgram() override;
  void setCurrentProgram(int index) override;
  const juce::String getProgramName(int index) override;
  void changeProgramName(int index, const juce::String& newName) override;

  void prepareToPlay(double sampleRate, int samplesPerBlock) override;
  void releaseResources() override;

  bool isBusesLayoutSupported(const BusesLayout& layouts) const override;

  void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
  void processBlock(juce::AudioBuffer<double>&, juce::MidiBuffer&) override;

  bool hasEditor() const override;
  juce::AudioProcessorEditor* createEditor() override;

  void getStateInformation(juce::MemoryBlock& destData) override;
  void setStateInformation(const void* data, int sizeInBytes) override;

  juce::AudioProcessorValueTreeState apvts;

  uint32_t getBaseLaneMask(int lane) const noexcept;
  uint32_t getCompoundLaneMask(int lane) const noexcept;
  void setBaseLaneMask(int lane, uint32_t mask) noexcept;
  void setCompoundLaneMask(int lane, uint32_t mask) noexcept;

  uint32_t getBaseLaneAccentMask(int lane) const noexcept;
  uint32_t getCompoundLaneAccentMask(int lane) const noexcept;
  void setBaseLaneAccentMask(int lane, uint32_t mask) noexcept;
  void setCompoundLaneAccentMask(int lane, uint32_t mask) noexcept;

  bool hasVirtualMidiOutput() const noexcept;
  juce::String getVirtualMidiOutputName() const;

  // Legacy single-lane accessors (lane 0, 16-step only).
  uint16_t getBasePatternMask() const noexcept;
  uint16_t getCompoundPatternMask() const noexcept;
  void setBasePatternMask(uint16_t mask) noexcept;
  void setCompoundPatternMask(uint16_t mask) noexcept;

  static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

  UiTransportSnapshot getUiTransportSnapshot() const noexcept;
  double getSelectedRatioAsDouble() const noexcept;

private:
  template <typename FloatType>
  void processBlockImpl(juce::AudioBuffer<FloatType>& buffer, juce::MidiBuffer& midiMessages);

  struct PendingNoteOn
  {
    double ppqTime = 0.0;
    int noteNumber = 0;
    int channel = 1;
    float velocity = 0.0f;
  };

  struct PendingNoteOff
  {
    double ppqTime = 0.0;
    int noteNumber = 0;
    int channel = 1;
  };

  struct ScheduledMidiEvent
  {
    int sampleOffset = 0;
    bool isNoteOn = false;
    juce::MidiMessage message;
  };

  std::array<std::atomic<uint32_t>, kNumInstruments> baseLaneMasks_{};
  std::array<std::atomic<uint32_t>, kNumInstruments> compoundLaneMasks_{};
  std::array<std::atomic<uint32_t>, kNumInstruments> baseLaneAccentMasks_{};
  std::array<std::atomic<uint32_t>, kNumInstruments> compoundLaneAccentMasks_{};

  double sampleRateHz_ = 44100.0;

  bool lastPlaying_ = false;
  double lastPpqPosition_ = 0.0;
  double ppqOrigin_ = 0.0;

  std::atomic<bool> uiIsPlaying_{false};
  std::atomic<bool> uiIsInternalClock_{false};
  std::atomic<double> uiBpm_{120.0};
  std::atomic<double> uiPpqPosition_{0.0};
  std::atomic<double> uiPpqOrigin_{0.0};
  std::atomic<int> uiTimeSigNum_{4};
  std::atomic<int> uiTimeSigDen_{4};
  std::atomic<int> uiBaseStepIndex_{-1};
  std::atomic<int> uiCompoundStepIndex_{-1};

  std::vector<ScheduledMidiEvent> scheduledEvents_;
  std::vector<PendingNoteOn> pendingNoteOns_;
  std::vector<PendingNoteOff> pendingNoteOffs_;
  int lastOutputNote_ = 36;

  double internalPpqPosition_ = 0.0;
  bool internalWasPlaying_ = false;
  bool lastUsingInternalClock_ = false;

  std::unique_ptr<juce::MidiOutput> virtualMidiOutput_;

  JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PolyPhaseBlenderAudioProcessor)
};
