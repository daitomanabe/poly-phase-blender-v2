#include "PluginEditor.h"

#include "PPBBuildInfo.h"
#include "RuntimeDiagnostics.h"

#include <cmath>
#include <cstring>
#include <limits>
#include <optional>
#include <unordered_map>

#ifndef PPB_WEB_UI_ENTRY
 #define PPB_WEB_UI_ENTRY ""
#endif

namespace
{
constexpr int kFooterHeight = 24;

juce::String buildInfoText()
{
  return "JUCE WebUI host  |  v" + juce::String(ppb::BuildInfo::version) + " (" + juce::String(ppb::BuildInfo::gitHash)
         + ")  |  build " + juce::String(ppb::BuildInfo::buildTimestamp);
}

const char* getMimeForExtension(const juce::String& extension)
{
  static const std::unordered_map<std::string, const char*> mimeMap {
    { "htm", "text/html" },
    { "html", "text/html" },
    { "txt", "text/plain" },
    { "svg", "image/svg+xml" },
    { "ico", "image/vnd.microsoft.icon" },
    { "json", "application/json" },
    { "png", "image/png" },
    { "css", "text/css" },
    { "map", "application/json" },
    { "js", "text/javascript" },
    { "woff2", "font/woff2" },
  };

  const auto key = extension.toLowerCase().toStdString();
  if (const auto it = mimeMap.find(key); it != mimeMap.end())
    return it->second;

  return "application/octet-stream";
}

juce::String normaliseResourcePath(const juce::String& requestedPath)
{
  auto path = requestedPath.upToFirstOccurrenceOf("?", false, false)
                           .upToFirstOccurrenceOf("#", false, false);

  if (path.isEmpty() || path == "/")
    return "index.html";

  return path.fromFirstOccurrenceOf("/", false, false);
}

std::optional<juce::WebBrowserComponent::Resource> createResourceForRequest(const juce::File& uiEntry,
                                                                            const juce::String& requestedPath)
{
  if (!uiEntry.existsAsFile())
    return std::nullopt;

  const auto relativePath = normaliseResourcePath(requestedPath);
  const auto resourceFile = uiEntry.getParentDirectory().getChildFile(relativePath);

  if (!resourceFile.existsAsFile())
    return std::nullopt;

  juce::MemoryBlock block;
  if (!resourceFile.loadFileAsData(block))
    return std::nullopt;

  std::vector<std::byte> bytes(block.getSize());
  if (block.getSize() > 0)
    std::memcpy(bytes.data(), block.getData(), block.getSize());

  return juce::WebBrowserComponent::Resource { std::move(bytes),
                                               juce::String(getMimeForExtension(resourceFile.getFileExtension().fromFirstOccurrenceOf(".", false, false))) };
}

juce::var makeObject()
{
  return juce::var(new juce::DynamicObject());
}

void setProperty(juce::var& object, const juce::Identifier& key, juce::var value)
{
  if (auto* dynamicObject = object.getDynamicObject())
    dynamicObject->setProperty(key, std::move(value));
}

juce::String toJson(const juce::var& value)
{
  return juce::JSON::toString(value, false);
}

int readChoiceParameter(const juce::AudioProcessorValueTreeState& apvts, const juce::String& parameterId)
{
  if (const auto* rawValue = apvts.getRawParameterValue(parameterId))
    return static_cast<int>(std::round(rawValue->load()));

  return 0;
}

double readFloatParameter(const juce::AudioProcessorValueTreeState& apvts, const juce::String& parameterId, double fallback = 0.0)
{
  if (const auto* rawValue = apvts.getRawParameterValue(parameterId))
    return static_cast<double>(rawValue->load());

  return fallback;
}

int readIntParameter(const juce::AudioProcessorValueTreeState& apvts, const juce::String& parameterId, int fallback = 0)
{
  if (const auto* rawValue = apvts.getRawParameterValue(parameterId))
    return static_cast<int>(std::round(rawValue->load()));

  return fallback;
}

juce::var makeLaneMaskArray(const PolyPhaseBlenderAudioProcessor& processor,
                            int stepCount,
                            bool compoundLayer,
                            bool accentLayer)
{
  const uint32_t activeMask = (stepCount <= 16) ? 0xffffu : 0xffffffu;
  juce::Array<juce::var> values;
  values.ensureStorageAllocated(PolyPhaseBlenderAudioProcessor::kNumInstruments);

  for (int lane = 0; lane < PolyPhaseBlenderAudioProcessor::kNumInstruments; ++lane)
  {
    uint32_t laneMask = 0;

    if (!compoundLayer && !accentLayer)
      laneMask = processor.getBaseLaneMask(lane);
    else if (!compoundLayer && accentLayer)
      laneMask = processor.getBaseLaneAccentMask(lane) & processor.getBaseLaneMask(lane);
    else if (compoundLayer && !accentLayer)
      laneMask = processor.getCompoundLaneMask(lane);
    else
      laneMask = processor.getCompoundLaneAccentMask(lane) & processor.getCompoundLaneMask(lane);

    values.add(static_cast<int64_t>(laneMask & activeMask));
  }

  return juce::var(std::move(values));
}

int readIntProperty(const juce::var& object, const char* propertyName, int fallback)
{
  if (!object.hasProperty(propertyName))
    return fallback;

  return static_cast<int>(object.getProperty(propertyName, fallback));
}

double readDoubleProperty(const juce::var& object, const char* propertyName, double fallback)
{
  if (!object.hasProperty(propertyName))
    return fallback;

  return static_cast<double>(object.getProperty(propertyName, fallback));
}

juce::String readStringProperty(const juce::var& object, const char* propertyName, juce::String fallback = {})
{
  if (!object.hasProperty(propertyName))
    return fallback;

  return object.getProperty(propertyName, fallback).toString();
}

juce::var readObjectProperty(const juce::var& object, const char* propertyName)
{
  return object.getProperty(propertyName, juce::var());
}

int normaliseStepCount(int rawStepCount)
{
  return rawStepCount >= 24 ? 24 : 16;
}

int stepCountToChoiceIndex(int stepCount)
{
  return normaliseStepCount(stepCount) == 24 ? 1 : 0;
}

uint32_t activeMaskForStepCount(int stepCount)
{
  return normaliseStepCount(stepCount) == 24 ? 0xffffffu : 0xffffu;
}

std::array<uint32_t, PolyPhaseBlenderAudioProcessor::kNumInstruments> readLaneMasks(const juce::var& value, int stepCount)
{
  std::array<uint32_t, PolyPhaseBlenderAudioProcessor::kNumInstruments> masks {};
  const uint32_t activeMask = activeMaskForStepCount(stepCount);

  if (const auto* array = value.getArray())
  {
    const int limit = juce::jmin(array->size(), PolyPhaseBlenderAudioProcessor::kNumInstruments);
    for (int lane = 0; lane < limit; ++lane)
    {
      const auto rawMask = static_cast<int64_t>((*array)[lane]);
      masks[static_cast<size_t>(lane)] = static_cast<uint32_t>(juce::jmax<int64_t>(0, rawMask)) & activeMask;
    }
  }

  return masks;
}

void setRangedParameterValue(juce::AudioProcessorValueTreeState& apvts, const juce::String& parameterId, float plainValue)
{
  if (auto* parameter = apvts.getParameter(parameterId))
  {
    const auto snapped = parameter->getNormalisableRange().snapToLegalValue(plainValue);
    const auto currentValue = parameter->convertFrom0to1(parameter->getValue());

    if (std::abs(currentValue - snapped) <= 1.0e-6f)
      return;

    parameter->beginChangeGesture();
    parameter->setValueNotifyingHost(parameter->convertTo0to1(snapped));
    parameter->endChangeGesture();
  }
}

void setPatternOnProcessor(PolyPhaseBlenderAudioProcessor& processor,
                           bool compoundLayer,
                           const std::array<uint32_t, PolyPhaseBlenderAudioProcessor::kNumInstruments>& laneMasks,
                           const std::array<uint32_t, PolyPhaseBlenderAudioProcessor::kNumInstruments>& accentMasks)
{
  for (int lane = 0; lane < PolyPhaseBlenderAudioProcessor::kNumInstruments; ++lane)
  {
    const auto laneIndex = static_cast<size_t>(lane);
    const auto laneMask = laneMasks[laneIndex];
    const auto accentMask = accentMasks[laneIndex] & laneMask;

    if (!compoundLayer)
    {
      processor.setBaseLaneMask(lane, laneMask);
      processor.setBaseLaneAccentMask(lane, accentMask);
    }
    else
    {
      processor.setCompoundLaneMask(lane, laneMask);
      processor.setCompoundLaneAccentMask(lane, accentMask);
    }
  }
}
} // namespace

juce::File PolyPhaseBlenderAudioProcessorEditor::resolveBundledUiEntry()
{
  const juce::String configuredPath(PPB_WEB_UI_ENTRY);
  if (configuredPath.isNotEmpty())
  {
    juce::File entry(configuredPath);
    if (entry.existsAsFile())
      return entry;
  }

  return {};
}

juce::String PolyPhaseBlenderAudioProcessorEditor::createFallbackHtml(const juce::String& attemptedPath)
{
  auto escapedPath = attemptedPath.replace("&", "&amp;").replace("<", "&lt;").replace(">", "&gt;");

  return "<!doctype html>"
         "<html><head><meta charset=\"utf-8\">"
         "<style>"
         "body{margin:0;padding:32px;background:#111;color:#f2f2f2;font:14px/1.5 -apple-system,BlinkMacSystemFont,"
         "\"Segoe UI\",sans-serif;}"
         "main{max-width:720px;margin:0 auto;}"
         "h1{font-size:20px;letter-spacing:.08em;text-transform:uppercase;margin:0 0 16px;}"
         "p{margin:0 0 12px;color:#c9c9c9;}"
         "code{display:block;padding:12px 14px;border:1px solid #2e2e2e;background:#171717;color:#fff;"
         "border-radius:8px;word-break:break-all;}"
         "</style></head><body><main>"
         "<h1>Poly-Phase Blender</h1>"
         "<p>This JUCE editor is configured to host the React WebUI.</p>"
         "<p>Build the frontend with <strong>npm run build</strong> in "
         "<strong>webpage/polyphase-blender</strong>, then reopen the plugin.</p>"
         "<code>" + escapedPath + "</code>"
         "</main></body></html>";
}

juce::WebBrowserComponent::Options PolyPhaseBlenderAudioProcessorEditor::createBrowserOptions()
{
  ppb::diag::log("createBrowserOptions begin | host=" + ppb::diag::currentHostDescription());

  auto options = juce::WebBrowserComponent::Options {}
                     .withKeepPageLoadedWhenBrowserIsHidden()
                     .withNativeIntegrationEnabled()
                     .withResourceProvider([this](const auto& requestedPath) -> std::optional<juce::WebBrowserComponent::Resource>
                                           {
                                             const auto resource = createResourceForRequest(uiEntry_, requestedPath);

                                             if (!resource.has_value() && requestedPath != "/favicon.ico")
                                             {
                                               juce::Logger::writeToLog("PPB WebUI missing resource: " + requestedPath
                                                                        + " (entry: " + uiEntry_.getFullPathName() + ")");
                                               ppb::diag::log("resource missing | path=" + requestedPath
                                                              + " | entry=" + uiEntry_.getFullPathName());
                                             }

                                             return resource;
                                           })
                     .withEventListener("ppb-ready", [this](juce::var payload) { handleFrontendReady(std::move(payload)); })
                     .withEventListener("ppb-set-state",
                                        [this](juce::var payload) { handleFrontendStatePatch(std::move(payload)); });

#if JUCE_MAC || JUCE_IOS
  options = options.withAppleWkWebViewOptions(
      juce::WebBrowserComponent::Options::AppleWkWebView {}.withAllowAccessToEnclosingDirectory(true));
#endif

  ppb::diag::log("createBrowserOptions end | supported="
                 + juce::String(juce::WebBrowserComponent::areOptionsSupported(options) ? "yes" : "no"));

  return options;
}

PolyPhaseBlenderAudioProcessorEditor::PolyPhaseBlenderAudioProcessorEditor(PolyPhaseBlenderAudioProcessor& p)
    : AudioProcessorEditor(&p)
    , processorRef_(p)
    , uiEntry_(resolveBundledUiEntry())
    , browser_(createBrowserOptions())
{
  ppb::diag::log("editor ctor begin | host=" + ppb::diag::currentHostDescription()
                 + " | uiEntry=" + uiEntry_.getFullPathName());
  addAndMakeVisible(browser_);

  buildInfoLabel_.setText(buildInfoText(), juce::dontSendNotification);
  buildInfoLabel_.setColour(juce::Label::textColourId, juce::Colours::lightgrey.withAlpha(0.8f));
  buildInfoLabel_.setJustificationType(juce::Justification::centredRight);
  buildInfoLabel_.setFont(juce::Font(juce::FontOptions(11.0f)));
  buildInfoLabel_.setInterceptsMouseClicks(false, false);
  addAndMakeVisible(buildInfoLabel_);

  if (uiEntry_.existsAsFile())
  {
    juce::Logger::writeToLog("PPB WebUI resource root: " + uiEntry_.getParentDirectory().getFullPathName());
    ppb::diag::log("editor goToURL resourceProviderRoot | root=" + uiEntry_.getParentDirectory().getFullPathName());
    browser_.goToURL(juce::WebBrowserComponent::getResourceProviderRoot());
  }
  else
  {
    juce::Logger::writeToLog("PPB WebUI entry missing: " + juce::String(PPB_WEB_UI_ENTRY));
    ppb::diag::log("editor fallback HTML | missingEntry=" + juce::String(PPB_WEB_UI_ENTRY));
    const auto html = createFallbackHtml(uiEntry_.getFullPathName().isNotEmpty() ? uiEntry_.getFullPathName()
                                                                                 : juce::String(PPB_WEB_UI_ENTRY));
    const auto dataUrl = "data:text/html;charset=utf-8," + juce::URL::addEscapeChars(html, true);
    browser_.goToURL(dataUrl);
  }

  startTimerHz(30);
  setSize(1360, 1024);
  ppb::diag::log("editor ctor end");
}

PolyPhaseBlenderAudioProcessorEditor::~PolyPhaseBlenderAudioProcessorEditor()
{
  stopTimer();
}

void PolyPhaseBlenderAudioProcessorEditor::paint(juce::Graphics& g)
{
  juce::ignoreUnused(processorRef_);
  g.fillAll(juce::Colour::fromRGB(12, 12, 12));

  auto footer = getLocalBounds().removeFromBottom(kFooterHeight);
  g.setColour(juce::Colour::fromRGB(20, 20, 20));
  g.fillRect(footer);
  g.setColour(juce::Colour::fromRGB(48, 48, 48));
  g.drawLine(static_cast<float>(footer.getX()),
             static_cast<float>(footer.getY()),
             static_cast<float>(footer.getRight()),
             static_cast<float>(footer.getY()),
             1.0f);
}

void PolyPhaseBlenderAudioProcessorEditor::resized()
{
  auto bounds = getLocalBounds();
  auto footer = bounds.removeFromBottom(kFooterHeight);
  browser_.setBounds(bounds);
  buildInfoLabel_.setBounds(footer.reduced(12, 0));
}

void PolyPhaseBlenderAudioProcessorEditor::timerCallback()
{
  if (!frontendReady_)
    return;

  pushStateToBrowser(false);

  const auto transport = createTransportSnapshot();
  const auto transportJson = toJson(transport);

  if (transportJson != lastTransportJson_)
  {
    lastTransportJson_ = transportJson;
    browser_.emitEventIfBrowserIsVisible("ppb-transport", transport);
  }
}

void PolyPhaseBlenderAudioProcessorEditor::handleFrontendReady(juce::var payload)
{
  juce::ignoreUnused(payload);
  ppb::diag::log("frontend ready");

  frontendReady_ = true;
  lastStateJson_.clear();
  lastTransportJson_.clear();
  pushStateToBrowser(true);

  const auto transport = createTransportSnapshot();
  lastTransportJson_ = toJson(transport);
  browser_.emitEventIfBrowserIsVisible("ppb-transport", transport);
}

void PolyPhaseBlenderAudioProcessorEditor::handleFrontendStatePatch(juce::var payload)
{
  ppb::diag::log("frontend state patch received");
  const auto params = readObjectProperty(payload, "params");
  const auto pattern = readObjectProperty(payload, "pattern");
  const auto basePattern = readObjectProperty(pattern, "base");
  const auto compoundPattern = readObjectProperty(pattern, "compound");

  const auto mode = readStringProperty(params, "mode", "phase").toLowerCase();
  const auto loopControl = readStringProperty(params, "loopControl", "independent").toLowerCase();

  const int baseStepCount = normaliseStepCount(readIntProperty(basePattern, "stepCount", 16));
  const int compoundStepCount = normaliseStepCount(readIntProperty(compoundPattern, "stepCount", 16));

  setRangedParameterValue(processorRef_.apvts, "mode", mode == "phase" ? 1.0f : 0.0f);
  setRangedParameterValue(processorRef_.apvts,
                          "ratioPreset",
                          static_cast<float>(juce::jlimit(0, 7, readIntProperty(params, "ratioPresetIndex", 0))));
  setRangedParameterValue(processorRef_.apvts,
                          "customRatioNumerator",
                          static_cast<float>(juce::jlimit(1, 16, readIntProperty(params, "customRatioNumerator", 1))));
  setRangedParameterValue(processorRef_.apvts,
                          "customRatioDenominator",
                          static_cast<float>(juce::jlimit(1, 16, readIntProperty(params, "customRatioDenominator", 1))));
  setRangedParameterValue(processorRef_.apvts, "loopControl", loopControl == "mutual-reset" ? 1.0f : 0.0f);
  setRangedParameterValue(processorRef_.apvts, "baseSteps", static_cast<float>(stepCountToChoiceIndex(baseStepCount)));
  setRangedParameterValue(processorRef_.apvts,
                          "compoundSteps",
                          static_cast<float>(stepCountToChoiceIndex(compoundStepCount)));
  setRangedParameterValue(processorRef_.apvts,
                          "crossfaderX",
                          static_cast<float>(juce::jlimit(0.0, 1.0, readDoubleProperty(params, "crossfaderX", 0.0))));
  setRangedParameterValue(processorRef_.apvts,
                          "density",
                          static_cast<float>(juce::jlimit(0.0, 1.0, readDoubleProperty(params, "density", 1.0))));
  setRangedParameterValue(processorRef_.apvts,
                          "outputNote",
                          static_cast<float>(juce::jlimit(0, 127, readIntProperty(params, "kitRootNote", 36))));
  setRangedParameterValue(processorRef_.apvts,
                          "outputVelocity",
                          static_cast<float>(juce::jlimit(1, 127, readIntProperty(params, "outputVelocity", 100))));
  setRangedParameterValue(processorRef_.apvts,
                          "gate",
                          static_cast<float>(juce::jlimit(0.05, 1.0, readDoubleProperty(params, "gate", 0.5))));
  setRangedParameterValue(processorRef_.apvts,
                          "seed",
                          static_cast<float>(juce::jlimit(0, std::numeric_limits<int>::max(), readIntProperty(params, "seed", 0))));

  const auto baseGroove = readObjectProperty(params, "baseGroove");
  const auto compoundGroove = readObjectProperty(params, "compoundGroove");

  setRangedParameterValue(processorRef_.apvts,
                          "baseSwing",
                          static_cast<float>(juce::jlimit(0.0, 1.0, readDoubleProperty(baseGroove, "swing", 0.0))));
  setRangedParameterValue(processorRef_.apvts,
                          "baseLaybackMs",
                          static_cast<float>(juce::jlimit(0.0, 60.0, readDoubleProperty(baseGroove, "laybackMs", 0.0))));
  setRangedParameterValue(processorRef_.apvts,
                          "baseHumanizeMs",
                          static_cast<float>(juce::jlimit(0.0, 40.0, readDoubleProperty(baseGroove, "humanizeMs", 0.0))));
  setRangedParameterValue(processorRef_.apvts,
                          "baseAccent",
                          static_cast<float>(juce::jlimit(0.0, 1.0, readDoubleProperty(baseGroove, "accent", 0.5))));

  setRangedParameterValue(processorRef_.apvts,
                          "compoundSwing",
                          static_cast<float>(juce::jlimit(0.0, 1.0, readDoubleProperty(compoundGroove, "swing", 0.0))));
  setRangedParameterValue(processorRef_.apvts,
                          "compoundLaybackMs",
                          static_cast<float>(juce::jlimit(0.0, 60.0, readDoubleProperty(compoundGroove, "laybackMs", 0.0))));
  setRangedParameterValue(processorRef_.apvts,
                          "compoundHumanizeMs",
                          static_cast<float>(juce::jlimit(0.0, 40.0, readDoubleProperty(compoundGroove, "humanizeMs", 0.0))));
  setRangedParameterValue(processorRef_.apvts,
                          "compoundAccent",
                          static_cast<float>(juce::jlimit(0.0, 1.0, readDoubleProperty(compoundGroove, "accent", 0.5))));

  const auto baseLaneMasks = readLaneMasks(readObjectProperty(basePattern, "laneMasks"), baseStepCount);
  const auto baseAccentMasks = readLaneMasks(readObjectProperty(basePattern, "accentMasks"), baseStepCount);
  const auto compoundLaneMasks = readLaneMasks(readObjectProperty(compoundPattern, "laneMasks"), compoundStepCount);
  const auto compoundAccentMasks = readLaneMasks(readObjectProperty(compoundPattern, "accentMasks"), compoundStepCount);

  setPatternOnProcessor(processorRef_, false, baseLaneMasks, baseAccentMasks);
  setPatternOnProcessor(processorRef_, true, compoundLaneMasks, compoundAccentMasks);

  lastStateJson_.clear();
  pushStateToBrowser(true);
}

void PolyPhaseBlenderAudioProcessorEditor::pushStateToBrowser(bool force)
{
  if (!frontendReady_)
    return;

  const auto state = createStateSnapshot();
  const auto stateJson = toJson(state);

  if (!force && stateJson == lastStateJson_)
    return;

  lastStateJson_ = stateJson;
  browser_.emitEventIfBrowserIsVisible("ppb-state", state);
}

juce::var PolyPhaseBlenderAudioProcessorEditor::createStateSnapshot() const
{
  const int baseStepCount = (readChoiceParameter(processorRef_.apvts, "baseSteps") == 1) ? 24 : 16;
  const int compoundStepCount = (readChoiceParameter(processorRef_.apvts, "compoundSteps") == 1) ? 24 : 16;

  auto params = makeObject();
  setProperty(params, "mode", readChoiceParameter(processorRef_.apvts, "mode") == 1 ? juce::var("phase") : juce::var("sync"));
  setProperty(params, "ratioPresetIndex", readChoiceParameter(processorRef_.apvts, "ratioPreset"));
  setProperty(params, "customRatioNumerator", readIntParameter(processorRef_.apvts, "customRatioNumerator", 1));
  setProperty(params, "customRatioDenominator", readIntParameter(processorRef_.apvts, "customRatioDenominator", 1));
  setProperty(params,
              "loopControl",
              readChoiceParameter(processorRef_.apvts, "loopControl") == 1 ? juce::var("mutual-reset")
                                                                          : juce::var("independent"));
  setProperty(params, "crossfaderX", readFloatParameter(processorRef_.apvts, "crossfaderX", 0.0));
  setProperty(params, "density", readFloatParameter(processorRef_.apvts, "density", 1.0));
  setProperty(params, "kitRootNote", readIntParameter(processorRef_.apvts, "outputNote", 36));
  setProperty(params, "outputVelocity", readIntParameter(processorRef_.apvts, "outputVelocity", 100));
  setProperty(params, "gate", readFloatParameter(processorRef_.apvts, "gate", 0.5));
  setProperty(params, "seed", readIntParameter(processorRef_.apvts, "seed", 0));

  const auto transport = processorRef_.getUiTransportSnapshot();
  setProperty(params, "bpm", transport.bpm);

  auto baseGroove = makeObject();
  setProperty(baseGroove, "swing", readFloatParameter(processorRef_.apvts, "baseSwing", 0.0));
  setProperty(baseGroove, "laybackMs", readFloatParameter(processorRef_.apvts, "baseLaybackMs", 0.0));
  setProperty(baseGroove, "humanizeMs", readFloatParameter(processorRef_.apvts, "baseHumanizeMs", 0.0));
  setProperty(baseGroove, "accent", readFloatParameter(processorRef_.apvts, "baseAccent", 0.5));
  setProperty(params, "baseGroove", baseGroove);

  auto compoundGroove = makeObject();
  setProperty(compoundGroove, "swing", readFloatParameter(processorRef_.apvts, "compoundSwing", 0.0));
  setProperty(compoundGroove, "laybackMs", readFloatParameter(processorRef_.apvts, "compoundLaybackMs", 0.0));
  setProperty(compoundGroove, "humanizeMs", readFloatParameter(processorRef_.apvts, "compoundHumanizeMs", 0.0));
  setProperty(compoundGroove, "accent", readFloatParameter(processorRef_.apvts, "compoundAccent", 0.5));
  setProperty(params, "compoundGroove", compoundGroove);

  auto basePattern = makeObject();
  setProperty(basePattern, "stepCount", baseStepCount);
  setProperty(basePattern, "laneMasks", makeLaneMaskArray(processorRef_, baseStepCount, false, false));
  setProperty(basePattern, "accentMasks", makeLaneMaskArray(processorRef_, baseStepCount, false, true));

  auto compoundPattern = makeObject();
  setProperty(compoundPattern, "stepCount", compoundStepCount);
  setProperty(compoundPattern, "laneMasks", makeLaneMaskArray(processorRef_, compoundStepCount, true, false));
  setProperty(compoundPattern, "accentMasks", makeLaneMaskArray(processorRef_, compoundStepCount, true, true));

  auto pattern = makeObject();
  setProperty(pattern, "base", basePattern);
  setProperty(pattern, "compound", compoundPattern);

  auto host = makeObject();
  setProperty(host, "runtime", "juce");
  setProperty(host, "midiManagedByHost", true);
  setProperty(host, "transportManagedByHost", true);

  auto state = makeObject();
  setProperty(state, "params", params);
  setProperty(state, "pattern", pattern);
  setProperty(state, "host", host);
  return state;
}

juce::var PolyPhaseBlenderAudioProcessorEditor::createTransportSnapshot() const
{
  const auto transport = processorRef_.getUiTransportSnapshot();

  auto snapshot = makeObject();
  setProperty(snapshot, "isPlaying", transport.isPlaying);
  setProperty(snapshot, "bpm", transport.bpm);
  setProperty(snapshot, "ppqPosition", transport.ppqPosition);
  setProperty(snapshot, "ppqOrigin", transport.ppqOrigin);
  setProperty(snapshot, "timeSigNumerator", transport.timeSigNumerator);
  setProperty(snapshot, "timeSigDenominator", transport.timeSigDenominator);
  setProperty(snapshot, "baseStepIndex", transport.baseStepIndex);
  setProperty(snapshot, "compoundStepIndex", transport.compoundStepIndex);
  setProperty(snapshot, "isInternalClock", transport.isInternalClock);
  return snapshot;
}
