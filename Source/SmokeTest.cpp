#include "PluginProcessor.h"

#include <functional>
#include <iostream>
#include <tuple>

namespace
{
double barLengthInPpq(int timeSigNumerator, int timeSigDenominator)
{
  const int num = (timeSigNumerator > 0) ? timeSigNumerator : 4;
  const int den = (timeSigDenominator > 0) ? timeSigDenominator : 4;
  return static_cast<double>(num) * (4.0 / static_cast<double>(den));
}

class TestPlayHead final : public juce::AudioPlayHead
{
public:
  TestPlayHead(double bpmToUse, int timeSigNum, int timeSigDen)
      : bpm(bpmToUse)
      , sigNum(timeSigNum)
      , sigDen(timeSigDen)
  {
  }

  void setIsPlaying(bool shouldPlay) { isPlaying = shouldPlay; }

  void setPpqPosition(double ppq)
  {
    ppqPosition = ppq;
    const double barLen = barLengthInPpq(sigNum, sigDen);
    ppqPositionOfLastBarStart = (barLen > 0.0) ? (std::floor(ppq / barLen) * barLen) : 0.0;
  }

  juce::Optional<PositionInfo> getPosition() const override
  {
    PositionInfo info;
    info.setIsPlaying(isPlaying);
    info.setIsRecording(false);
    info.setIsLooping(false);
    info.setTimeSignature(TimeSignature{sigNum, sigDen});
    info.setBpm(bpm);
    info.setPpqPosition(ppqPosition);
    info.setPpqPositionOfLastBarStart(ppqPositionOfLastBarStart);
    return info;
  }

private:
  double bpm = 120.0;
  int sigNum = 4;
  int sigDen = 4;
  bool isPlaying = true;
  double ppqPosition = 0.0;
  double ppqPositionOfLastBarStart = 0.0;
};

void setParamValue(juce::AudioProcessorValueTreeState& apvts, const juce::String& paramId, float valueInParamUnits)
{
  if (auto* param = apvts.getParameter(paramId))
  {
    const auto normalized = param->convertTo0to1(valueInParamUnits);
    param->beginChangeGesture();
    param->setValueNotifyingHost(normalized);
    param->endChangeGesture();
  }
}
} // namespace

int main()
{
  constexpr double sampleRate = 44100.0;
  constexpr int blockSize = 512;

  auto countMidi = [&](PolyPhaseBlenderAudioProcessor& processor, int numBlocks, std::function<void(int)> perBlock) {
    juce::AudioBuffer<float> buffer(2, blockSize);
    buffer.clear();

    int totalEvents = 0;
    int noteOnCount = 0;
    int noteOffCount = 0;

    for (int block = 0; block < numBlocks; ++block)
    {
      perBlock(block);

      juce::MidiBuffer midi;
      processor.processBlock(buffer, midi);

      for (const auto metadata : midi)
      {
        const auto msg = metadata.getMessage();
        ++totalEvents;
        if (msg.isNoteOn())
          ++noteOnCount;
        else if (msg.isNoteOff())
          ++noteOffCount;
      }
    }

    return std::make_tuple(totalEvents, noteOnCount, noteOffCount);
  };

  auto runHostClockTest = [&]() -> bool {
    constexpr double hostBpm = 120.0;

    PolyPhaseBlenderAudioProcessor processor;
    processor.setRateAndBufferSizeDetails(sampleRate, blockSize);
    processor.prepareToPlay(sampleRate, blockSize);

    TestPlayHead playHead(hostBpm, 4, 4);
    playHead.setIsPlaying(true);
    playHead.setPpqPosition(0.0);
    processor.setPlayHead(&playHead);

    setParamValue(processor.apvts, "clockSource", 1.0f); // Host

    // Exercise Custom ratio (A:B) path.
    setParamValue(processor.apvts, "ratioPreset", 7.0f);            // Custom
    setParamValue(processor.apvts, "customRatioNumerator", 3.0f);   // A
    setParamValue(processor.apvts, "customRatioDenominator", 2.0f); // B

    const double ppqPerSample = (hostBpm / 60.0) / sampleRate;
    const double ppqPerBlock = ppqPerSample * static_cast<double>(blockSize);
    double ppq = 0.0;

    const auto [totalEvents, noteOnCount, noteOffCount] = countMidi(processor, 220, [&](int) {
      playHead.setPpqPosition(ppq);
      ppq += ppqPerBlock;
    });

    std::cout << "Host clock ratio: " << processor.getSelectedRatioAsDouble() << "\n";
    std::cout << "Host clock MIDI events: " << totalEvents << " (note-on " << noteOnCount << ", note-off " << noteOffCount
              << ")\n";

    return (totalEvents > 0 && noteOnCount > 0);
  };

  auto runInternalClockTest = [&]() -> bool {
    constexpr double internalBpm = 120.0;

    PolyPhaseBlenderAudioProcessor processor;
    processor.setRateAndBufferSizeDetails(sampleRate, blockSize);
    processor.prepareToPlay(sampleRate, blockSize);

    processor.setPlayHead(nullptr);

    setParamValue(processor.apvts, "clockSource", 2.0f);   // Internal
    setParamValue(processor.apvts, "internalBpm", 120.0f); // BPM
    setParamValue(processor.apvts, "internalPlay", 1.0f);  // Play

    // Exercise Custom ratio (A:B) path.
    setParamValue(processor.apvts, "ratioPreset", 7.0f);            // Custom
    setParamValue(processor.apvts, "customRatioNumerator", 3.0f);   // A
    setParamValue(processor.apvts, "customRatioDenominator", 2.0f); // B

    const auto [totalEvents, noteOnCount, noteOffCount] = countMidi(processor, 220, [&](int) {});

    std::cout << "Internal clock BPM: " << internalBpm << "\n";
    std::cout << "Internal clock ratio: " << processor.getSelectedRatioAsDouble() << "\n";
    std::cout << "Internal clock MIDI events: " << totalEvents << " (note-on " << noteOnCount << ", note-off "
              << noteOffCount << ")\n";

    return (totalEvents > 0 && noteOnCount > 0);
  };

  const bool okHost = runHostClockTest();
  const bool okInternal = runInternalClockTest();
  return (okHost && okInternal) ? 0 : 1;
}
