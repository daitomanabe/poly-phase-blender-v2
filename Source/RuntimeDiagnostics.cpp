#include "RuntimeDiagnostics.h"

#include <mutex>

namespace
{
std::unique_ptr<juce::FileLogger>& runtimeLogger()
{
  static std::once_flag once;
  static std::unique_ptr<juce::FileLogger> logger;

  std::call_once(once, []
  {
    logger.reset(juce::FileLogger::createDefaultAppLogger("PolyPhaseBlender",
                                                          "runtime.log",
                                                          "Poly-Phase Blender runtime diagnostics",
                                                          512 * 1024));
  });

  return logger;
}
} // namespace

juce::File ppb::diag::getRuntimeLogFile()
{
  return juce::FileLogger::getSystemLogFileFolder()
      .getChildFile("PolyPhaseBlender")
      .getChildFile("runtime.log");
}

juce::String ppb::diag::currentHostDescription()
{
  const juce::PluginHostType hostType;
  return juce::String(hostType.getHostDescription());
}

juce::String ppb::diag::wrapperTypeToString(juce::AudioProcessor::WrapperType wrapperType)
{
  switch (wrapperType)
  {
    case juce::AudioProcessor::wrapperType_Undefined: return "Undefined";
    case juce::AudioProcessor::wrapperType_VST: return "VST";
    case juce::AudioProcessor::wrapperType_VST3: return "VST3";
    case juce::AudioProcessor::wrapperType_AudioUnit: return "AudioUnit";
    case juce::AudioProcessor::wrapperType_AudioUnitv3: return "AudioUnitv3";
    case juce::AudioProcessor::wrapperType_AAX: return "AAX";
    case juce::AudioProcessor::wrapperType_Standalone: return "Standalone";
    case juce::AudioProcessor::wrapperType_LV2: return "LV2";
    default: return "Other";
  }
}

void ppb::diag::log(const juce::String& message)
{
  if (auto& logger = runtimeLogger())
    logger->logMessage(message);

  juce::Logger::writeToLog(message);
}

void ppb::diag::logProcessorTopology(const juce::AudioProcessor& processor, const juce::String& context)
{
  log(context + " | host=" + currentHostDescription()
      + " | wrapper=" + wrapperTypeToString(processor.wrapperType)
      + " | audioIn=" + juce::String(processor.getMainBusNumInputChannels())
      + " | audioOut=" + juce::String(processor.getMainBusNumOutputChannels())
      + " | acceptsMidi=" + juce::String(processor.acceptsMidi() ? "yes" : "no")
      + " | producesMidi=" + juce::String(processor.producesMidi() ? "yes" : "no")
      + " | isMidiEffect=" + juce::String(processor.isMidiEffect() ? "yes" : "no"));
}
