#include "PluginProcessor.h"

#include "PluginEditor.h"
#include "RuntimeDiagnostics.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <exception>
#include <limits>
#include <vector>

namespace
{
constexpr const char* kStateRootId = "PPB_STATE";
constexpr const char* kStateBasePattern = "basePatternMask";         // legacy (lane 0, 16-step)
constexpr const char* kStateCompoundPattern = "compoundPatternMask"; // legacy (lane 0, 16-step)
constexpr const char* kStateBaseLanePrefix = "baseLane";
constexpr const char* kStateCompoundLanePrefix = "compoundLane";
constexpr const char* kStateBaseAccentLanePrefix = "baseAccentLane";
constexpr const char* kStateCompoundAccentLanePrefix = "compoundAccentLane";

constexpr int kMidiChannel = 1;

constexpr std::array<int, 8> kInstrumentNoteOffsets = {0, 2, 6, 10, 5, 9, 3, 1}; // BD, SD, CH, OH, LT, MT, CP, RS

enum class Layer : uint8_t
{
  Base = 0,
  Compound = 1,
};

struct Ratio
{
  int numerator = 1;
  int denominator = 1;
};

Ratio ratioForPresetIndex(int index)
{
  switch (index)
  {
    case 0: return {1, 1}; // 1:1
    case 1: return {3, 2}; // 3:2
    case 2: return {4, 3}; // 4:3
    case 3: return {5, 4}; // 5:4
    case 4: return {2, 1}; // 2:1
    case 5: return {3, 1}; // 3:1
    case 6: return {5, 3}; // 5:3
    default: return {1, 1}; // Custom (v0.1): treat as 1:1
  }
}

double ratioAsDouble(int presetIndex)
{
  const auto r = ratioForPresetIndex(presetIndex);
  return (r.denominator > 0) ? (static_cast<double>(r.numerator) / static_cast<double>(r.denominator)) : 1.0;
}

double barLengthInPpq(int timeSigNumerator, int timeSigDenominator)
{
  const int num = (timeSigNumerator > 0) ? timeSigNumerator : 4;
  const int den = (timeSigDenominator > 0) ? timeSigDenominator : 4;
  return static_cast<double>(num) * (4.0 / static_cast<double>(den));
}

int stepsFromChoiceIndex(int index)
{
  return (index == 1) ? 24 : 16;
}

uint32_t maskForSteps(int stepCount) noexcept
{
  const int steps = (stepCount <= 16) ? 16 : 24;
  return (1u << static_cast<uint32_t>(steps)) - 1u;
}

int noteForLane(int kitRootNote, int lane) noexcept
{
  const int clampedLane = juce::jlimit(0, 7, lane);
  const int note = kitRootNote + kInstrumentNoteOffsets[static_cast<size_t>(clampedLane)];
  return juce::jlimit(0, 127, note);
}

uint32_t mix32(uint32_t x)
{
  x ^= x >> 16;
  x *= 0x7feb352dU;
  x ^= x >> 15;
  x *= 0x846ca68bU;
  x ^= x >> 16;
  return x;
}

uint32_t hash32(uint32_t seed, int64_t a, uint32_t b)
{
  uint32_t x = seed;
  x ^= static_cast<uint32_t>(a);
  x ^= static_cast<uint32_t>(a >> 32) * 0x9e3779b9U;
  x = mix32(x);
  x ^= b;
  return mix32(x);
}

float hashToUnitFloat(uint32_t seed, int64_t a, uint32_t b)
{
  const uint32_t h = hash32(seed, a, b);
  return static_cast<float>(h) * (1.0f / 4294967296.0f);
}

class DiagnosticFallbackEditor final : public juce::AudioProcessorEditor
{
public:
  DiagnosticFallbackEditor(juce::AudioProcessor& processor, juce::String reason)
      : juce::AudioProcessorEditor(processor)
      , reason_(std::move(reason))
  {
    setSize(760, 260);
  }

  void paint(juce::Graphics& g) override
  {
    g.fillAll(juce::Colour::fromRGB(14, 14, 16));

    auto bounds = getLocalBounds().reduced(20);
    g.setColour(juce::Colour::fromRGB(224, 226, 231));
    g.setFont(juce::Font(juce::FontOptions(24.0f, juce::Font::bold)));
    g.drawFittedText("Poly-Phase Blender", bounds.removeFromTop(34), juce::Justification::topLeft, 1);

    g.setColour(juce::Colour::fromRGB(255, 184, 77));
    g.setFont(juce::Font(juce::FontOptions(14.0f, juce::Font::bold)));
    g.drawFittedText("WebUI editor fallback active", bounds.removeFromTop(26), juce::Justification::topLeft, 1);

    g.setColour(juce::Colour::fromRGB(216, 216, 220));
    g.setFont(juce::Font(juce::FontOptions(14.0f)));
    g.drawFittedText(reason_, bounds.removeFromTop(72), juce::Justification::topLeft, 4);

    g.setColour(juce::Colour::fromRGB(146, 154, 166));
    g.drawFittedText("Runtime log: " + ppb::diag::getRuntimeLogFile().getFullPathName(),
                     bounds.removeFromTop(48),
                     juce::Justification::topLeft,
                     3);
  }

private:
  juce::String reason_;
};

} // namespace

PolyPhaseBlenderAudioProcessor::PolyPhaseBlenderAudioProcessor()
    : juce::AudioProcessor(BusesProperties().withInput("Input", juce::AudioChannelSet::stereo(), true)
                                           .withOutput("Output", juce::AudioChannelSet::stereo(), true))
    , apvts(*this, nullptr, kStateRootId, createParameterLayout())
{
  ppb::diag::logProcessorTopology(*this, "processor ctor");

  // Default patterns: 808-ish starter groove on lane 0..3.
  // Lane mapping (default): BD, SD, CH, OH, LT, MT, CP, RS (see UI).
  // Kick: 1,5,9,13
  // Snare: 5,13
  // Closed Hat: every 2 steps
  // Open Hat: 13
  baseLaneMasks_[0].store(0x1111u, std::memory_order_relaxed);
  baseLaneMasks_[1].store(0x1010u, std::memory_order_relaxed);
  baseLaneMasks_[2].store(0x5555u, std::memory_order_relaxed);
  baseLaneMasks_[3].store(0x1000u, std::memory_order_relaxed);

  compoundLaneMasks_[0].store(0x0101u, std::memory_order_relaxed);
  compoundLaneMasks_[1].store(0x0808u, std::memory_order_relaxed);
  compoundLaneMasks_[2].store(0x5555u, std::memory_order_relaxed);
  compoundLaneMasks_[3].store(0x0010u, std::memory_order_relaxed);

  for (int lane = 0; lane < kNumInstruments; ++lane)
  {
    baseLaneAccentMasks_[static_cast<size_t>(lane)].store(0u, std::memory_order_relaxed);
    compoundLaneAccentMasks_[static_cast<size_t>(lane)].store(0u, std::memory_order_relaxed);
  }

#if JUCE_MAC || JUCE_LINUX || JUCE_IOS
  if (wrapperType == wrapperType_Standalone)
  {
    virtualMidiOutput_ = juce::MidiOutput::createNewDevice(juce::String(JucePlugin_Name));
    if (virtualMidiOutput_ != nullptr)
      virtualMidiOutput_->startBackgroundThread();
  }
#endif
}

PolyPhaseBlenderAudioProcessor::~PolyPhaseBlenderAudioProcessor() = default;

const juce::String PolyPhaseBlenderAudioProcessor::getName() const
{
  return JucePlugin_Name;
}

bool PolyPhaseBlenderAudioProcessor::acceptsMidi() const
{
  return true;
}

bool PolyPhaseBlenderAudioProcessor::producesMidi() const
{
  return true;
}

bool PolyPhaseBlenderAudioProcessor::isMidiEffect() const
{
  return false;
}

double PolyPhaseBlenderAudioProcessor::getTailLengthSeconds() const
{
  return 0.0;
}

int PolyPhaseBlenderAudioProcessor::getNumPrograms()
{
  return 1;
}

int PolyPhaseBlenderAudioProcessor::getCurrentProgram()
{
  return 0;
}

void PolyPhaseBlenderAudioProcessor::setCurrentProgram(int)
{
}

const juce::String PolyPhaseBlenderAudioProcessor::getProgramName(int)
{
  return {};
}

void PolyPhaseBlenderAudioProcessor::changeProgramName(int, const juce::String&)
{
}

void PolyPhaseBlenderAudioProcessor::prepareToPlay(double sampleRate, int)
{
  ppb::diag::log("prepareToPlay | sampleRate=" + juce::String(sampleRate, 2)
                 + " | host=" + ppb::diag::currentHostDescription());

  sampleRateHz_ = sampleRate;

  scheduledEvents_.clear();
  scheduledEvents_.reserve(512);

  pendingNoteOns_.clear();
  pendingNoteOns_.reserve(512);

  pendingNoteOffs_.clear();
  pendingNoteOffs_.reserve(512);
  lastPlaying_ = false;
  lastPpqPosition_ = 0.0;
  ppqOrigin_ = 0.0;
  internalPpqPosition_ = 0.0;
  internalWasPlaying_ = false;
  lastUsingInternalClock_ = false;

  uiIsPlaying_.store(false, std::memory_order_relaxed);
  uiIsInternalClock_.store(false, std::memory_order_relaxed);
  uiBpm_.store(120.0, std::memory_order_relaxed);
  uiPpqPosition_.store(0.0, std::memory_order_relaxed);
  uiPpqOrigin_.store(0.0, std::memory_order_relaxed);
  uiTimeSigNum_.store(4, std::memory_order_relaxed);
  uiTimeSigDen_.store(4, std::memory_order_relaxed);
  uiBaseStepIndex_.store(-1, std::memory_order_relaxed);
  uiCompoundStepIndex_.store(-1, std::memory_order_relaxed);
}

void PolyPhaseBlenderAudioProcessor::releaseResources()
{
}

bool PolyPhaseBlenderAudioProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
  if (layouts.getMainInputChannelSet() != juce::AudioChannelSet::mono()
      && layouts.getMainInputChannelSet() != juce::AudioChannelSet::stereo())
    return false;

  if (layouts.getMainOutputChannelSet() != juce::AudioChannelSet::mono()
      && layouts.getMainOutputChannelSet() != juce::AudioChannelSet::stereo())
    return false;

  return layouts.getMainInputChannelSet() == layouts.getMainOutputChannelSet();
}

void PolyPhaseBlenderAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages)
{
  processBlockImpl(buffer, midiMessages);
}

void PolyPhaseBlenderAudioProcessor::processBlock(juce::AudioBuffer<double>& buffer, juce::MidiBuffer& midiMessages)
{
  processBlockImpl(buffer, midiMessages);
}

template <typename FloatType>
void PolyPhaseBlenderAudioProcessor::processBlockImpl(juce::AudioBuffer<FloatType>& buffer, juce::MidiBuffer& midiMessages)
{
  juce::ScopedNoDenormals noDenormals;

  const double callbackStartTimeMs = (virtualMidiOutput_ != nullptr) ? juce::Time::getMillisecondCounterHiRes() : 0.0;

  const int numSamples = buffer.getNumSamples();

  buffer.clear();
  midiMessages.clear();

  auto flushStandaloneMidi = [&](double blockStartTimeMs) {
    if (virtualMidiOutput_ == nullptr)
      return;

    if (midiMessages.isEmpty())
      return;

    if (virtualMidiOutput_->isBackgroundThreadRunning() && sampleRateHz_ > 0.0)
    {
      virtualMidiOutput_->sendBlockOfMessages(midiMessages, blockStartTimeMs, sampleRateHz_);
    }
    else
    {
      virtualMidiOutput_->sendBlockOfMessagesNow(midiMessages);
    }

    midiMessages.clear();
  };

  const auto outputNote = static_cast<int>(std::round(apvts.getRawParameterValue("outputNote")->load()));
  const int clockSourceIndex = static_cast<int>(std::round(apvts.getRawParameterValue("clockSource")->load()));
  const bool internalPlay = apvts.getRawParameterValue("internalPlay")->load() >= 0.5f;
  const double internalBpm = static_cast<double>(apvts.getRawParameterValue("internalBpm")->load());

  auto* playHead = getPlayHead();

  bool hostHasPosition = false;
  bool hostHasMusicalPosition = false;
  juce::AudioPlayHead::CurrentPositionInfo hostPos;
  hostPos.resetToDefault();

  if (playHead != nullptr)
  {
    if (const auto info = playHead->getPosition())
    {
      hostHasPosition = true;

      if (const auto sig = info->getTimeSignature(); sig.hasValue())
      {
        hostPos.timeSigNumerator = sig->numerator;
        hostPos.timeSigDenominator = sig->denominator;
      }

      if (const auto timeInSamples = info->getTimeInSamples(); timeInSamples.hasValue())
        hostPos.timeInSamples = *timeInSamples;

      if (const auto timeInSeconds = info->getTimeInSeconds(); timeInSeconds.hasValue())
        hostPos.timeInSeconds = *timeInSeconds;

      const auto bpmOpt = info->getBpm();
      const auto ppqOpt = info->getPpqPosition();
      const auto lastBarStartOpt = info->getPpqPositionOfLastBarStart();

      if (bpmOpt.hasValue())
        hostPos.bpm = *bpmOpt;

      if (ppqOpt.hasValue())
        hostPos.ppqPosition = *ppqOpt;

      if (lastBarStartOpt.hasValue())
        hostPos.ppqPositionOfLastBarStart = *lastBarStartOpt;
      else if (ppqOpt.hasValue())
      {
        const double barLen = barLengthInPpq(hostPos.timeSigNumerator, hostPos.timeSigDenominator);
        hostPos.ppqPositionOfLastBarStart = (barLen > 0.0) ? (std::floor(hostPos.ppqPosition / barLen) * barLen) : 0.0;
      }

      hostPos.isPlaying = info->getIsPlaying();
      hostPos.isRecording = info->getIsRecording();
      hostPos.isLooping = info->getIsLooping();

      hostHasMusicalPosition = bpmOpt.hasValue() && ppqOpt.hasValue();
    }
  }

  bool usingInternalClock = false;
  if (clockSourceIndex == 1)       // Host
    usingInternalClock = false;
  else if (clockSourceIndex == 2)  // Internal
    usingInternalClock = true;
  else                             // Auto
    usingInternalClock = !(hostHasPosition && hostHasMusicalPosition);

  const bool sourceChanged = (usingInternalClock != lastUsingInternalClock_);
  if (sourceChanged)
  {
    internalPpqPosition_ = 0.0;
    internalWasPlaying_ = false;
  }

  juce::AudioPlayHead::CurrentPositionInfo pos;
  bool hasPos = false;
  if (!usingInternalClock)
  {
    pos = hostPos;
    hasPos = hostHasPosition;
  }
  else
  {
    pos.resetToDefault();
    pos.timeSigNumerator = 4;
    pos.timeSigDenominator = 4;
    pos.bpm = (internalBpm > 0.0) ? internalBpm : 120.0;

    if (internalPlay && !internalWasPlaying_)
      internalPpqPosition_ = 0.0;

    if (!internalPlay && internalWasPlaying_)
      internalPpqPosition_ = 0.0;

    internalWasPlaying_ = internalPlay;

    pos.ppqPosition = internalPpqPosition_;
    const double barLen = barLengthInPpq(pos.timeSigNumerator, pos.timeSigDenominator);
    pos.ppqPositionOfLastBarStart = (barLen > 0.0) ? (std::floor(pos.ppqPosition / barLen) * barLen) : 0.0;

    pos.isPlaying = internalPlay;
    pos.isRecording = false;
    pos.isLooping = false;

    hasPos = true;
  }

  const bool isPlaying = hasPos && pos.isPlaying;

  uiIsPlaying_.store(isPlaying, std::memory_order_relaxed);
  uiIsInternalClock_.store(usingInternalClock, std::memory_order_relaxed);
  if (hasPos)
  {
    uiBpm_.store((pos.bpm > 0.0) ? pos.bpm : 120.0, std::memory_order_relaxed);
    uiPpqPosition_.store(pos.ppqPosition, std::memory_order_relaxed);
    uiTimeSigNum_.store((pos.timeSigNumerator > 0) ? pos.timeSigNumerator : 4, std::memory_order_relaxed);
    uiTimeSigDen_.store((pos.timeSigDenominator > 0) ? pos.timeSigDenominator : 4, std::memory_order_relaxed);
  }

  if (!isPlaying || numSamples <= 0 || sampleRateHz_ <= 0.0)
  {
    uiBaseStepIndex_.store(-1, std::memory_order_relaxed);
    uiCompoundStepIndex_.store(-1, std::memory_order_relaxed);

    if (lastPlaying_)
    {
      midiMessages.addEvent(juce::MidiMessage::allNotesOff(kMidiChannel), 0);
      midiMessages.addEvent(juce::MidiMessage::allSoundOff(kMidiChannel), 0);
      for (int lane = 0; lane < kNumInstruments; ++lane)
      {
        midiMessages.addEvent(juce::MidiMessage::noteOff(kMidiChannel, noteForLane(lastOutputNote_, lane)), 0);
        midiMessages.addEvent(juce::MidiMessage::noteOff(kMidiChannel, noteForLane(outputNote, lane)), 0);
      }
    }

    pendingNoteOns_.clear();
    pendingNoteOffs_.clear();
    lastPlaying_ = false;
    lastPpqPosition_ = hasPos ? pos.ppqPosition : 0.0;
    lastOutputNote_ = outputNote;
    lastUsingInternalClock_ = usingInternalClock;
    flushStandaloneMidi(callbackStartTimeMs);
    return;
  }

  const double bpm = (pos.bpm > 0.0) ? pos.bpm : 120.0;
  const double ppqPerSample = (bpm / 60.0) / sampleRateHz_;

  const double blockStartPpq = pos.ppqPosition;
  const double blockEndPpq = blockStartPpq + (static_cast<double>(numSamples) * ppqPerSample);

  const double expectedDelta = static_cast<double>(numSamples) * ppqPerSample;
  const double delta = blockStartPpq - lastPpqPosition_;
  bool discontinuity = false;
  if (lastPlaying_)
  {
    if (sourceChanged)
      discontinuity = true;
    else if (!usingInternalClock)
      discontinuity = (delta < -1.0e-3) || (delta > expectedDelta * 4.0);
  }

  if (!lastPlaying_ || discontinuity)
  {
    if (lastPlaying_ && discontinuity)
    {
      midiMessages.addEvent(juce::MidiMessage::allNotesOff(kMidiChannel), 0);
      midiMessages.addEvent(juce::MidiMessage::allSoundOff(kMidiChannel), 0);
      for (int lane = 0; lane < kNumInstruments; ++lane)
      {
        midiMessages.addEvent(juce::MidiMessage::noteOff(kMidiChannel, noteForLane(lastOutputNote_, lane)), 0);
        midiMessages.addEvent(juce::MidiMessage::noteOff(kMidiChannel, noteForLane(outputNote, lane)), 0);
      }
    }

    pendingNoteOns_.clear();
    pendingNoteOffs_.clear();

    // Align loop heads to the bar start on (re)start or after a seek.
    ppqOrigin_ = pos.ppqPositionOfLastBarStart;
    uiPpqOrigin_.store(ppqOrigin_, std::memory_order_relaxed);
  }

  lastPlaying_ = true;
  lastPpqPosition_ = blockStartPpq;
  lastOutputNote_ = outputNote;
  lastUsingInternalClock_ = usingInternalClock;

  const double relBlockStartPpq = blockStartPpq - ppqOrigin_;
  const double relBlockEndPpq = relBlockStartPpq + (static_cast<double>(numSamples) * ppqPerSample);

  const double barLenPpq = barLengthInPpq(pos.timeSigNumerator, pos.timeSigDenominator);
  const int baseSteps =
      stepsFromChoiceIndex(static_cast<int>(std::round(apvts.getRawParameterValue("baseSteps")->load())));
  const int compoundSteps =
      stepsFromChoiceIndex(static_cast<int>(std::round(apvts.getRawParameterValue("compoundSteps")->load())));

  const double baseStepLenPpq = barLenPpq / static_cast<double>(baseSteps);

  const uint32_t baseActiveMask = maskForSteps(baseSteps);
  const uint32_t compoundActiveMask = maskForSteps(compoundSteps);

  std::array<uint32_t, kNumInstruments> baseLaneMasks;
  std::array<uint32_t, kNumInstruments> compoundLaneMasks;
  std::array<uint32_t, kNumInstruments> baseLaneAccentMasks;
  std::array<uint32_t, kNumInstruments> compoundLaneAccentMasks;
  std::array<int, kNumInstruments> laneNotes;

  for (int lane = 0; lane < kNumInstruments; ++lane)
  {
    baseLaneMasks[static_cast<size_t>(lane)] = getBaseLaneMask(lane) & baseActiveMask;
    compoundLaneMasks[static_cast<size_t>(lane)] = getCompoundLaneMask(lane) & compoundActiveMask;
    baseLaneAccentMasks[static_cast<size_t>(lane)] = getBaseLaneAccentMask(lane) & baseLaneMasks[static_cast<size_t>(lane)];
    compoundLaneAccentMasks[static_cast<size_t>(lane)] =
        getCompoundLaneAccentMask(lane) & compoundLaneMasks[static_cast<size_t>(lane)];
    laneNotes[static_cast<size_t>(lane)] = noteForLane(outputNote, lane);
  }

  const auto modeIndex = static_cast<int>(std::round(apvts.getRawParameterValue("mode")->load()));
  const bool isPhaseMode = (modeIndex == 1); // 0=Sync, 1=Phase

  const double ratio = getSelectedRatioAsDouble();

  const auto loopControlIndex = static_cast<int>(std::round(apvts.getRawParameterValue("loopControl")->load()));
  const bool isMutualReset = (loopControlIndex == 1); // 0=Independent, 1=Mutual Reset

  const float crossfaderX = juce::jlimit(0.0f, 1.0f, apvts.getRawParameterValue("crossfaderX")->load());
  const float density = juce::jlimit(0.0f, 1.0f, apvts.getRawParameterValue("density")->load());
  const float gate = juce::jlimit(0.05f, 1.0f, apvts.getRawParameterValue("gate")->load());

  const float baseSwing = juce::jlimit(0.0f, 1.0f, apvts.getRawParameterValue("baseSwing")->load());
  const float compoundSwing = juce::jlimit(0.0f, 1.0f, apvts.getRawParameterValue("compoundSwing")->load());
  const float baseLaybackMs = juce::jmax(0.0f, apvts.getRawParameterValue("baseLaybackMs")->load());
  const float compoundLaybackMs = juce::jmax(0.0f, apvts.getRawParameterValue("compoundLaybackMs")->load());
  const float baseHumanizeMs = juce::jmax(0.0f, apvts.getRawParameterValue("baseHumanizeMs")->load());
  const float compoundHumanizeMs = juce::jmax(0.0f, apvts.getRawParameterValue("compoundHumanizeMs")->load());
  const float baseAccent = juce::jlimit(0.0f, 1.0f, apvts.getRawParameterValue("baseAccent")->load());
  const float compoundAccent = juce::jlimit(0.0f, 1.0f, apvts.getRawParameterValue("compoundAccent")->load());

  const auto outputVelocity = static_cast<int>(std::round(apvts.getRawParameterValue("outputVelocity")->load()));
  const auto seedSigned = static_cast<int>(std::round(apvts.getRawParameterValue("seed")->load()));
  const uint32_t seed = static_cast<uint32_t>(juce::jmax(0, seedSigned));

  const double compoundBaseStepLenPpq = barLenPpq / static_cast<double>(compoundSteps);
  const double compoundStepLenPpq =
      isPhaseMode ? (compoundBaseStepLenPpq / juce::jmax(0.000001, ratio)) : compoundBaseStepLenPpq;

  int baseStepIndex = -1;
  int compoundStepIndex = -1;

  auto computeStepIndex = [](double relPpq, double stepLenPpq, int steps) -> int {
    if (steps <= 0 || stepLenPpq <= 0.0)
      return -1;

    const int64_t stepNumber = static_cast<int64_t>(std::floor((relPpq / stepLenPpq) + 1.0e-9));
    int idx = static_cast<int>(stepNumber % static_cast<int64_t>(steps));
    if (idx < 0)
      idx += steps;
    return idx;
  };

  if (baseSteps > 0 && compoundSteps > 0 && baseStepLenPpq > 0.0 && compoundStepLenPpq > 0.0)
  {
    if (!isMutualReset)
    {
      baseStepIndex = computeStepIndex(relBlockStartPpq, baseStepLenPpq, baseSteps);
      compoundStepIndex = computeStepIndex(relBlockStartPpq, compoundStepLenPpq, compoundSteps);
    }
    else
    {
      const double baseLoopLenPpq = baseStepLenPpq * static_cast<double>(baseSteps);
      const double compoundLoopLenPpq = compoundStepLenPpq * static_cast<double>(compoundSteps);
      const double cycleLenPpq = juce::jmax(1.0e-9, std::min(baseLoopLenPpq, compoundLoopLenPpq));

      const double cycle = std::floor(relBlockStartPpq / cycleLenPpq);
      double relInCycle = relBlockStartPpq - (cycle * cycleLenPpq);
      if (relInCycle < 0.0)
        relInCycle = 0.0;
      if (relInCycle >= cycleLenPpq)
        relInCycle = 0.0;

      baseStepIndex = computeStepIndex(relInCycle, baseStepLenPpq, baseSteps);
      compoundStepIndex = computeStepIndex(relInCycle, compoundStepLenPpq, compoundSteps);
    }
  }

  uiBaseStepIndex_.store(baseStepIndex, std::memory_order_relaxed);
  uiCompoundStepIndex_.store(compoundStepIndex, std::memory_order_relaxed);

  auto chooseLayerForWindow = [&](int64_t baseStepWindow) -> Layer {
    if (crossfaderX <= 0.0f)
      return Layer::Base;
    if (crossfaderX >= 1.0f)
      return Layer::Compound;

    const float r = hashToUnitFloat(seed, baseStepWindow, 0xB1E55EEDu);
    return (r < crossfaderX) ? Layer::Compound : Layer::Base;
  };

  auto passDensity = [&](int64_t baseStepWindow, Layer layer, int lane, int64_t stepNumber) -> bool {
    if (density <= 0.0f)
      return false;
    if (density >= 1.0f)
      return true;

    const auto layerBits = (layer == Layer::Compound) ? 0x9E3779B9u : 0x7F4A7C15u;
    const auto laneBits = static_cast<uint32_t>(lane) * 0x85EBCA6Bu;
    const float r =
        hashToUnitFloat(seed ^ 0xD1B54A35u, baseStepWindow, static_cast<uint32_t>(stepNumber) ^ layerBits ^ laneBits);
    return r < density;
  };

  scheduledEvents_.clear();

  // Emit pending note-ons due in this block (used for swing/layback delays that cross block boundaries).
  if (!pendingNoteOns_.empty())
  {
    size_t remainingCount = 0;
    const auto pendingSize = pendingNoteOns_.size();
    for (size_t i = 0; i < pendingSize; ++i)
    {
      const auto pending = pendingNoteOns_[i];
      if (pending.ppqTime >= blockEndPpq)
      {
        pendingNoteOns_[remainingCount++] = pending;
        continue;
      }

      const double ppqTime = std::max(blockStartPpq, pending.ppqTime);
      const auto offset = static_cast<int>(std::floor(((ppqTime - blockStartPpq) / ppqPerSample) + 0.5));
      const auto clamped = juce::jlimit(0, numSamples - 1, offset);

      scheduledEvents_.push_back(ScheduledMidiEvent{clamped,
                                                    true,
                                                    juce::MidiMessage::noteOn(pending.channel, pending.noteNumber, pending.velocity)});
    }

    if (remainingCount < pendingSize)
      pendingNoteOns_.resize(remainingCount);
  }

  // Emit pending note-offs due in this block.
  if (!pendingNoteOffs_.empty())
  {
    size_t remainingCount = 0;
    const auto pendingSize = pendingNoteOffs_.size();
    for (size_t i = 0; i < pendingSize; ++i)
    {
      const auto pending = pendingNoteOffs_[i];
      if (pending.ppqTime >= blockEndPpq)
      {
        pendingNoteOffs_[remainingCount++] = pending;
        continue;
      }

      const double ppqTime = std::max(blockStartPpq, pending.ppqTime);
      const auto offset = static_cast<int>(std::floor(((ppqTime - blockStartPpq) / ppqPerSample) + 0.5));
      const auto clamped = juce::jlimit(0, numSamples - 1, offset);

      scheduledEvents_.push_back(ScheduledMidiEvent{clamped,
                                                    false,
                                                    juce::MidiMessage::noteOff(pending.channel, pending.noteNumber)});
    }

    if (remainingCount < pendingSize)
      pendingNoteOffs_.resize(remainingCount);
  }

  auto computeSwingOffset = [&](Layer layer, int stepIndex, double stepLenPpq) -> double {
    const float amount = (layer == Layer::Base) ? baseSwing : compoundSwing;
    if (amount <= 0.0f || stepLenPpq <= 0.0)
      return 0.0;

    // Delay every 2nd step (classic off-beat swing).
    if ((stepIndex & 1) == 0)
      return 0.0;

    return (static_cast<double>(amount) * 0.5) * stepLenPpq;
  };

  auto computeLaybackOffset = [&](Layer layer, int lane, double bpmNow, double stepLenPpq) -> double {
    const float ms = (layer == Layer::Base) ? baseLaybackMs : compoundLaybackMs;
    if (ms <= 0.0f || bpmNow <= 0.0 || stepLenPpq <= 0.0)
      return 0.0;

    // J-Dilla-esque: delay the backbeat (SD / CP / RS).
    const bool isBackbeatLane = (lane == 1) || (lane == 6) || (lane == 7);
    if (!isBackbeatLane)
      return 0.0;

    const double ppqOffset = (bpmNow / 60000.0) * static_cast<double>(ms);
    return std::min(ppqOffset, stepLenPpq * 0.90);
  };

  auto computeHumanizeOffset = [&](Layer layer, int lane, int64_t stepNumber, int stepIndex, double bpmNow, double stepLenPpq) -> double {
    const float ms = (layer == Layer::Base) ? baseHumanizeMs : compoundHumanizeMs;
    if (ms <= 0.0f || bpmNow <= 0.0 || stepLenPpq <= 0.0)
      return 0.0;

    const auto layerBits = (layer == Layer::Compound) ? 0xA6C1E5C3u : 0x1F123BB5u;
    const auto laneBits = static_cast<uint32_t>(lane) * 0x85EBCA6Bu;
    const auto stepBits = static_cast<uint32_t>(stepIndex) * 0x9E3779B9u;
    const float r = hashToUnitFloat(seed ^ 0x27D4EB2Du, stepNumber, laneBits ^ stepBits ^ layerBits);

    const double msOffset = static_cast<double>(r) * static_cast<double>(ms);
    const double ppqOffset = (bpmNow / 60000.0) * msOffset;
    return std::min(ppqOffset, stepLenPpq * 0.90);
  };

  const auto vel = juce::jlimit(0.0f, 1.0f, static_cast<float>(outputVelocity) / 127.0f);
  const float baseVelAccent = vel + (baseAccent * (1.0f - vel));
  const float compoundVelAccent = vel + (compoundAccent * (1.0f - vel));

  auto scheduleNotesForStep = [&](Layer layer,
                                  int64_t stepNumber,
                                  int stepIndex,
                                  double relStepPpq,
                                  double stepLenPpq,
                                  const std::array<uint32_t, kNumInstruments>& laneMasksForLayer,
                                  const std::array<uint32_t, kNumInstruments>& laneAccentMasksForLayer)
  {
    const int64_t baseWindow = static_cast<int64_t>(std::floor(relStepPpq / baseStepLenPpq));
    if (chooseLayerForWindow(baseWindow) != layer)
      return;

    const uint32_t bit = 1u << static_cast<uint32_t>(stepIndex);
    const double stepSwing = computeSwingOffset(layer, stepIndex, stepLenPpq);
    const float accentedVel = (layer == Layer::Base) ? baseVelAccent : compoundVelAccent;

    for (int lane = 0; lane < kNumInstruments; ++lane)
    {
      if ((laneMasksForLayer[static_cast<size_t>(lane)] & bit) == 0u)
        continue;

      if (!passDensity(baseWindow, layer, lane, stepNumber))
        continue;

      const int noteNumber = laneNotes[static_cast<size_t>(lane)];
      const bool accented = (laneAccentMasksForLayer[static_cast<size_t>(lane)] & bit) != 0u;
      const float laneVel = accented ? accentedVel : vel;

      const double layback = computeLaybackOffset(layer, lane, bpm, stepLenPpq);
      const double humanize = computeHumanizeOffset(layer, lane, stepNumber, stepIndex, bpm, stepLenPpq);
      const double totalDelay = std::min(stepSwing + layback + humanize, stepLenPpq * 0.95);

      const double relNoteOnPpq = relStepPpq + totalDelay;

      if (relNoteOnPpq >= relBlockStartPpq && relNoteOnPpq < relBlockEndPpq)
      {
        const auto onOffset = static_cast<int>(std::floor(((relNoteOnPpq - relBlockStartPpq) / ppqPerSample) + 0.5));
        const auto onClamped = juce::jlimit(0, numSamples - 1, onOffset);
        scheduledEvents_.push_back(
            ScheduledMidiEvent{onClamped, true, juce::MidiMessage::noteOn(kMidiChannel, noteNumber, laneVel)});
      }
      else
      {
        pendingNoteOns_.push_back(PendingNoteOn{ppqOrigin_ + relNoteOnPpq, noteNumber, kMidiChannel, laneVel});
      }

      const double relNoteOffPpq = relNoteOnPpq + (static_cast<double>(gate) * stepLenPpq);
      if (relNoteOffPpq >= relBlockStartPpq && relNoteOffPpq < relBlockEndPpq)
      {
        const auto offOffset =
            static_cast<int>(std::floor(((relNoteOffPpq - relBlockStartPpq) / ppqPerSample) + 0.5));
        const auto offClamped = juce::jlimit(0, numSamples - 1, offOffset);
        scheduledEvents_.push_back(
            ScheduledMidiEvent{offClamped, false, juce::MidiMessage::noteOff(kMidiChannel, noteNumber)});
      }
      else
      {
        pendingNoteOffs_.push_back(PendingNoteOff{ppqOrigin_ + relNoteOffPpq, noteNumber, kMidiChannel});
      }
    }
  };

  // Base + Compound event generation.
  // Independent: both loops run freely and re-align at LCM-like points.
  // Mutual Reset: when either loop hits its head, the other is forced back to its head.
  //
  // v0.1 note: "Sync" ignores the Ratio (both loops run at host tempo).
  //
  // Base layer (Base grid).
  {
    if (!isMutualReset)
    {
      int64_t step = static_cast<int64_t>(std::floor(relBlockStartPpq / baseStepLenPpq));
      if ((static_cast<double>(step) * baseStepLenPpq) < (relBlockStartPpq - 1.0e-9))
        ++step;

      for (;; ++step)
      {
        const double relStepPpq = static_cast<double>(step) * baseStepLenPpq;
        if (relStepPpq >= relBlockEndPpq)
          break;

        int stepIndex = static_cast<int>(step % baseSteps);
        if (stepIndex < 0)
          stepIndex += baseSteps;

        scheduleNotesForStep(Layer::Base, step, stepIndex, relStepPpq, baseStepLenPpq, baseLaneMasks, baseLaneAccentMasks);
      }
    }
    else
    {
      const double baseLoopLenPpq = baseStepLenPpq * static_cast<double>(baseSteps);
      const double compoundLoopLenPpq = compoundStepLenPpq * static_cast<double>(compoundSteps);
      const double cycleLenPpq = juce::jmax(1.0e-9, std::min(baseLoopLenPpq, compoundLoopLenPpq));

      int64_t cycle = static_cast<int64_t>(std::floor(relBlockStartPpq / cycleLenPpq));

      for (;; ++cycle)
      {
        const double cycleStart = static_cast<double>(cycle) * cycleLenPpq;
        if (cycleStart >= relBlockEndPpq)
          break;

        const double cycleEnd = cycleStart + cycleLenPpq;
        const double windowStart = std::max(relBlockStartPpq, cycleStart);
        const double windowEnd = std::min(relBlockEndPpq, cycleEnd);

        // Base steps restart at cycle start.
        {
          int64_t k = static_cast<int64_t>(std::floor((windowStart - cycleStart) / baseStepLenPpq));
          if ((cycleStart + (static_cast<double>(k) * baseStepLenPpq)) < (windowStart - 1.0e-9))
            ++k;

          for (;; ++k)
          {
            const double relStepPpq = cycleStart + (static_cast<double>(k) * baseStepLenPpq);
            if (relStepPpq >= windowEnd)
              break;

            const int stepIndex = static_cast<int>(k % baseSteps);

            const int64_t stepNumber = static_cast<int64_t>(std::floor(relStepPpq / baseStepLenPpq));
            scheduleNotesForStep(Layer::Base,
                                 stepNumber,
                                 stepIndex,
                                 relStepPpq,
                                 baseStepLenPpq,
                                 baseLaneMasks,
                                 baseLaneAccentMasks);
          }
        }

        // Compound steps restart at cycle start.
        {
          const double stepLen = compoundStepLenPpq;

          int64_t k = static_cast<int64_t>(std::floor((windowStart - cycleStart) / stepLen));
          if ((cycleStart + (static_cast<double>(k) * stepLen)) < (windowStart - 1.0e-9))
            ++k;

          for (;; ++k)
          {
            const double relStepPpq = cycleStart + (static_cast<double>(k) * stepLen);
            if (relStepPpq >= windowEnd)
              break;

            const int stepIndex = static_cast<int>(k % compoundSteps);

            const int64_t stepNumber = static_cast<int64_t>(std::floor(relStepPpq / stepLen));
            scheduleNotesForStep(Layer::Compound,
                                 stepNumber,
                                 stepIndex,
                                 relStepPpq,
                                 stepLen,
                                 compoundLaneMasks,
                                 compoundLaneAccentMasks);
          }
        }
      }
    }
  }

  // Compound layer in Independent mode.
  if (!isMutualReset)
  {
    int64_t step = static_cast<int64_t>(std::floor(relBlockStartPpq / compoundStepLenPpq));
    if ((static_cast<double>(step) * compoundStepLenPpq) < (relBlockStartPpq - 1.0e-9))
      ++step;

    for (;; ++step)
    {
      const double relStepPpq = static_cast<double>(step) * compoundStepLenPpq;
      if (relStepPpq >= relBlockEndPpq)
        break;

      int stepIndex = static_cast<int>(step % compoundSteps);
      if (stepIndex < 0)
        stepIndex += compoundSteps;

      scheduleNotesForStep(Layer::Compound,
                           step,
                           stepIndex,
                           relStepPpq,
                           compoundStepLenPpq,
                           compoundLaneMasks,
                           compoundLaneAccentMasks);
    }
  }

  std::sort(scheduledEvents_.begin(),
            scheduledEvents_.end(),
            [](const ScheduledMidiEvent& a, const ScheduledMidiEvent& b) {
    if (a.sampleOffset != b.sampleOffset)
      return a.sampleOffset < b.sampleOffset;
    if (a.isNoteOn != b.isNoteOn)
      return a.isNoteOn == false; // note-off before note-on
    return false;
  });

  for (const auto& e : scheduledEvents_)
    midiMessages.addEvent(e.message, e.sampleOffset);

  if (usingInternalClock)
    internalPpqPosition_ += expectedDelta;

  flushStandaloneMidi(callbackStartTimeMs);
}

bool PolyPhaseBlenderAudioProcessor::hasEditor() const
{
  return true;
}

juce::AudioProcessorEditor* PolyPhaseBlenderAudioProcessor::createEditor()
{
  ppb::diag::log("createEditor begin | host=" + ppb::diag::currentHostDescription());

  try
  {
    auto* editor = new PolyPhaseBlenderAudioProcessorEditor(*this);
    ppb::diag::log("createEditor success | runtimeLog=" + ppb::diag::getRuntimeLogFile().getFullPathName());
    return editor;
  }
  catch (const std::exception& exception)
  {
    const auto reason = "WebUI editor creation threw std::exception: " + juce::String(exception.what());
    ppb::diag::log("createEditor exception | " + reason);
    return new DiagnosticFallbackEditor(*this, reason);
  }
  catch (...)
  {
    const auto reason = juce::String("WebUI editor creation threw an unknown exception.");
    ppb::diag::log("createEditor exception | " + reason);
    return new DiagnosticFallbackEditor(*this, reason);
  }
}

PolyPhaseBlenderAudioProcessor::UiTransportSnapshot PolyPhaseBlenderAudioProcessor::getUiTransportSnapshot() const noexcept
{
  UiTransportSnapshot s;
  s.isPlaying = uiIsPlaying_.load(std::memory_order_relaxed);
  s.isInternalClock = uiIsInternalClock_.load(std::memory_order_relaxed);
  s.bpm = uiBpm_.load(std::memory_order_relaxed);
  s.ppqPosition = uiPpqPosition_.load(std::memory_order_relaxed);
  s.ppqOrigin = uiPpqOrigin_.load(std::memory_order_relaxed);
  s.timeSigNumerator = uiTimeSigNum_.load(std::memory_order_relaxed);
  s.timeSigDenominator = uiTimeSigDen_.load(std::memory_order_relaxed);
  s.baseStepIndex = uiBaseStepIndex_.load(std::memory_order_relaxed);
  s.compoundStepIndex = uiCompoundStepIndex_.load(std::memory_order_relaxed);
  return s;
}

double PolyPhaseBlenderAudioProcessor::getSelectedRatioAsDouble() const noexcept
{
  const auto ratioPresetIndex = static_cast<int>(std::round(apvts.getRawParameterValue("ratioPreset")->load()));
  if (ratioPresetIndex == 7)
  {
    const auto a = static_cast<int>(std::round(apvts.getRawParameterValue("customRatioNumerator")->load()));
    const auto b = static_cast<int>(std::round(apvts.getRawParameterValue("customRatioDenominator")->load()));
    const int num = juce::jlimit(1, 16, a);
    const int den = juce::jlimit(1, 16, b);
    return static_cast<double>(num) / static_cast<double>(den);
  }

  return ratioAsDouble(ratioPresetIndex);
}

void PolyPhaseBlenderAudioProcessor::getStateInformation(juce::MemoryBlock& destData)
{
  ppb::diag::log("getStateInformation begin");
  auto state = apvts.copyState();
  // Save full 8-lane patterns.
  for (int lane = 0; lane < kNumInstruments; ++lane)
  {
    const auto laneIndex = static_cast<size_t>(lane);
    state.setProperty(juce::Identifier(juce::String(kStateBaseLanePrefix) + juce::String(lane)),
                      static_cast<int>(baseLaneMasks_[laneIndex].load(std::memory_order_relaxed)),
                      nullptr);
    state.setProperty(juce::Identifier(juce::String(kStateCompoundLanePrefix) + juce::String(lane)),
                      static_cast<int>(compoundLaneMasks_[laneIndex].load(std::memory_order_relaxed)),
                      nullptr);
    state.setProperty(juce::Identifier(juce::String(kStateBaseAccentLanePrefix) + juce::String(lane)),
                      static_cast<int>(baseLaneAccentMasks_[laneIndex].load(std::memory_order_relaxed)),
                      nullptr);
    state.setProperty(juce::Identifier(juce::String(kStateCompoundAccentLanePrefix) + juce::String(lane)),
                      static_cast<int>(compoundLaneAccentMasks_[laneIndex].load(std::memory_order_relaxed)),
                      nullptr);
  }

  // Legacy lane-0-only masks (16 steps) for backwards compatibility.
  state.setProperty(kStateBasePattern,
                    static_cast<int>(baseLaneMasks_[0].load(std::memory_order_relaxed) & 0xffffu),
                    nullptr);
  state.setProperty(kStateCompoundPattern,
                    static_cast<int>(compoundLaneMasks_[0].load(std::memory_order_relaxed) & 0xffffu),
                    nullptr);

  if (auto xml = state.createXml())
  {
    copyXmlToBinary(*xml, destData);
    ppb::diag::log("getStateInformation end | bytes=" + juce::String(static_cast<int>(destData.getSize())));
  }
}

void PolyPhaseBlenderAudioProcessor::setStateInformation(const void* data, int sizeInBytes)
{
  ppb::diag::log("setStateInformation begin | bytes=" + juce::String(sizeInBytes));

  if (auto xml = getXmlFromBinary(data, sizeInBytes))
  {
    const auto state = juce::ValueTree::fromXml(*xml);
    if (state.isValid())
    {
      apvts.replaceState(state);

      const auto baseLegacy = static_cast<uint32_t>(static_cast<int>(state.getProperty(kStateBasePattern, 0)));
      const auto compoundLegacy = static_cast<uint32_t>(static_cast<int>(state.getProperty(kStateCompoundPattern, 0)));

      for (int lane = 0; lane < kNumInstruments; ++lane)
      {
        const auto laneIndex = static_cast<size_t>(lane);
        const auto baseId = juce::Identifier(juce::String(kStateBaseLanePrefix) + juce::String(lane));
        const auto compId = juce::Identifier(juce::String(kStateCompoundLanePrefix) + juce::String(lane));
        const auto baseAccId = juce::Identifier(juce::String(kStateBaseAccentLanePrefix) + juce::String(lane));
        const auto compAccId = juce::Identifier(juce::String(kStateCompoundAccentLanePrefix) + juce::String(lane));

        const int baseDefault = (lane == 0) ? static_cast<int>(baseLegacy) : 0;
        const int compDefault = (lane == 0) ? static_cast<int>(compoundLegacy) : 0;

        baseLaneMasks_[laneIndex].store(static_cast<uint32_t>(static_cast<int>(state.getProperty(baseId, baseDefault))),
                                        std::memory_order_relaxed);
        compoundLaneMasks_[laneIndex].store(static_cast<uint32_t>(static_cast<int>(state.getProperty(compId, compDefault))),
                                            std::memory_order_relaxed);

        baseLaneAccentMasks_[laneIndex].store(static_cast<uint32_t>(static_cast<int>(state.getProperty(baseAccId, 0))),
                                              std::memory_order_relaxed);
        compoundLaneAccentMasks_[laneIndex].store(static_cast<uint32_t>(static_cast<int>(state.getProperty(compAccId, 0))),
                                                  std::memory_order_relaxed);
      }

      ppb::diag::log("setStateInformation end | state restored");
    }
  }
  else
  {
    ppb::diag::log("setStateInformation end | no XML payload");
  }
}

uint32_t PolyPhaseBlenderAudioProcessor::getBaseLaneMask(int lane) const noexcept
{
  if (lane < 0 || lane >= kNumInstruments)
    return 0;
  return baseLaneMasks_[static_cast<size_t>(lane)].load(std::memory_order_relaxed);
}

uint32_t PolyPhaseBlenderAudioProcessor::getCompoundLaneMask(int lane) const noexcept
{
  if (lane < 0 || lane >= kNumInstruments)
    return 0;
  return compoundLaneMasks_[static_cast<size_t>(lane)].load(std::memory_order_relaxed);
}

void PolyPhaseBlenderAudioProcessor::setBaseLaneMask(int lane, uint32_t mask) noexcept
{
  if (lane < 0 || lane >= kNumInstruments)
    return;
  baseLaneMasks_[static_cast<size_t>(lane)].store(mask, std::memory_order_relaxed);
}

void PolyPhaseBlenderAudioProcessor::setCompoundLaneMask(int lane, uint32_t mask) noexcept
{
  if (lane < 0 || lane >= kNumInstruments)
    return;
  compoundLaneMasks_[static_cast<size_t>(lane)].store(mask, std::memory_order_relaxed);
}

uint32_t PolyPhaseBlenderAudioProcessor::getBaseLaneAccentMask(int lane) const noexcept
{
  if (lane < 0 || lane >= kNumInstruments)
    return 0;
  return baseLaneAccentMasks_[static_cast<size_t>(lane)].load(std::memory_order_relaxed);
}

uint32_t PolyPhaseBlenderAudioProcessor::getCompoundLaneAccentMask(int lane) const noexcept
{
  if (lane < 0 || lane >= kNumInstruments)
    return 0;
  return compoundLaneAccentMasks_[static_cast<size_t>(lane)].load(std::memory_order_relaxed);
}

void PolyPhaseBlenderAudioProcessor::setBaseLaneAccentMask(int lane, uint32_t mask) noexcept
{
  if (lane < 0 || lane >= kNumInstruments)
    return;
  baseLaneAccentMasks_[static_cast<size_t>(lane)].store(mask, std::memory_order_relaxed);
}

void PolyPhaseBlenderAudioProcessor::setCompoundLaneAccentMask(int lane, uint32_t mask) noexcept
{
  if (lane < 0 || lane >= kNumInstruments)
    return;
  compoundLaneAccentMasks_[static_cast<size_t>(lane)].store(mask, std::memory_order_relaxed);
}

uint16_t PolyPhaseBlenderAudioProcessor::getBasePatternMask() const noexcept
{
  return static_cast<uint16_t>(getBaseLaneMask(0) & 0xffffu);
}

uint16_t PolyPhaseBlenderAudioProcessor::getCompoundPatternMask() const noexcept
{
  return static_cast<uint16_t>(getCompoundLaneMask(0) & 0xffffu);
}

bool PolyPhaseBlenderAudioProcessor::hasVirtualMidiOutput() const noexcept
{
  return virtualMidiOutput_ != nullptr;
}

juce::String PolyPhaseBlenderAudioProcessor::getVirtualMidiOutputName() const
{
  if (virtualMidiOutput_ == nullptr)
    return {};
  return virtualMidiOutput_->getName();
}

void PolyPhaseBlenderAudioProcessor::setBasePatternMask(uint16_t mask) noexcept
{
  // Legacy API affects lane 0 only.
  setBaseLaneMask(0, static_cast<uint32_t>(mask));
}

void PolyPhaseBlenderAudioProcessor::setCompoundPatternMask(uint16_t mask) noexcept
{
  // Legacy API affects lane 0 only.
  setCompoundLaneMask(0, static_cast<uint32_t>(mask));
}

juce::AudioProcessorValueTreeState::ParameterLayout PolyPhaseBlenderAudioProcessor::createParameterLayout()
{
  std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

  params.push_back(std::make_unique<juce::AudioParameterChoice>(
      juce::ParameterID{"mode", 1}, "Mode", juce::StringArray{"Sync", "Phase"}, 1));

  params.push_back(std::make_unique<juce::AudioParameterChoice>(
      juce::ParameterID{"ratioPreset", 1},
      "Ratio Preset",
      juce::StringArray{"1:1", "3:2", "4:3", "5:4", "2:1", "3:1", "5:3", "Custom"},
      0));

  params.push_back(std::make_unique<juce::AudioParameterInt>(
      juce::ParameterID{"customRatioNumerator", 1}, "Custom Ratio A", 1, 16, 1));

  params.push_back(std::make_unique<juce::AudioParameterInt>(
      juce::ParameterID{"customRatioDenominator", 1}, "Custom Ratio B", 1, 16, 1));

  params.push_back(std::make_unique<juce::AudioParameterChoice>(
      juce::ParameterID{"loopControl", 1}, "Loop Control", juce::StringArray{"Independent", "Mutual Reset"}, 0));

  params.push_back(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{"clockSource", 1},
                                                                "Clock Source",
                                                                juce::StringArray{"Auto", "Host", "Internal"},
                                                                0));

  params.push_back(
      std::make_unique<juce::AudioParameterBool>(juce::ParameterID{"internalPlay", 1}, "Internal Play", false));

  params.push_back(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"internalBpm", 1},
                                                               "Internal BPM",
                                                               juce::NormalisableRange<float>{20.0f, 300.0f, 1.0f},
                                                               120.0f));

  params.push_back(std::make_unique<juce::AudioParameterChoice>(
      juce::ParameterID{"baseSteps", 1}, "Base Steps", juce::StringArray{"16", "24"}, 0));

  params.push_back(std::make_unique<juce::AudioParameterChoice>(
      juce::ParameterID{"compoundSteps", 1}, "Compound Steps", juce::StringArray{"16", "24"}, 1));

  params.push_back(std::make_unique<juce::AudioParameterFloat>(
      juce::ParameterID{"crossfaderX", 1}, "Crossfader", juce::NormalisableRange<float>{0.0f, 1.0f, 0.0f}, 0.0f));

  params.push_back(std::make_unique<juce::AudioParameterFloat>(
      juce::ParameterID{"density", 1}, "Density", juce::NormalisableRange<float>{0.0f, 1.0f, 0.0f}, 1.0f));

  params.push_back(
      std::make_unique<juce::AudioParameterInt>(juce::ParameterID{"outputNote", 1}, "Kit Root Note", 0, 127, 36));
  params.push_back(std::make_unique<juce::AudioParameterInt>(juce::ParameterID{"outputVelocity", 1}, "Output Velocity", 1, 127, 100));

  params.push_back(std::make_unique<juce::AudioParameterFloat>(
      juce::ParameterID{"gate", 1}, "Gate", juce::NormalisableRange<float>{0.05f, 1.0f, 0.0f}, 0.50f));

  params.push_back(std::make_unique<juce::AudioParameterInt>(
      juce::ParameterID{"seed", 1}, "Seed", 0, std::numeric_limits<int>::max(), 0));

  params.push_back(std::make_unique<juce::AudioParameterFloat>(
      juce::ParameterID{"baseSwing", 1}, "Base Swing", juce::NormalisableRange<float>{0.0f, 1.0f, 0.0f}, 0.0f));

  params.push_back(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"baseLaybackMs", 1},
                                                               "Base Layback (ms)",
                                                               juce::NormalisableRange<float>{0.0f, 60.0f, 0.1f},
                                                               0.0f));

  params.push_back(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"compoundSwing", 1},
                                                               "Compound Swing",
                                                               juce::NormalisableRange<float>{0.0f, 1.0f, 0.0f},
                                                               0.0f));

  params.push_back(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"compoundLaybackMs", 1},
                                                               "Compound Layback (ms)",
                                                               juce::NormalisableRange<float>{0.0f, 60.0f, 0.1f},
                                                               0.0f));

  params.push_back(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"baseHumanizeMs", 1},
                                                               "Base Humanize (ms)",
                                                               juce::NormalisableRange<float>{0.0f, 40.0f, 0.1f},
                                                               0.0f));

  params.push_back(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"baseAccent", 1},
                                                               "Base Accent",
                                                               juce::NormalisableRange<float>{0.0f, 1.0f, 0.0f},
                                                               0.50f));

  params.push_back(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"compoundHumanizeMs", 1},
                                                               "Compound Humanize (ms)",
                                                               juce::NormalisableRange<float>{0.0f, 40.0f, 0.1f},
                                                               0.0f));

  params.push_back(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"compoundAccent", 1},
                                                               "Compound Accent",
                                                               juce::NormalisableRange<float>{0.0f, 1.0f, 0.0f},
                                                               0.50f));

  return {params.begin(), params.end()};
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
  return new PolyPhaseBlenderAudioProcessor();
}
