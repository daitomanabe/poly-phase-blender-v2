#include "EditTabComponent.h"

#include "UiLookAndFeel.h"

#include <algorithm>
#include <cmath>
#include <initializer_list>
#include <limits>

namespace
{
constexpr const char* kPresetExtension = ".ppbpattern";
constexpr const char* kPresetRootTag = "PPB_PATTERN_PRESET";
constexpr int kPresetFormatVersion = 4;
constexpr const char* kMidiExtension = ".mid";

constexpr std::array<int, 8> kInstrumentNoteOffsets = {0, 2, 6, 10, 5, 9, 3, 1}; // BD, SD, CH, OH, LT, MT, CP, RS
constexpr int kBD = 0;
constexpr int kSD = 1;
constexpr int kCH = 2;
constexpr int kOH = 3;
constexpr int kLT = 4;
constexpr int kMT = 5;
constexpr int kCP = 6;
constexpr int kRS = 7;

int noteForLane(int kitRootNote, int lane) noexcept
{
  const int clampedLane = juce::jlimit(0, 7, lane);
  const int note = kitRootNote + kInstrumentNoteOffsets[static_cast<size_t>(clampedLane)];
  return juce::jlimit(0, 127, note);
}

int laneForNote(int kitRootNote, int noteNumber) noexcept
{
  for (int lane = 0; lane < PolyPhaseBlenderAudioProcessor::kNumInstruments; ++lane)
  {
    if (noteNumber == noteForLane(kitRootNote, lane))
      return lane;
  }
  return -1;
}

int stepsFromChoiceIndex(int index)
{
  return (index == 1) ? 24 : 16;
}

int choiceIndexFromSteps(int steps) noexcept
{
  return (steps == 24) ? 1 : 0;
}

juce::File defaultPresetDirectory()
{
  auto dir = juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
                 .getChildFile("Poly-Phase Blender")
                 .getChildFile("Presets");
  dir.createDirectory();
  return dir;
}

using PresetLaneMasks = std::array<uint32_t, PolyPhaseBlenderAudioProcessor::kNumInstruments>;

uint32_t maskFromOneBasedSteps(std::initializer_list<int> steps, int stepCount) noexcept
{
  uint32_t mask = 0;
  for (const int step : steps)
  {
    if (step < 1 || step > stepCount)
      continue;
    mask |= (1u << static_cast<uint32_t>(step - 1));
  }
  return mask;
}

juce::ValueTree makePresetTree(const juce::String& presetName,
                              int baseSteps,
                              int compoundSteps,
                              const PresetLaneMasks& baseLaneMasks,
                              const PresetLaneMasks& baseAccentMasks,
                              const PresetLaneMasks& compoundLaneMasks,
                              const PresetLaneMasks& compoundAccentMasks,
                              float baseSwing,
                              float baseLaybackMs,
                              float baseAccent,
                              float compoundSwing,
                              float compoundLaybackMs,
                              float compoundAccent,
                              float baseHumanizeMs,
                              float compoundHumanizeMs)
{
  juce::ValueTree preset(kPresetRootTag);
  preset.setProperty("formatVersion", kPresetFormatVersion, nullptr);
  preset.setProperty("name", presetName, nullptr);
  preset.setProperty("savedAt", juce::Time::getCurrentTime().toISO8601(true), nullptr);
  preset.setProperty("baseSteps", baseSteps, nullptr);
  preset.setProperty("compoundSteps", compoundSteps, nullptr);
  preset.setProperty("baseSwing", static_cast<double>(baseSwing), nullptr);
  preset.setProperty("baseLaybackMs", static_cast<double>(baseLaybackMs), nullptr);
  preset.setProperty("baseAccent", static_cast<double>(baseAccent), nullptr);
  preset.setProperty("compoundSwing", static_cast<double>(compoundSwing), nullptr);
  preset.setProperty("compoundLaybackMs", static_cast<double>(compoundLaybackMs), nullptr);
  preset.setProperty("compoundAccent", static_cast<double>(compoundAccent), nullptr);
  preset.setProperty("baseHumanizeMs", static_cast<double>(baseHumanizeMs), nullptr);
  preset.setProperty("compoundHumanizeMs", static_cast<double>(compoundHumanizeMs), nullptr);

  const auto baseActive = DrumStepSequencerComponent::maskForSteps(baseSteps);
  const auto compoundActive = DrumStepSequencerComponent::maskForSteps(compoundSteps);

  for (int lane = 0; lane < PolyPhaseBlenderAudioProcessor::kNumInstruments; ++lane)
  {
    const auto laneIndex = static_cast<size_t>(lane);
    preset.setProperty(juce::Identifier(juce::String("baseLane") + juce::String(lane)),
                       static_cast<int>(baseLaneMasks[laneIndex] & baseActive),
                       nullptr);
    preset.setProperty(juce::Identifier(juce::String("baseAccentLane") + juce::String(lane)),
                       static_cast<int>((baseAccentMasks[laneIndex] & baseLaneMasks[laneIndex]) & baseActive),
                       nullptr);
    preset.setProperty(juce::Identifier(juce::String("compoundLane") + juce::String(lane)),
                       static_cast<int>(compoundLaneMasks[laneIndex] & compoundActive),
                       nullptr);
    preset.setProperty(juce::Identifier(juce::String("compoundAccentLane") + juce::String(lane)),
                       static_cast<int>((compoundAccentMasks[laneIndex] & compoundLaneMasks[laneIndex]) & compoundActive),
                       nullptr);
  }

  return preset;
}

bool writePresetTreeToFile(const juce::ValueTree& preset, const juce::File& file, juce::String* errorOut)
{
  const auto xml = preset.createXml();
  if (xml == nullptr)
  {
    if (errorOut != nullptr)
      *errorOut = "Internal error while generating preset XML.";
    return false;
  }

  juce::TemporaryFile tmp(file);
  auto stream = tmp.getFile().createOutputStream();
  if (stream == nullptr || !stream->openedOk())
  {
    if (errorOut != nullptr)
      *errorOut = "Could not write preset file.";
    return false;
  }

  xml->writeTo(*stream);
  stream->flush();

  if (!tmp.overwriteTargetFileWithTemporary())
  {
    if (errorOut != nullptr)
      *errorOut = "Could not finalize preset file.";
    return false;
  }

  return true;
}

bool tryParsePresetFormatVersion(const juce::var& value, int& versionOut) noexcept
{
  const auto text = value.toString().trim();
  if (text.isEmpty() || !text.containsOnly("0123456789"))
    return false;

  versionOut = text.getIntValue();
  return versionOut > 0;
}

juce::String validatePresetTree(const juce::ValueTree& preset)
{
  if (!preset.isValid() || !preset.hasType(kPresetRootTag))
    return "Unsupported preset format.";

  if (!preset.hasProperty("formatVersion"))
    return "Preset format version is missing.";

  int formatVersion = 0;
  if (!tryParsePresetFormatVersion(preset.getProperty("formatVersion"), formatVersion))
    return "Preset format version is invalid.";

  if (formatVersion != kPresetFormatVersion)
  {
    const auto supportedVersion = juce::String(kPresetFormatVersion);
    if (formatVersion > kPresetFormatVersion)
      return "This preset uses format v" + juce::String(formatVersion) + ". This build supports v" + supportedVersion + ".";

    return "Unsupported preset format version v" + juce::String(formatVersion) + ". This build supports v" + supportedVersion
           + " only.";
  }

  return {};
}

constexpr std::array<const char*, 10> kGeneratorGenreLabels = {
    "A - Techno (4x4)",
    "B - Juke / Footwork (Triplets)",
    "C - UK Garage",
    "D - Reggaeton (Dembow)",
    "E - Trap",
    "F - Breakbeat",
    "G - Afrobeat",
    "Drum & Bass",
    "Dubstep",
    "Hip Hop",
};

struct GeneratedPattern
{
  PresetLaneMasks masks{};
  PresetLaneMasks accentMasks{};
};

uint32_t bitAtStep(int step) noexcept
{
  return 1u << static_cast<uint32_t>(juce::jlimit(0, 31, step));
}

bool chance(juce::Random& rng, float probability) noexcept
{
  return rng.nextFloat() < juce::jlimit(0.0f, 1.0f, probability);
}

int popcount32(uint32_t v) noexcept
{
  return __builtin_popcount(v);
}

PresetLaneMasks remapMasksToSteps(const PresetLaneMasks& in, int fromSteps, int toSteps) noexcept
{
  PresetLaneMasks out{};

  const int srcSteps = (fromSteps <= 16) ? 16 : 24;
  const int dstSteps = (toSteps <= 16) ? 16 : 24;
  if (srcSteps == dstSteps)
    return in;

  const auto srcMask = DrumStepSequencerComponent::maskForSteps(srcSteps);
  const auto dstMask = DrumStepSequencerComponent::maskForSteps(dstSteps);

  for (int lane = 0; lane < PolyPhaseBlenderAudioProcessor::kNumInstruments; ++lane)
  {
    uint32_t m = in[static_cast<size_t>(lane)] & srcMask;
    uint32_t mapped = 0u;
    for (int step = 0; step < srcSteps; ++step)
    {
      const uint32_t bit = 1u << static_cast<uint32_t>(step);
      if ((m & bit) == 0u)
        continue;

      int newStep = (step * dstSteps + (srcSteps / 2)) / srcSteps;
      newStep = juce::jlimit(0, dstSteps - 1, newStep);
      mapped |= (1u << static_cast<uint32_t>(newStep));
    }
    out[static_cast<size_t>(lane)] = mapped & dstMask;
  }

  return out;
}

PresetLaneMasks seedMasksForGenre(int genreId, int steps)
{
  const int stepCount = (steps <= 16) ? 16 : 24;

  PresetLaneMasks seed16{};
  PresetLaneMasks seed24{};
  bool has24 = false;

  switch (genreId)
  {
  case 1: // Techno
    seed16[static_cast<size_t>(kBD)] = maskFromOneBasedSteps({1, 5, 9, 13}, 16);
    seed16[static_cast<size_t>(kCP)] = maskFromOneBasedSteps({5, 13}, 16);
    seed16[static_cast<size_t>(kCH)] = maskFromOneBasedSteps({1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16}, 16);
    seed16[static_cast<size_t>(kOH)] = maskFromOneBasedSteps({7, 15}, 16);
    break;

  case 2: // Footwork
    seed16[static_cast<size_t>(kBD)] = maskFromOneBasedSteps({1, 7, 11, 15}, 16);
    seed16[static_cast<size_t>(kSD)] = maskFromOneBasedSteps({9}, 16);
    seed16[static_cast<size_t>(kCP)] = maskFromOneBasedSteps({9}, 16);
    seed16[static_cast<size_t>(kCH)] = maskFromOneBasedSteps({1, 3, 5, 7, 9, 11, 13, 15}, 16);
    seed16[static_cast<size_t>(kRS)] = maskFromOneBasedSteps({16}, 16);

    has24 = true;
    seed24[static_cast<size_t>(kBD)] = maskFromOneBasedSteps({1, 9, 17, 21}, 24);
    seed24[static_cast<size_t>(kSD)] = maskFromOneBasedSteps({13, 22}, 24);
    seed24[static_cast<size_t>(kCP)] = maskFromOneBasedSteps({13}, 24);
    seed24[static_cast<size_t>(kCH)] = maskFromOneBasedSteps({1, 3, 5, 7, 9, 11, 13, 15, 17, 19, 21, 23}, 24);
    seed24[static_cast<size_t>(kOH)] = maskFromOneBasedSteps({16, 22}, 24);
    seed24[static_cast<size_t>(kRS)] = maskFromOneBasedSteps({6, 12, 18, 24}, 24);
    break;

  case 3: // UKG
    seed16[static_cast<size_t>(kBD)] = maskFromOneBasedSteps({1, 7, 11, 15}, 16);
    seed16[static_cast<size_t>(kSD)] = maskFromOneBasedSteps({5, 13}, 16);
    seed16[static_cast<size_t>(kCP)] = maskFromOneBasedSteps({13}, 16);
    seed16[static_cast<size_t>(kCH)] = maskFromOneBasedSteps({1, 3, 6, 7, 9, 11, 14, 15}, 16);
    seed16[static_cast<size_t>(kOH)] = maskFromOneBasedSteps({4, 8, 12, 16}, 16);
    seed16[static_cast<size_t>(kRS)] = maskFromOneBasedSteps({2, 10}, 16);

    has24 = true;
    seed24[static_cast<size_t>(kCH)] = maskFromOneBasedSteps({1, 3, 4, 7, 9, 10, 13, 15, 16, 19, 21, 22}, 24);
    seed24[static_cast<size_t>(kOH)] = maskFromOneBasedSteps({16, 22}, 24);
    seed24[static_cast<size_t>(kCP)] = maskFromOneBasedSteps({22}, 24);
    seed24[static_cast<size_t>(kRS)] = maskFromOneBasedSteps({12, 24}, 24);
    break;

  case 4: // Dembow
    seed16[static_cast<size_t>(kBD)] = maskFromOneBasedSteps({1, 11}, 16);
    seed16[static_cast<size_t>(kSD)] = maskFromOneBasedSteps({5, 9, 13}, 16);
    seed16[static_cast<size_t>(kCP)] = maskFromOneBasedSteps({13}, 16);
    seed16[static_cast<size_t>(kCH)] = maskFromOneBasedSteps({1, 3, 5, 7, 9, 11, 13, 15}, 16);
    seed16[static_cast<size_t>(kOH)] = maskFromOneBasedSteps({7, 15}, 16);
    seed16[static_cast<size_t>(kRS)] = maskFromOneBasedSteps({16}, 16);
    break;

  case 5: // Trap
    seed16[static_cast<size_t>(kBD)] = maskFromOneBasedSteps({1, 9, 11, 15}, 16);
    seed16[static_cast<size_t>(kSD)] = maskFromOneBasedSteps({5, 13}, 16);
    seed16[static_cast<size_t>(kCP)] = maskFromOneBasedSteps({13}, 16);
    seed16[static_cast<size_t>(kCH)] = maskFromOneBasedSteps({1, 3, 5, 7, 9, 11, 13, 15}, 16);
    seed16[static_cast<size_t>(kOH)] = maskFromOneBasedSteps({15}, 16);
    seed16[static_cast<size_t>(kRS)] = maskFromOneBasedSteps({16}, 16);

    has24 = true;
    seed24[static_cast<size_t>(kBD)] = maskFromOneBasedSteps({1, 13, 19, 23}, 24);
    seed24[static_cast<size_t>(kSD)] = maskFromOneBasedSteps({13}, 24);
    seed24[static_cast<size_t>(kCP)] = maskFromOneBasedSteps({13}, 24);
    seed24[static_cast<size_t>(kCH)] =
        maskFromOneBasedSteps({1, 3, 5, 7, 9, 11, 13, 15, 17, 19, 20, 21, 22, 23, 24}, 24);
    seed24[static_cast<size_t>(kOH)] = maskFromOneBasedSteps({22}, 24);
    seed24[static_cast<size_t>(kRS)] = maskFromOneBasedSteps({24}, 24);
    break;

  case 6: // Breakbeat
    seed16[static_cast<size_t>(kBD)] = maskFromOneBasedSteps({1, 7, 11, 14}, 16);
    seed16[static_cast<size_t>(kSD)] = maskFromOneBasedSteps({5, 13}, 16);
    seed16[static_cast<size_t>(kCH)] = maskFromOneBasedSteps({1, 3, 5, 7, 9, 11, 13, 15}, 16);
    seed16[static_cast<size_t>(kOH)] = maskFromOneBasedSteps({4, 8, 12, 16}, 16);
    seed16[static_cast<size_t>(kMT)] = maskFromOneBasedSteps({6, 15}, 16);
    seed16[static_cast<size_t>(kLT)] = maskFromOneBasedSteps({12}, 16);
    seed16[static_cast<size_t>(kRS)] = maskFromOneBasedSteps({2, 10, 16}, 16);

    has24 = true;
    seed24[static_cast<size_t>(kBD)] = maskFromOneBasedSteps({1, 9, 15, 17, 23}, 24);
    seed24[static_cast<size_t>(kSD)] = maskFromOneBasedSteps({13, 21}, 24);
    seed24[static_cast<size_t>(kCH)] = maskFromOneBasedSteps({1, 2, 4, 7, 8, 10, 13, 14, 16, 19, 20, 22}, 24);
    seed24[static_cast<size_t>(kOH)] = maskFromOneBasedSteps({16, 22}, 24);
    seed24[static_cast<size_t>(kRS)] = maskFromOneBasedSteps({6, 12, 18, 24}, 24);
    break;

  case 7: // Afrobeat
    seed16[static_cast<size_t>(kBD)] = maskFromOneBasedSteps({1, 9, 11, 15}, 16);
    seed16[static_cast<size_t>(kSD)] = maskFromOneBasedSteps({5, 13}, 16);
    seed16[static_cast<size_t>(kCP)] = maskFromOneBasedSteps({1, 4, 7, 11, 13}, 16);
    seed16[static_cast<size_t>(kCH)] = maskFromOneBasedSteps({1, 3, 5, 7, 9, 11, 13, 15}, 16);
    seed16[static_cast<size_t>(kOH)] = maskFromOneBasedSteps({7, 15}, 16);
    seed16[static_cast<size_t>(kMT)] = maskFromOneBasedSteps({10}, 16);
    seed16[static_cast<size_t>(kLT)] = maskFromOneBasedSteps({12}, 16);
    seed16[static_cast<size_t>(kRS)] = maskFromOneBasedSteps({6, 14}, 16);

    has24 = true;
    seed24[static_cast<size_t>(kBD)] = maskFromOneBasedSteps({1, 15, 21}, 24);
    seed24[static_cast<size_t>(kSD)] = maskFromOneBasedSteps({13, 22}, 24);
    seed24[static_cast<size_t>(kCP)] = maskFromOneBasedSteps({1, 7, 13, 19, 22}, 24);
    seed24[static_cast<size_t>(kCH)] = maskFromOneBasedSteps({1, 3, 5, 7, 9, 11, 13, 15, 17, 19, 21, 23}, 24);
    seed24[static_cast<size_t>(kOH)] = maskFromOneBasedSteps({4, 10, 16, 22}, 24);
    seed24[static_cast<size_t>(kRS)] = maskFromOneBasedSteps({6, 12, 18, 24}, 24);
    break;

  case 8: // Drum & Bass
    seed16[static_cast<size_t>(kBD)] = maskFromOneBasedSteps({1, 11, 15}, 16);
    seed16[static_cast<size_t>(kSD)] = maskFromOneBasedSteps({5, 13}, 16);
    seed16[static_cast<size_t>(kCH)] = maskFromOneBasedSteps({1, 3, 5, 7, 9, 11, 13, 15}, 16);
    seed16[static_cast<size_t>(kOH)] = maskFromOneBasedSteps({7, 15}, 16);
    seed16[static_cast<size_t>(kRS)] = maskFromOneBasedSteps({4, 12}, 16);

    has24 = true;
    seed24[static_cast<size_t>(kCH)] = maskFromOneBasedSteps({1, 3, 5, 7, 9, 11, 13, 15, 17, 19, 21, 23}, 24);
    seed24[static_cast<size_t>(kOH)] = maskFromOneBasedSteps({4, 10, 16, 22}, 24);
    seed24[static_cast<size_t>(kRS)] = maskFromOneBasedSteps({6, 12, 18, 24}, 24);
    break;

  case 9: // Dubstep
    seed16[static_cast<size_t>(kBD)] = maskFromOneBasedSteps({1, 11}, 16);
    seed16[static_cast<size_t>(kSD)] = maskFromOneBasedSteps({9}, 16);
    seed16[static_cast<size_t>(kCP)] = maskFromOneBasedSteps({9}, 16);
    seed16[static_cast<size_t>(kCH)] = maskFromOneBasedSteps({1, 3, 5, 7, 9, 11, 13, 15}, 16);
    seed16[static_cast<size_t>(kOH)] = maskFromOneBasedSteps({15}, 16);
    seed16[static_cast<size_t>(kRS)] = maskFromOneBasedSteps({16}, 16);

    has24 = true;
    seed24[static_cast<size_t>(kCH)] = maskFromOneBasedSteps({1, 4, 7, 10, 13, 16, 19, 22}, 24);
    seed24[static_cast<size_t>(kOH)] = maskFromOneBasedSteps({10, 22}, 24);
    seed24[static_cast<size_t>(kRS)] = maskFromOneBasedSteps({23}, 24);
    break;

  case 10: // Hip Hop
    seed16[static_cast<size_t>(kBD)] = maskFromOneBasedSteps({1, 7, 11, 16}, 16);
    seed16[static_cast<size_t>(kSD)] = maskFromOneBasedSteps({5, 13}, 16);
    seed16[static_cast<size_t>(kCP)] = maskFromOneBasedSteps({13}, 16);
    seed16[static_cast<size_t>(kCH)] = maskFromOneBasedSteps({1, 3, 5, 7, 9, 11, 13, 15}, 16);
    seed16[static_cast<size_t>(kOH)] = maskFromOneBasedSteps({15}, 16);
    seed16[static_cast<size_t>(kRS)] = maskFromOneBasedSteps({4, 12}, 16);

    has24 = true;
    seed24[static_cast<size_t>(kCH)] = maskFromOneBasedSteps({1, 4, 7, 10, 13, 16, 19, 21, 22, 23, 24}, 24);
    seed24[static_cast<size_t>(kOH)] = maskFromOneBasedSteps({16, 22}, 24);
    break;

  default:
    return seedMasksForGenre(1, stepCount);
  }

  if (stepCount == 16)
    return seed16;

  if (!has24)
    return remapMasksToSteps(seed16, 16, 24);

  auto mapped = remapMasksToSteps(seed16, 16, 24);
  for (int lane = 0; lane < PolyPhaseBlenderAudioProcessor::kNumInstruments; ++lane)
  {
    if (seed24[static_cast<size_t>(lane)] == 0u)
      seed24[static_cast<size_t>(lane)] = mapped[static_cast<size_t>(lane)];
  }

  return seed24;
}

GeneratedPattern generatePatternForGenre(int genreId, int steps, juce::Random& rng)
{
  const int stepCount = (steps <= 16) ? 16 : 24;
  const int spb = stepCount / 4;
  const auto active = DrumStepSequencerComponent::maskForSteps(stepCount);

  GeneratedPattern out;
  const bool isTripletGrid = (spb == 6);
  const bool useHalftimeBackbeat = (genreId == 5 || genreId == 9);
  const bool allowGhostSnares = chance(rng, 0.50f);
  const bool allowHatRolls = chance(rng, 0.45f);
  const bool allowFills = chance(rng, 0.40f);

  const float grooveDensity = 0.85f + (rng.nextFloat() * 0.30f);   // 0.85..1.15
  const float hatDensity = 0.80f + (rng.nextFloat() * 0.60f);      // 0.80..1.40
  const float percDensity = 0.80f + (rng.nextFloat() * 0.40f);     // 0.80..1.20

  const auto beatStartStep = [&](int beat) -> int { return beat * spb; };
  const auto isBeatStart = [&](int sub) -> bool { return sub == 0; };
  const auto isOffbeat = [&](int sub) -> bool { return sub == (spb / 2); };
  const auto isTripletPulse = [&](int sub) -> bool {
    if (isTripletGrid)
      return (sub % 2) == 0; // 0,2,4
    return isBeatStart(sub) || isOffbeat(sub);
  };

  // --- Kick (BD) ---
  uint32_t bd = 0u;
  for (int step = 0; step < stepCount; ++step)
  {
    const int beat = step / spb;
    const int sub = step % spb;
    const uint32_t bit = 1u << static_cast<uint32_t>(step);

    float p = 0.0f;
    switch (genreId)
    {
    case 1: // Techno (4x4)
      p = isBeatStart(sub) ? 1.0f : (isOffbeat(sub) ? 0.06f : 0.02f);
      break;
    case 2: // Juke / Footwork
      if (step == 0)
        p = 1.0f;
      else if (isTripletGrid)
        p = isBeatStart(sub) ? 0.55f : ((sub == 2 || sub == 4) ? 0.32f : 0.08f);
      else
        p = isBeatStart(sub) ? 0.45f : ((sub == 1 || sub == 3) ? 0.25f : 0.10f);
      if (beat == 3 && sub == spb - 1)
        p = std::max(p, 0.25f);
      break;
    case 3: // UK Garage
      if (step == 0)
        p = 1.0f;
      else if (beat == 1 && sub == spb - 1)
        p = 0.55f;
      else if (beat == 2 && isBeatStart(sub))
        p = 0.55f;
      else if (beat == 2 && isOffbeat(sub))
        p = 0.25f;
      else if (beat == 0 && isOffbeat(sub))
        p = 0.35f;
      else
        p = isOffbeat(sub) ? 0.18f : 0.04f;
      break;
    case 4: // Reggaeton (Dembow)
      if (step == 0)
        p = 1.0f;
      else if (beat == 2 && isOffbeat(sub))
        p = 0.90f;
      else if (beat == 1 && isOffbeat(sub))
        p = 0.25f;
      else if (beat == 3 && sub == spb - 1)
        p = 0.18f;
      else
        p = 0.05f;
      break;
    case 5: // Trap
      if (step == 0)
        p = 1.0f;
      else if (isBeatStart(sub))
        p = (beat == 2) ? 0.35f : ((beat == 3) ? 0.22f : 0.10f);
      else if (isOffbeat(sub))
        p = 0.20f;
      else if (sub == spb - 1)
        p = 0.28f;
      else if (isTripletGrid && (sub == 2 || sub == 4))
        p = 0.18f;
      else
        p = 0.06f;
      break;
    case 6: // Breakbeat
      if (step == 0)
        p = 1.0f;
      else if (beat == 0 && sub == spb - 1)
        p = 0.35f;
      else if (beat == 1 && isOffbeat(sub))
        p = 0.45f;
      else if (beat == 2 && isBeatStart(sub))
        p = 0.55f;
      else if (beat == 2 && sub == spb - 1)
        p = 0.30f;
      else
        p = isOffbeat(sub) ? 0.18f : 0.06f;
      break;
    case 7: // Afrobeat
      if (step == 0)
        p = 1.0f;
      else if (isBeatStart(sub))
        p = 0.18f;
      else if (isOffbeat(sub))
        p = 0.35f;
      else if (isTripletGrid && sub == 2)
        p = 0.25f;
      else if (!isTripletGrid && sub == 1)
        p = 0.22f;
      else
        p = 0.08f;
      if (beat == 3 && sub == spb - 1)
        p = std::max(p, 0.25f);
      break;
    case 8: // Drum & Bass
      if (step == 0)
        p = 1.0f;
      else if (isBeatStart(sub))
        p = (beat == 2) ? 0.35f : 0.12f;
      else if (isOffbeat(sub))
        p = 0.25f;
      else if (sub == spb - 1)
        p = 0.30f;
      else
        p = 0.06f;
      break;
    case 9: // Dubstep
      if (step == 0)
        p = 1.0f;
      else if (isBeatStart(sub))
        p = (beat == 2) ? 0.35f : 0.15f;
      else if (isOffbeat(sub))
        p = 0.22f;
      else if (beat == 3 && sub == spb - 1)
        p = 0.25f;
      else
        p = 0.05f;
      break;
    case 10: // Hip Hop
      if (step == 0)
        p = 1.0f;
      else if (isBeatStart(sub))
        p = (beat == 2) ? 0.35f : 0.12f;
      else if (isOffbeat(sub))
        p = 0.25f;
      else if (sub == spb - 1)
        p = 0.18f;
      else
        p = 0.05f;
      break;
    default:
      p = isBeatStart(sub) ? 0.35f : 0.10f;
      break;
    }

    if (chance(rng, p * grooveDensity))
      bd |= bit;
  }

  // --- Snare (SD) ---
  uint32_t sd = 0u;
  for (int step = 0; step < stepCount; ++step)
  {
    const int beat = step / spb;
    const int sub = step % spb;
    const uint32_t bit = 1u << static_cast<uint32_t>(step);

    float p = 0.0f;
    if (isBeatStart(sub))
    {
      switch (genreId)
      {
      case 1:  p = 0.06f; break; // Techno: mostly clap
      case 2:  p = (beat == 2) ? 0.85f : 0.10f; break;
      case 3:  p = (beat == 1 || beat == 3) ? 0.95f : 0.08f; break;
      case 4:  p = (beat == 1 || beat == 2 || beat == 3) ? 0.95f : 0.08f; break;
      case 5:  p = (beat == 2) ? 0.98f : 0.05f; break; // half-time
      case 6:  p = (beat == 1 || beat == 3) ? 0.98f : 0.10f; break;
      case 7:  p = (beat == 1 || beat == 3) ? 0.95f : 0.10f; break;
      case 8:  p = (beat == 1 || beat == 3) ? 0.98f : 0.08f; break;
      case 9:  p = (beat == 2) ? 0.98f : 0.08f; break; // half-time
      case 10: p = (beat == 1 || beat == 3) ? 0.98f : 0.08f; break;
      default: p = (beat == 1 || beat == 3) ? 0.95f : 0.08f; break;
      }
    }
    else if (allowGhostSnares)
    {
      if (genreId == 6 && (sub == spb - 1 || isOffbeat(sub)))
        p = 0.16f;
      else if (genreId == 3 && sub == spb - 1)
        p = 0.12f;
      else if (genreId == 2 && isTripletGrid && (sub == 5 || sub == 1))
        p = 0.14f;
      else if ((genreId == 10 || genreId == 7) && sub == spb - 1)
        p = 0.10f;
    }

    if (chance(rng, p))
      sd |= bit;
  }

  // --- Clap (CP) ---
  uint32_t cp = 0u;
  for (int step = 0; step < stepCount; ++step)
  {
    const int beat = step / spb;
    const int sub = step % spb;
    const uint32_t bit = 1u << static_cast<uint32_t>(step);

    const bool hasSnare = (sd & bit) != 0u;
    float p = 0.0f;

    if (isBeatStart(sub))
    {
      switch (genreId)
      {
      case 1:  p = (beat == 1 || beat == 3) ? 0.98f : 0.06f; break;
      case 4:  p = (beat == 3) ? 0.65f : 0.10f; break;
      case 5:  p = (beat == 2) ? 0.92f : 0.04f; break;
      case 9:  p = (beat == 2) ? 0.92f : 0.06f; break;
      case 10: p = (beat == 1 || beat == 3) ? 0.55f : 0.10f; break;
      default: p = hasSnare ? 0.55f : 0.06f; break;
      }
    }
    else
    {
      p = hasSnare ? 0.10f : 0.03f;
    }

    if (chance(rng, p * percDensity))
      cp |= bit;
  }

  // --- Open Hat (OH) ---
  uint32_t oh = 0u;
  for (int step = 0; step < stepCount; ++step)
  {
    const int beat = step / spb;
    const int sub = step % spb;
    const uint32_t bit = 1u << static_cast<uint32_t>(step);

    float p = 0.0f;
    if (isOffbeat(sub))
    {
      switch (genreId)
      {
      case 1:  p = (beat == 1 || beat == 3) ? 0.75f : 0.18f; break;
      case 2:  p = (beat == 3) ? 0.35f : 0.12f; break;
      case 3:  p = (beat == 1 || beat == 3) ? 0.35f : 0.15f; break;
      case 4:  p = (beat == 1 || beat == 3) ? 0.65f : 0.18f; break;
      case 5:  p = (beat == 3) ? 0.28f : 0.12f; break;
      case 6:  p = (beat == 1 || beat == 3) ? 0.35f : 0.20f; break;
      case 7:  p = 0.25f; break;
      case 8:  p = 0.35f; break;
      case 9:  p = (beat == 1 || beat == 3) ? 0.30f : 0.15f; break;
      case 10: p = (beat == 3) ? 0.35f : 0.18f; break;
      default: p = 0.22f; break;
      }
    }
    else if (step == stepCount - 1)
    {
      p = (genreId == 2) ? 0.35f : 0.12f;
    }
    else if (genreId == 2 && isTripletGrid && (sub == 2 || sub == 4))
    {
      p = 0.18f;
    }

    if (chance(rng, p * percDensity))
      oh |= bit;
  }

  // --- Closed Hat (CH) ---
  uint32_t ch = 0u;
  for (int step = 0; step < stepCount; ++step)
  {
    const int beat = step / spb;
    const int sub = step % spb;
    const uint32_t bit = 1u << static_cast<uint32_t>(step);

    if ((oh & bit) != 0u)
      continue;

    float p = 0.0f;
    switch (genreId)
    {
    case 1: // Techno
      p = isBeatStart(sub) ? 0.95f : (isOffbeat(sub) ? 0.90f : 0.60f);
      break;
    case 2: // Footwork (triplets)
      p = isTripletPulse(sub) ? 0.85f : (allowHatRolls ? 0.28f : 0.14f);
      if (beat == 3 && sub == spb - 1)
        p = std::max(p, 0.35f);
      break;
    case 3: // UKG
      if (isOffbeat(sub))
        p = 0.85f;
      else if (sub == spb - 1)
        p = 0.45f;
      else if (isTripletGrid && sub == 1)
        p = 0.25f;
      else if (!isTripletGrid && sub == 1)
        p = 0.25f;
      else
        p = 0.08f;
      break;
    case 4: // Dembow
      p = (isBeatStart(sub) || isOffbeat(sub)) ? 0.85f : 0.12f;
      break;
    case 5: // Trap
      if (isBeatStart(sub) || isOffbeat(sub))
        p = 0.88f;
      else if (allowHatRolls)
        p = isTripletGrid ? ((sub == 2 || sub == 4) ? 0.40f : 0.22f) : ((sub == 1 || sub == 3) ? 0.35f : 0.18f);
      else
        p = 0.12f;
      break;
    case 6: // Breakbeat
      p = (isBeatStart(sub) || isOffbeat(sub)) ? 0.75f : 0.38f;
      break;
    case 7: // Afrobeat
      p = isOffbeat(sub) ? 0.85f : (isBeatStart(sub) ? 0.18f : 0.12f);
      break;
    case 8: // DnB
      p = (isBeatStart(sub) || isOffbeat(sub)) ? 0.85f : 0.70f;
      break;
    case 9: // Dubstep
      p = isOffbeat(sub) ? 0.55f : (isBeatStart(sub) ? 0.22f : 0.08f);
      break;
    case 10: // Hip Hop
      p = (isBeatStart(sub) || isOffbeat(sub)) ? 0.78f : 0.25f;
      break;
    default:
      p = (isBeatStart(sub) || isOffbeat(sub)) ? 0.70f : 0.22f;
      break;
    }

    if (chance(rng, p * hatDensity))
      ch |= bit;
  }

  // --- Rimshot (RS) ---
  uint32_t rs = 0u;
  for (int step = 0; step < stepCount; ++step)
  {
    const int beat = step / spb;
    const int sub = step % spb;
    const uint32_t bit = 1u << static_cast<uint32_t>(step);

    float p = 0.0f;
    if (step == stepCount - 1)
      p = (genreId == 2) ? 0.55f : ((genreId == 6) ? 0.35f : 0.20f);
    else if (genreId == 7 && (sub == 1 || (isTripletGrid && sub == 2)))
      p = 0.30f;
    else if (genreId == 3 && sub == spb - 1)
      p = 0.18f;
    else if (genreId == 8 && isOffbeat(sub))
      p = 0.20f;
    else if (genreId == 4 && beat == 3 && sub == spb - 1)
      p = 0.25f;

    if (chance(rng, p * percDensity))
      rs |= bit;
  }

  // --- Toms (LT/MT) ---
  uint32_t lt = 0u;
  uint32_t mt = 0u;
  const float fillChance = [&] {
    switch (genreId)
    {
    case 6: return 0.40f; // Breakbeat
    case 7: return 0.35f; // Afrobeat
    case 8: return 0.30f; // DnB
    default: return 0.12f;
    }
  }();

  if (allowFills && chance(rng, fillChance))
  {
    const int fillStart = beatStartStep(3);
    int tomHits = 0;

    for (int i = 0; i < spb; ++i)
    {
      const int step = fillStart + i;
      const uint32_t bit = 1u << static_cast<uint32_t>(step);

      float p = 0.0f;
      if (i == 0)
        p = 0.10f;
      else if (i == spb / 2)
        p = 0.25f;
      else if (i >= spb - 2)
        p = 0.45f;
      else
        p = 0.18f;

      if (!chance(rng, p * percDensity))
        continue;

      if ((tomHits++ % 2) == 0)
        mt |= bit;
      else
        lt |= bit;

      if (tomHits >= 3)
        break;
    }
  }

  // --- Anchors / sanity constraints ---
  bd |= bitAtStep(0);
  if (genreId == 1)
  {
    for (int beat = 0; beat < 4; ++beat)
      bd |= bitAtStep(beatStartStep(beat));
    cp |= bitAtStep(beatStartStep(1));
    cp |= bitAtStep(beatStartStep(3));
  }

  if (genreId == 4)
  {
    sd |= bitAtStep(beatStartStep(1));
    sd |= bitAtStep(beatStartStep(2));
    sd |= bitAtStep(beatStartStep(3));
  }
  else if (useHalftimeBackbeat)
  {
    sd |= bitAtStep(beatStartStep(2));
    cp |= bitAtStep(beatStartStep(2));
  }
  else
  {
    sd |= bitAtStep(beatStartStep(1));
    sd |= bitAtStep(beatStartStep(3));
  }

  // Ensure hats exist (genre-agnostic fallback).
  const int minHatHits = (stepCount == 24) ? 8 : 6;
  if (popcount32(ch & active) < minHatHits)
  {
    for (int step = 0; step < stepCount; ++step)
    {
      const int sub = step % spb;
      if (!isTripletPulse(sub))
        continue;
      const uint32_t bit = 1u << static_cast<uint32_t>(step);
      if ((oh & bit) == 0u)
        ch |= bit;
    }
  }

  // If a lane ends up too sparse, gently pull from the genre seed as a safety net.
  const auto seed = seedMasksForGenre(genreId, stepCount);
  if (popcount32(bd & active) < 2)
    bd |= (seed[static_cast<size_t>(kBD)] & active);
  if (popcount32(sd & active) < 1)
    sd |= (seed[static_cast<size_t>(kSD)] & active);
  if (popcount32(cp & active) < 1 && (genreId == 1 || genreId == 4 || useHalftimeBackbeat))
    cp |= (seed[static_cast<size_t>(kCP)] & active);
  if (popcount32(oh & active) < 1)
    oh |= (seed[static_cast<size_t>(kOH)] & active);
  if (popcount32(ch & active) < minHatHits)
    ch |= (seed[static_cast<size_t>(kCH)] & active);
  if (popcount32(rs & active) < 1 && genreId == 2)
    rs |= (seed[static_cast<size_t>(kRS)] & active);

  // Avoid CH+OH double-trigger on same step.
  ch &= ~oh;

  out.masks[static_cast<size_t>(kBD)] = bd & active;
  out.masks[static_cast<size_t>(kSD)] = sd & active;
  out.masks[static_cast<size_t>(kCH)] = ch & active;
  out.masks[static_cast<size_t>(kOH)] = oh & active;
  out.masks[static_cast<size_t>(kLT)] = lt & active;
  out.masks[static_cast<size_t>(kMT)] = mt & active;
  out.masks[static_cast<size_t>(kCP)] = cp & active;
  out.masks[static_cast<size_t>(kRS)] = rs & active;

  for (int lane = 0; lane < PolyPhaseBlenderAudioProcessor::kNumInstruments; ++lane)
  {
    const auto laneIndex = static_cast<size_t>(lane);
    const uint32_t m = out.masks[laneIndex] & active;
    uint32_t a = 0u;

    for (int step = 0; step < stepCount; ++step)
    {
      const uint32_t bit = 1u << static_cast<uint32_t>(step);
      if ((m & bit) == 0u)
        continue;

      const int beat = step / spb;
      const int sub = step % spb;

      float p = 0.0f;
      if (lane == kBD)
      {
        if (step == 0)
          p = 1.0f;
        else if (isBeatStart(sub))
          p = 0.55f;
        else
          p = 0.18f;
      }
      else if (lane == kSD)
      {
        const bool isPrimary = useHalftimeBackbeat ? (beat == 2 && isBeatStart(sub)) : ((beat == 1 || beat == 3) && isBeatStart(sub));
        p = isPrimary ? 1.0f : 0.35f;
        if (genreId == 4 && (beat == 1 || beat == 2 || beat == 3) && isBeatStart(sub))
          p = 0.95f;
      }
      else if (lane == kCP)
      {
        const bool hasSnare = (out.masks[static_cast<size_t>(kSD)] & bit) != 0u;
        const bool isPrimary = hasSnare && isBeatStart(sub);
        p = isPrimary ? 0.85f : 0.45f;
      }
      else if (lane == kCH)
      {
        if (isOffbeat(sub))
          p = 0.45f;
        else if (isBeatStart(sub))
          p = 0.25f;
        else
          p = 0.12f;
        if (genreId == 2 && isTripletGrid && isTripletPulse(sub))
          p = std::max(p, 0.20f);
      }
      else if (lane == kOH)
      {
        p = 0.85f;
      }
      else if (lane == kRS)
      {
        p = 0.55f;
      }
      else if (lane == kLT || lane == kMT)
      {
        p = 0.45f;
      }
      else
      {
        p = 0.35f;
      }

      if (chance(rng, p))
        a |= bit;
    }

    out.accentMasks[laneIndex] = a & m;
  }

  return out;
}

void createFactoryPresetsIfNeeded(const juce::File& presetDirectory)
{
  if (!presetDirectory.exists())
    presetDirectory.createDirectory();

  const auto sentinel = presetDirectory.getChildFile("factory_presets_v4.installed");
  if (sentinel.existsAsFile())
    return;

  struct FactoryPreset
  {
    juce::String name;
    int baseSteps = 16;
    int compoundSteps = 24;
    float baseSwing = 0.0f;
    float baseLaybackMs = 0.0f;
    float baseHumanizeMs = 0.0f;
    float baseAccent = 0.50f;
    float compoundSwing = 0.0f;
    float compoundLaybackMs = 0.0f;
    float compoundHumanizeMs = 0.0f;
    float compoundAccent = 0.50f;
    PresetLaneMasks base{};
    PresetLaneMasks baseAccents{};
    PresetLaneMasks compound{};
    PresetLaneMasks compoundAccents{};
  };

  // ---- A - Techno (4x4) ----
  FactoryPreset techno;
  techno.name = "A - Techno (4x4)";
  techno.baseSteps = 16;
  techno.compoundSteps = 16;
  techno.base[static_cast<size_t>(kBD)] = maskFromOneBasedSteps({1, 5, 9, 13}, techno.baseSteps);
  techno.base[static_cast<size_t>(kCP)] = maskFromOneBasedSteps({5, 13}, techno.baseSteps);
  techno.base[static_cast<size_t>(kCH)] = maskFromOneBasedSteps({3, 7, 11, 15}, techno.baseSteps);
  techno.base[static_cast<size_t>(kOH)] = maskFromOneBasedSteps({7, 15}, techno.baseSteps);

  techno.compound[static_cast<size_t>(kBD)] = maskFromOneBasedSteps({1, 5, 9, 13}, techno.compoundSteps);
  techno.compound[static_cast<size_t>(kCH)] =
      maskFromOneBasedSteps({1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16}, techno.compoundSteps);
  techno.compound[static_cast<size_t>(kOH)] = maskFromOneBasedSteps({7, 15}, techno.compoundSteps);

  // ---- B - Juke / Footwork (Triplets) ----
  FactoryPreset footwork;
  footwork.name = "B - Juke / Footwork (Triplets)";
  footwork.baseSteps = 16;
  footwork.compoundSteps = 24;
  footwork.base[static_cast<size_t>(kBD)] = maskFromOneBasedSteps({1, 7, 11, 15}, footwork.baseSteps);
  footwork.base[static_cast<size_t>(kSD)] = maskFromOneBasedSteps({9}, footwork.baseSteps);
  footwork.base[static_cast<size_t>(kCP)] = maskFromOneBasedSteps({9}, footwork.baseSteps);
  footwork.base[static_cast<size_t>(kCH)] = maskFromOneBasedSteps({1, 3, 5, 7, 9, 11, 13, 15}, footwork.baseSteps);
  footwork.base[static_cast<size_t>(kRS)] = maskFromOneBasedSteps({16}, footwork.baseSteps);

  footwork.compound[static_cast<size_t>(kBD)] = maskFromOneBasedSteps({1, 9, 17, 21}, footwork.compoundSteps);
  footwork.compound[static_cast<size_t>(kSD)] = maskFromOneBasedSteps({13, 22}, footwork.compoundSteps);
  footwork.compound[static_cast<size_t>(kCP)] = maskFromOneBasedSteps({13}, footwork.compoundSteps);
  footwork.compound[static_cast<size_t>(kCH)] = maskFromOneBasedSteps({1, 3, 5, 7, 9, 11, 13, 15, 17, 19, 21, 23}, footwork.compoundSteps);
  footwork.compound[static_cast<size_t>(kOH)] = maskFromOneBasedSteps({16, 22}, footwork.compoundSteps);
  footwork.compound[static_cast<size_t>(kRS)] = maskFromOneBasedSteps({6, 12, 18, 24}, footwork.compoundSteps);

  // ---- C - UK Garage ----
  FactoryPreset ukg;
  ukg.name = "C - UK Garage";
  ukg.baseSteps = 16;
  ukg.compoundSteps = 24;
  ukg.baseSwing = 0.30f;
  ukg.baseLaybackMs = 6.0f;
  ukg.baseHumanizeMs = 2.0f;
  ukg.compoundSwing = 0.18f;
  ukg.compoundLaybackMs = 8.0f;
  ukg.compoundHumanizeMs = 2.5f;
  ukg.base[static_cast<size_t>(kBD)] = maskFromOneBasedSteps({1, 7, 11, 15}, ukg.baseSteps);
  ukg.base[static_cast<size_t>(kSD)] = maskFromOneBasedSteps({5, 13}, ukg.baseSteps);
  ukg.base[static_cast<size_t>(kCP)] = maskFromOneBasedSteps({13}, ukg.baseSteps);
  ukg.base[static_cast<size_t>(kCH)] = maskFromOneBasedSteps({1, 3, 6, 7, 9, 11, 14, 15}, ukg.baseSteps);
  ukg.base[static_cast<size_t>(kOH)] = maskFromOneBasedSteps({4, 8, 12, 16}, ukg.baseSteps);
  ukg.base[static_cast<size_t>(kRS)] = maskFromOneBasedSteps({2, 10}, ukg.baseSteps);

  ukg.compound[static_cast<size_t>(kCH)] =
      maskFromOneBasedSteps({1, 3, 4, 7, 9, 10, 13, 15, 16, 19, 21, 22}, ukg.compoundSteps);
  ukg.compound[static_cast<size_t>(kOH)] = maskFromOneBasedSteps({16, 22}, ukg.compoundSteps);
  ukg.compound[static_cast<size_t>(kCP)] = maskFromOneBasedSteps({22}, ukg.compoundSteps);
  ukg.compound[static_cast<size_t>(kRS)] = maskFromOneBasedSteps({12, 24}, ukg.compoundSteps);

  // ---- D - Reggaeton (Dembow) ----
  FactoryPreset dembow;
  dembow.name = "D - Reggaeton (Dembow)";
  dembow.baseSteps = 16;
  dembow.compoundSteps = 16;
  dembow.baseSwing = 0.10f;
  dembow.baseLaybackMs = 4.0f;
  dembow.baseHumanizeMs = 1.0f;
  dembow.compoundSwing = 0.06f;
  dembow.compoundLaybackMs = 4.0f;
  dembow.compoundHumanizeMs = 1.0f;
  dembow.base[static_cast<size_t>(kBD)] = maskFromOneBasedSteps({1, 11}, dembow.baseSteps);
  dembow.base[static_cast<size_t>(kSD)] = maskFromOneBasedSteps({5, 9, 13}, dembow.baseSteps);
  dembow.base[static_cast<size_t>(kCP)] = maskFromOneBasedSteps({13}, dembow.baseSteps);
  dembow.base[static_cast<size_t>(kCH)] = maskFromOneBasedSteps({1, 3, 5, 7, 9, 11, 13, 15}, dembow.baseSteps);
  dembow.base[static_cast<size_t>(kOH)] = maskFromOneBasedSteps({7, 15}, dembow.baseSteps);
  dembow.base[static_cast<size_t>(kRS)] = maskFromOneBasedSteps({16}, dembow.baseSteps);

  dembow.compound[static_cast<size_t>(kBD)] = maskFromOneBasedSteps({1, 8, 11}, dembow.compoundSteps);
  dembow.compound[static_cast<size_t>(kSD)] = maskFromOneBasedSteps({5, 13}, dembow.compoundSteps);
  dembow.compound[static_cast<size_t>(kCP)] = maskFromOneBasedSteps({13}, dembow.compoundSteps);
  dembow.compound[static_cast<size_t>(kCH)] =
      maskFromOneBasedSteps({1, 3, 5, 7, 9, 11, 13, 15}, dembow.compoundSteps);
  dembow.compound[static_cast<size_t>(kRS)] = maskFromOneBasedSteps({4, 12}, dembow.compoundSteps);

  // ---- E - Trap ----
  FactoryPreset trap;
  trap.name = "E - Trap";
  trap.baseSteps = 16;
  trap.compoundSteps = 24;
  trap.baseSwing = 0.05f;
  trap.baseLaybackMs = 8.0f;
  trap.compoundSwing = 0.03f;
  trap.compoundLaybackMs = 10.0f;
  trap.base[static_cast<size_t>(kBD)] = maskFromOneBasedSteps({1, 9, 11, 15}, trap.baseSteps);
  trap.base[static_cast<size_t>(kSD)] = maskFromOneBasedSteps({5, 13}, trap.baseSteps);
  trap.base[static_cast<size_t>(kCP)] = maskFromOneBasedSteps({13}, trap.baseSteps);
  trap.base[static_cast<size_t>(kCH)] = maskFromOneBasedSteps({1, 3, 5, 7, 9, 11, 13, 15}, trap.baseSteps);
  trap.base[static_cast<size_t>(kOH)] = maskFromOneBasedSteps({15}, trap.baseSteps);
  trap.base[static_cast<size_t>(kRS)] = maskFromOneBasedSteps({16}, trap.baseSteps);

  trap.compound[static_cast<size_t>(kBD)] = maskFromOneBasedSteps({1, 13, 19, 23}, trap.compoundSteps);
  trap.compound[static_cast<size_t>(kSD)] = maskFromOneBasedSteps({13}, trap.compoundSteps);
  trap.compound[static_cast<size_t>(kCP)] = maskFromOneBasedSteps({13}, trap.compoundSteps);
  trap.compound[static_cast<size_t>(kCH)] = maskFromOneBasedSteps({1, 3, 5, 7, 9, 11, 13, 15, 17, 19, 20, 21, 22, 23, 24}, trap.compoundSteps);
  trap.compound[static_cast<size_t>(kOH)] = maskFromOneBasedSteps({22}, trap.compoundSteps);
  trap.compound[static_cast<size_t>(kRS)] = maskFromOneBasedSteps({24}, trap.compoundSteps);

  // ---- F - Breakbeat ----
  FactoryPreset breakbeat;
  breakbeat.name = "F - Breakbeat";
  breakbeat.baseSteps = 16;
  breakbeat.compoundSteps = 24;
  breakbeat.baseSwing = 0.15f;
  breakbeat.baseLaybackMs = 5.0f;
  breakbeat.baseHumanizeMs = 2.0f;
  breakbeat.compoundSwing = 0.12f;
  breakbeat.compoundLaybackMs = 6.0f;
  breakbeat.compoundHumanizeMs = 2.0f;
  breakbeat.base[static_cast<size_t>(kBD)] = maskFromOneBasedSteps({1, 7, 11, 14}, breakbeat.baseSteps);
  breakbeat.base[static_cast<size_t>(kSD)] = maskFromOneBasedSteps({5, 13}, breakbeat.baseSteps);
  breakbeat.base[static_cast<size_t>(kCH)] = maskFromOneBasedSteps({1, 3, 5, 7, 9, 11, 13, 15}, breakbeat.baseSteps);
  breakbeat.base[static_cast<size_t>(kOH)] = maskFromOneBasedSteps({4, 8, 12, 16}, breakbeat.baseSteps);
  breakbeat.base[static_cast<size_t>(kMT)] = maskFromOneBasedSteps({6, 15}, breakbeat.baseSteps);
  breakbeat.base[static_cast<size_t>(kLT)] = maskFromOneBasedSteps({12}, breakbeat.baseSteps);
  breakbeat.base[static_cast<size_t>(kRS)] = maskFromOneBasedSteps({2, 10, 16}, breakbeat.baseSteps);

  breakbeat.compound[static_cast<size_t>(kBD)] = maskFromOneBasedSteps({1, 9, 15, 17, 23}, breakbeat.compoundSteps);
  breakbeat.compound[static_cast<size_t>(kSD)] = maskFromOneBasedSteps({13, 21}, breakbeat.compoundSteps);
  breakbeat.compound[static_cast<size_t>(kCH)] =
      maskFromOneBasedSteps({1, 2, 4, 7, 8, 10, 13, 14, 16, 19, 20, 22}, breakbeat.compoundSteps);
  breakbeat.compound[static_cast<size_t>(kOH)] = maskFromOneBasedSteps({16, 22}, breakbeat.compoundSteps);
  breakbeat.compound[static_cast<size_t>(kRS)] = maskFromOneBasedSteps({6, 12, 18, 24}, breakbeat.compoundSteps);

  // ---- G - Afrobeat ----
  FactoryPreset afrobeat;
  afrobeat.name = "G - Afrobeat";
  afrobeat.baseSteps = 16;
  afrobeat.compoundSteps = 24;
  afrobeat.baseSwing = 0.25f;
  afrobeat.baseLaybackMs = 12.0f;
  afrobeat.baseHumanizeMs = 4.0f;
  afrobeat.compoundSwing = 0.18f;
  afrobeat.compoundLaybackMs = 14.0f;
  afrobeat.compoundHumanizeMs = 4.0f;
  afrobeat.base[static_cast<size_t>(kBD)] = maskFromOneBasedSteps({1, 9, 11, 15}, afrobeat.baseSteps);
  afrobeat.base[static_cast<size_t>(kSD)] = maskFromOneBasedSteps({5, 13}, afrobeat.baseSteps);
  afrobeat.base[static_cast<size_t>(kCP)] = maskFromOneBasedSteps({1, 4, 7, 11, 13}, afrobeat.baseSteps);
  afrobeat.base[static_cast<size_t>(kCH)] = maskFromOneBasedSteps({1, 3, 5, 7, 9, 11, 13, 15}, afrobeat.baseSteps);
  afrobeat.base[static_cast<size_t>(kOH)] = maskFromOneBasedSteps({7, 15}, afrobeat.baseSteps);
  afrobeat.base[static_cast<size_t>(kMT)] = maskFromOneBasedSteps({10}, afrobeat.baseSteps);
  afrobeat.base[static_cast<size_t>(kLT)] = maskFromOneBasedSteps({12}, afrobeat.baseSteps);
  afrobeat.base[static_cast<size_t>(kRS)] = maskFromOneBasedSteps({6, 14}, afrobeat.baseSteps);

  afrobeat.compound[static_cast<size_t>(kBD)] = maskFromOneBasedSteps({1, 15, 21}, afrobeat.compoundSteps);
  afrobeat.compound[static_cast<size_t>(kSD)] = maskFromOneBasedSteps({13, 22}, afrobeat.compoundSteps);
  afrobeat.compound[static_cast<size_t>(kCP)] = maskFromOneBasedSteps({1, 7, 13, 19, 22}, afrobeat.compoundSteps);
  afrobeat.compound[static_cast<size_t>(kCH)] = maskFromOneBasedSteps({1, 3, 5, 7, 9, 11, 13, 15, 17, 19, 21, 23}, afrobeat.compoundSteps);
  afrobeat.compound[static_cast<size_t>(kOH)] = maskFromOneBasedSteps({4, 10, 16, 22}, afrobeat.compoundSteps);
  afrobeat.compound[static_cast<size_t>(kRS)] = maskFromOneBasedSteps({6, 12, 18, 24}, afrobeat.compoundSteps);

  // ---- Drum & Bass ----
  FactoryPreset dnb;
  dnb.name = "Drum & Bass";
  dnb.baseSteps = 16;
  dnb.compoundSteps = 24;
  dnb.baseSwing = 0.12f;
  dnb.compoundSwing = 0.12f;
  dnb.base[static_cast<size_t>(kBD)] = maskFromOneBasedSteps({1, 11, 15}, dnb.baseSteps);
  dnb.base[static_cast<size_t>(kSD)] = maskFromOneBasedSteps({5, 13}, dnb.baseSteps);
  dnb.base[static_cast<size_t>(kCH)] = maskFromOneBasedSteps({1, 3, 5, 7, 9, 11, 13, 15}, dnb.baseSteps);
  dnb.base[static_cast<size_t>(kOH)] = maskFromOneBasedSteps({7, 15}, dnb.baseSteps);
  dnb.base[static_cast<size_t>(kRS)] = maskFromOneBasedSteps({4, 12}, dnb.baseSteps);

  dnb.compound[static_cast<size_t>(kCH)] = maskFromOneBasedSteps({1, 3, 5, 7, 9, 11, 13, 15, 17, 19, 21, 23}, dnb.compoundSteps);
  dnb.compound[static_cast<size_t>(kOH)] = maskFromOneBasedSteps({4, 10, 16, 22}, dnb.compoundSteps);
  dnb.compound[static_cast<size_t>(kRS)] = maskFromOneBasedSteps({6, 12, 18, 24}, dnb.compoundSteps);

  // ---- Dubstep ----
  FactoryPreset dub;
  dub.name = "Dubstep";
  dub.baseSteps = 16;
  dub.compoundSteps = 24;
  dub.baseSwing = 0.18f;
  dub.baseLaybackMs = 10.0f;
  dub.compoundSwing = 0.12f;
  dub.compoundLaybackMs = 12.0f;
  dub.base[static_cast<size_t>(kBD)] = maskFromOneBasedSteps({1, 11}, dub.baseSteps);
  dub.base[static_cast<size_t>(kSD)] = maskFromOneBasedSteps({9}, dub.baseSteps);
  dub.base[static_cast<size_t>(kCP)] = maskFromOneBasedSteps({9}, dub.baseSteps);
  dub.base[static_cast<size_t>(kCH)] = maskFromOneBasedSteps({1, 3, 5, 7, 9, 11, 13, 15}, dub.baseSteps);
  dub.base[static_cast<size_t>(kOH)] = maskFromOneBasedSteps({15}, dub.baseSteps);
  dub.base[static_cast<size_t>(kRS)] = maskFromOneBasedSteps({16}, dub.baseSteps);

  dub.compound[static_cast<size_t>(kCH)] = maskFromOneBasedSteps({1, 4, 7, 10, 13, 16, 19, 22}, dub.compoundSteps);
  dub.compound[static_cast<size_t>(kOH)] = maskFromOneBasedSteps({10, 22}, dub.compoundSteps);
  dub.compound[static_cast<size_t>(kRS)] = maskFromOneBasedSteps({23}, dub.compoundSteps);

  // ---- Hip Hop ----
  FactoryPreset hiphop;
  hiphop.name = "Hip Hop";
  hiphop.baseSteps = 16;
  hiphop.compoundSteps = 24;
  hiphop.baseSwing = 0.35f;
  hiphop.baseLaybackMs = 22.0f;
  hiphop.baseHumanizeMs = 6.0f;
  hiphop.compoundSwing = 0.28f;
  hiphop.compoundLaybackMs = 28.0f;
  hiphop.compoundHumanizeMs = 8.0f;
  hiphop.base[static_cast<size_t>(kBD)] = maskFromOneBasedSteps({1, 7, 11, 16}, hiphop.baseSteps);
  hiphop.base[static_cast<size_t>(kSD)] = maskFromOneBasedSteps({5, 13}, hiphop.baseSteps);
  hiphop.base[static_cast<size_t>(kCP)] = maskFromOneBasedSteps({13}, hiphop.baseSteps);
  hiphop.base[static_cast<size_t>(kCH)] = maskFromOneBasedSteps({1, 3, 5, 7, 9, 11, 13, 15}, hiphop.baseSteps);
  hiphop.base[static_cast<size_t>(kOH)] = maskFromOneBasedSteps({15}, hiphop.baseSteps);
  hiphop.base[static_cast<size_t>(kRS)] = maskFromOneBasedSteps({4, 12}, hiphop.baseSteps);

  hiphop.compound[static_cast<size_t>(kCH)] =
      maskFromOneBasedSteps({1, 4, 7, 10, 13, 16, 19, 21, 22, 23, 24}, hiphop.compoundSteps);
  hiphop.compound[static_cast<size_t>(kOH)] = maskFromOneBasedSteps({16, 22}, hiphop.compoundSteps);

  const std::array<FactoryPreset, 10> presets = {techno, footwork, ukg, dembow, trap, breakbeat, afrobeat, dnb, dub, hiphop};

  bool ok = true;
  for (const auto& p : presets)
  {
    const auto legal = juce::File::createLegalFileName(p.name);
    const auto file = presetDirectory.getChildFile(legal).withFileExtension(kPresetExtension);
    if (file.existsAsFile())
      continue;

    const auto tree = makePresetTree(
        p.name,
        p.baseSteps,
        p.compoundSteps,
        p.base,
        p.baseAccents,
        p.compound,
        p.compoundAccents,
        p.baseSwing,
        p.baseLaybackMs,
        p.baseAccent,
        p.compoundSwing,
        p.compoundLaybackMs,
        p.compoundAccent,
        p.baseHumanizeMs,
        p.compoundHumanizeMs);
    juce::String error;
    if (!writePresetTreeToFile(tree, file, &error))
      ok = false;
  }

  if (ok)
    sentinel.replaceWithText("installedAt=" + juce::Time::getCurrentTime().toISO8601(true));
}
} // namespace

EditTabComponent::EditTabComponent(PolyPhaseBlenderAudioProcessor& p)
    : processor(p)
{
  const auto danger = UiLookAndFeel::colDanger();
  const auto primary = UiLookAndFeel::colAccent();

  presetPill_.setContentComponent(&presetBox_);
  presetBox_.setTextWhenNothingSelected("Select Preset...");
  presetBox_.setTextWhenNoChoicesAvailable("No Presets");
  presetSaveButton_.setColour(juce::TextButton::buttonColourId, primary);
  presetSaveAsButton_.setColour(juce::TextButton::buttonColourId, primary);
  presetDeleteButton_.setColour(juce::TextButton::buttonColourId, danger);
  presetActionsButton_.setColour(juce::TextButton::buttonColourId, UiLookAndFeel::colPanel2());
  undoButton_.setColour(juce::TextButton::buttonColourId, UiLookAndFeel::colPanel2());
  redoButton_.setColour(juce::TextButton::buttonColourId, UiLookAndFeel::colPanel2());
  undoButton_.setEnabled(false);
  redoButton_.setEnabled(false);

  auditionCrossfaderPill_.setContentComponent(&auditionCrossfaderSlider_);
  auditionCrossfaderSlider_.setSliderStyle(juce::Slider::LinearHorizontal);
  auditionCrossfaderSlider_.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);

  auditionDensityPill_.setContentComponent(&auditionDensitySlider_);
  auditionDensitySlider_.setSliderStyle(juce::Slider::LinearHorizontal);
  auditionDensitySlider_.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);

  baseLabel_.setText("Base Loop Sequencer", juce::dontSendNotification);
  baseLabel_.setJustificationType(juce::Justification::left);
  baseLabel_.setColour(juce::Label::textColourId, UiLookAndFeel::colText());

  baseStepsBox_.addItem("16", 1);
  baseStepsBox_.addItem("24", 2);
  baseStepsPill_.setContentComponent(&baseStepsBox_);

  auto configureGrooveSlider = [](juce::Slider& slider) {
    slider.setSliderStyle(juce::Slider::LinearHorizontal);
    slider.setTextBoxStyle(juce::Slider::TextBoxRight, false, 88, 22);
  };

  baseSwingPill_.setContentComponent(&baseSwingSlider_);
  configureGrooveSlider(baseSwingSlider_);
  baseSwingSlider_.setNumDecimalPlacesToDisplay(0);
  baseSwingSlider_.textFromValueFunction = [](double value) {
    return juce::String(static_cast<int>(std::round(value * 100.0))) + "%";
  };

  baseLaybackPill_.setContentComponent(&baseLaybackSlider_);
  configureGrooveSlider(baseLaybackSlider_);
  baseLaybackSlider_.setNumDecimalPlacesToDisplay(1);
  baseLaybackSlider_.textFromValueFunction = [](double value) {
    return juce::String(value, 1) + " ms";
  };

  baseHumanizePill_.setContentComponent(&baseHumanizeSlider_);
  configureGrooveSlider(baseHumanizeSlider_);
  baseHumanizeSlider_.setNumDecimalPlacesToDisplay(1);
  baseHumanizeSlider_.textFromValueFunction = [](double value) {
    return juce::String(value, 1) + " ms";
  };

  baseAccentPill_.setContentComponent(&baseAccentSlider_);
  configureGrooveSlider(baseAccentSlider_);
  baseAccentSlider_.setNumDecimalPlacesToDisplay(0);
  baseAccentSlider_.textFromValueFunction = [](double value) {
    return juce::String(static_cast<int>(std::round(value * 100.0))) + "%";
  };

  baseGeneratorPill_.setContentComponent(&baseGeneratorControls_);
  baseGeneratorControls_.genreBox.setTextWhenNothingSelected("Select...");
  baseGeneratorControls_.genreBox.setTextWhenNoChoicesAvailable("No Genres");
  for (size_t i = 0; i < kGeneratorGenreLabels.size(); ++i)
    baseGeneratorControls_.genreBox.addItem(kGeneratorGenreLabels[i], static_cast<int>(i + 1));
  baseGeneratorControls_.genreBox.setSelectedId(1, juce::dontSendNotification);

  compoundLabel_.setText("Compound Loop Sequencer", juce::dontSendNotification);
  compoundLabel_.setJustificationType(juce::Justification::left);
  compoundLabel_.setColour(juce::Label::textColourId, UiLookAndFeel::colText());

  compoundStepsBox_.addItem("16", 1);
  compoundStepsBox_.addItem("24", 2);
  compoundStepsPill_.setContentComponent(&compoundStepsBox_);

  compoundSwingPill_.setContentComponent(&compoundSwingSlider_);
  configureGrooveSlider(compoundSwingSlider_);
  compoundSwingSlider_.setNumDecimalPlacesToDisplay(0);
  compoundSwingSlider_.textFromValueFunction = [](double value) {
    return juce::String(static_cast<int>(std::round(value * 100.0))) + "%";
  };

  compoundLaybackPill_.setContentComponent(&compoundLaybackSlider_);
  configureGrooveSlider(compoundLaybackSlider_);
  compoundLaybackSlider_.setNumDecimalPlacesToDisplay(1);
  compoundLaybackSlider_.textFromValueFunction = [](double value) {
    return juce::String(value, 1) + " ms";
  };

  compoundHumanizePill_.setContentComponent(&compoundHumanizeSlider_);
  configureGrooveSlider(compoundHumanizeSlider_);
  compoundHumanizeSlider_.setNumDecimalPlacesToDisplay(1);
  compoundHumanizeSlider_.textFromValueFunction = [](double value) {
    return juce::String(value, 1) + " ms";
  };

  compoundAccentPill_.setContentComponent(&compoundAccentSlider_);
  configureGrooveSlider(compoundAccentSlider_);
  compoundAccentSlider_.setNumDecimalPlacesToDisplay(0);
  compoundAccentSlider_.textFromValueFunction = [](double value) {
    return juce::String(static_cast<int>(std::round(value * 100.0))) + "%";
  };

  compoundGeneratorPill_.setContentComponent(&compoundGeneratorControls_);
  compoundGeneratorControls_.genreBox.setTextWhenNothingSelected("Select...");
  compoundGeneratorControls_.genreBox.setTextWhenNoChoicesAvailable("No Genres");
  for (size_t i = 0; i < kGeneratorGenreLabels.size(); ++i)
    compoundGeneratorControls_.genreBox.addItem(kGeneratorGenreLabels[i], static_cast<int>(i + 1));
  compoundGeneratorControls_.genreBox.setSelectedId(2, juce::dontSendNotification);

  baseGeneratorControls_.generateButton.setColour(juce::TextButton::buttonColourId, primary);
  baseGeneratorControls_.generateButton.setTooltip("Generate a new pattern for the Base sequencer.");
  compoundGeneratorControls_.generateButton.setColour(juce::TextButton::buttonColourId, primary);
  compoundGeneratorControls_.generateButton.setTooltip("Generate a new pattern for the Compound sequencer.");

  baseClearButton_.setColour(juce::TextButton::buttonColourId, danger);
  compoundClearButton_.setColour(juce::TextButton::buttonColourId, danger);
  copyBaseToCompoundButton_.setColour(juce::TextButton::buttonColourId, primary);
  copyCompoundToBaseButton_.setColour(juce::TextButton::buttonColourId, primary);

  for (auto* c : {static_cast<juce::Component*>(&presetPill_),
                 static_cast<juce::Component*>(&presetSaveButton_),
                 static_cast<juce::Component*>(&presetSaveAsButton_),
                 static_cast<juce::Component*>(&presetDeleteButton_),
                 static_cast<juce::Component*>(&presetActionsButton_),
                 static_cast<juce::Component*>(&undoButton_),
                 static_cast<juce::Component*>(&redoButton_),
	                 static_cast<juce::Component*>(&auditionCrossfaderPill_),
	                 static_cast<juce::Component*>(&auditionDensityPill_),
	                 static_cast<juce::Component*>(&baseLabel_),
	                 static_cast<juce::Component*>(&baseStepsPill_),
	                 static_cast<juce::Component*>(&baseGeneratorPill_),
	                 static_cast<juce::Component*>(&baseSwingPill_),
	                 static_cast<juce::Component*>(&baseLaybackPill_),
	                 static_cast<juce::Component*>(&baseHumanizePill_),
	                 static_cast<juce::Component*>(&baseAccentPill_),
	                 static_cast<juce::Component*>(&baseSequencer_),
                 static_cast<juce::Component*>(&baseClearButton_),
                 static_cast<juce::Component*>(&baseShiftLeftButton_),
                 static_cast<juce::Component*>(&baseShiftRightButton_),
	                 static_cast<juce::Component*>(&compoundLabel_),
	                 static_cast<juce::Component*>(&compoundStepsPill_),
	                 static_cast<juce::Component*>(&compoundGeneratorPill_),
	                 static_cast<juce::Component*>(&compoundSwingPill_),
	                 static_cast<juce::Component*>(&compoundLaybackPill_),
	                 static_cast<juce::Component*>(&compoundHumanizePill_),
	                 static_cast<juce::Component*>(&compoundAccentPill_),
	                 static_cast<juce::Component*>(&compoundSequencer_),
                 static_cast<juce::Component*>(&compoundClearButton_),
                 static_cast<juce::Component*>(&compoundShiftLeftButton_),
                 static_cast<juce::Component*>(&compoundShiftRightButton_),
                 static_cast<juce::Component*>(&copyBaseToCompoundButton_),
                 static_cast<juce::Component*>(&copyCompoundToBaseButton_)})
  {
    addAndMakeVisible(c);
    c->addKeyListener(this);
  }

  baseStepsAttachment_ = std::make_unique<ComboBoxAttachment>(processor.apvts, "baseSteps", baseStepsBox_);
  compoundStepsAttachment_ = std::make_unique<ComboBoxAttachment>(processor.apvts, "compoundSteps", compoundStepsBox_);
  auditionCrossfaderAttachment_ = std::make_unique<SliderAttachment>(processor.apvts, "crossfaderX", auditionCrossfaderSlider_);
  auditionDensityAttachment_ = std::make_unique<SliderAttachment>(processor.apvts, "density", auditionDensitySlider_);
  baseSwingAttachment_ = std::make_unique<SliderAttachment>(processor.apvts, "baseSwing", baseSwingSlider_);
  baseLaybackAttachment_ = std::make_unique<SliderAttachment>(processor.apvts, "baseLaybackMs", baseLaybackSlider_);
  baseHumanizeAttachment_ = std::make_unique<SliderAttachment>(processor.apvts, "baseHumanizeMs", baseHumanizeSlider_);
  baseAccentAttachment_ = std::make_unique<SliderAttachment>(processor.apvts, "baseAccent", baseAccentSlider_);
  compoundSwingAttachment_ = std::make_unique<SliderAttachment>(processor.apvts, "compoundSwing", compoundSwingSlider_);
  compoundLaybackAttachment_ =
      std::make_unique<SliderAttachment>(processor.apvts, "compoundLaybackMs", compoundLaybackSlider_);
  compoundHumanizeAttachment_ =
      std::make_unique<SliderAttachment>(processor.apvts, "compoundHumanizeMs", compoundHumanizeSlider_);
  compoundAccentAttachment_ =
      std::make_unique<SliderAttachment>(processor.apvts, "compoundAccent", compoundAccentSlider_);

  wireUiCallbacks();

  presetDirectory_ = defaultPresetDirectory();
  createFactoryPresetsIfNeeded(presetDirectory_);
  refreshPresetList();

  lastBaseSteps_ = stepsFromChoiceIndex(static_cast<int>(std::round(processor.apvts.getRawParameterValue("baseSteps")->load())));
  lastCompoundSteps_ =
      stepsFromChoiceIndex(static_cast<int>(std::round(processor.apvts.getRawParameterValue("compoundSteps")->load())));

  baseSequencer_.setStepCount(lastBaseSteps_);
  compoundSequencer_.setStepCount(lastCompoundSteps_);

  const auto baseActive = DrumStepSequencerComponent::maskForSteps(lastBaseSteps_);
  const auto compoundActive = DrumStepSequencerComponent::maskForSteps(lastCompoundSteps_);

  for (int lane = 0; lane < PolyPhaseBlenderAudioProcessor::kNumInstruments; ++lane)
  {
    lastBaseLaneMasks_[static_cast<size_t>(lane)] = processor.getBaseLaneMask(lane) & baseActive;
    lastBaseLaneAccentMasks_[static_cast<size_t>(lane)] =
        processor.getBaseLaneAccentMask(lane) & lastBaseLaneMasks_[static_cast<size_t>(lane)];
    baseSequencer_.setLaneMask(lane, lastBaseLaneMasks_[static_cast<size_t>(lane)]);
    baseSequencer_.setLaneAccentMask(lane, lastBaseLaneAccentMasks_[static_cast<size_t>(lane)]);

    lastCompoundLaneMasks_[static_cast<size_t>(lane)] = processor.getCompoundLaneMask(lane) & compoundActive;
    lastCompoundLaneAccentMasks_[static_cast<size_t>(lane)] =
        processor.getCompoundLaneAccentMask(lane) & lastCompoundLaneMasks_[static_cast<size_t>(lane)];
    compoundSequencer_.setLaneMask(lane, lastCompoundLaneMasks_[static_cast<size_t>(lane)]);
    compoundSequencer_.setLaneAccentMask(lane, lastCompoundLaneAccentMasks_[static_cast<size_t>(lane)]);
  }

	  for (auto* c : {static_cast<juce::Component*>(&presetBox_),
	                 static_cast<juce::Component*>(&auditionCrossfaderSlider_),
	                 static_cast<juce::Component*>(&auditionDensitySlider_),
	                 static_cast<juce::Component*>(&baseStepsBox_),
	                 static_cast<juce::Component*>(&baseGeneratorControls_.genreBox),
	                 static_cast<juce::Component*>(&baseGeneratorControls_.generateButton),
	                 static_cast<juce::Component*>(&baseSwingSlider_),
	                 static_cast<juce::Component*>(&baseLaybackSlider_),
	                 static_cast<juce::Component*>(&baseHumanizeSlider_),
	                 static_cast<juce::Component*>(&baseAccentSlider_),
	                 static_cast<juce::Component*>(&compoundStepsBox_),
	                 static_cast<juce::Component*>(&compoundGeneratorControls_.genreBox),
	                 static_cast<juce::Component*>(&compoundGeneratorControls_.generateButton),
	                 static_cast<juce::Component*>(&compoundSwingSlider_),
	                 static_cast<juce::Component*>(&compoundLaybackSlider_),
	                 static_cast<juce::Component*>(&compoundHumanizeSlider_),
	                 static_cast<juce::Component*>(&compoundAccentSlider_)})
  {
    c->addKeyListener(this);
  }

  clearUndoHistory();
  lastUndoSnapshot_ = captureCurrentPresetSnapshot(false);
  hasLastUndoSnapshot_ = true;

  startTimerHz(30);
}

EditTabComponent::~EditTabComponent() = default;

void EditTabComponent::paint(juce::Graphics& g)
{
  g.fillAll(UiLookAndFeel::colBg());
}

void EditTabComponent::resized()
{
  auto bounds = getLocalBounds().reduced(16);

  // Header area for cross-layer operations
  {
    auto topRow = bounds.removeFromTop(44);
    copyBaseToCompoundButton_.setBounds(topRow.removeFromLeft(220).reduced(0, 6));
    topRow.removeFromLeft(10);
    copyCompoundToBaseButton_.setBounds(topRow.removeFromLeft(220).reduced(0, 6));
    topRow.removeFromLeft(10);

    // Mini performance strip (audition): Crossfader + Density
    auditionCrossfaderPill_.setBounds(topRow.removeFromLeft(280).reduced(0, 4));
    topRow.removeFromLeft(10);
    auditionDensityPill_.setBounds(topRow.reduced(0, 4));
  }

  bounds.removeFromTop(10);

  // Preset row: pattern presets
  {
    auto row = bounds.removeFromTop(44);
    presetPill_.setBounds(row.removeFromLeft(420).reduced(0, 4));
    row.removeFromLeft(10);
    presetSaveButton_.setBounds(row.removeFromLeft(64).reduced(0, 6));
    row.removeFromLeft(8);
    presetSaveAsButton_.setBounds(row.removeFromLeft(74).reduced(0, 6));
    row.removeFromLeft(8);
    presetDeleteButton_.setBounds(row.removeFromLeft(64).reduced(0, 6));
    row.removeFromLeft(8);
    presetActionsButton_.setBounds(row.removeFromLeft(44).reduced(0, 6));
    row.removeFromLeft(8);
    undoButton_.setBounds(row.removeFromLeft(74).reduced(0, 6));
    row.removeFromLeft(8);
    redoButton_.setBounds(row.removeFromLeft(74).reduced(0, 6));
  }

  bounds.removeFromTop(10);

  const int gap = 12;
  const int sectionH = (bounds.getHeight() - gap) / 2;

  auto baseSection = bounds.removeFromTop(sectionH);
  bounds.removeFromTop(gap);
  auto compoundSection = bounds;

	  auto layoutSequencerSection = [&](juce::Rectangle<int>& section,
	                                    juce::Label& label,
	                                    LabeledPillComponent& stepsPill,
	                                    LabeledPillComponent& generatorPill,
	                                    LabeledPillComponent& swingPill,
	                                    LabeledPillComponent& laybackPill,
	                                    LabeledPillComponent& humanizePill,
	                                    LabeledPillComponent& accentPill,
	                                    DrumStepSequencerComponent& sequencer,
                                    juce::TextButton& clearButton,
                                    juce::TextButton& shiftLeftButton,
                                    juce::TextButton& shiftRightButton)
	  {
	    auto header = section.removeFromTop(36);

	    label.setBounds(header.removeFromLeft(200));
	    header.removeFromLeft(8);

	    stepsPill.setBounds(header.removeFromLeft(140).reduced(0, 4));
	    header.removeFromLeft(8);

	    auto btnArea = header;
	    shiftLeftButton.setBounds(btnArea.removeFromRight(100).reduced(0, 2));
	    btnArea.removeFromRight(8);
	    shiftRightButton.setBounds(btnArea.removeFromRight(100).reduced(0, 2));
	    btnArea.removeFromRight(8);
	    clearButton.setBounds(btnArea.removeFromRight(78).reduced(0, 2));
	    btnArea.removeFromRight(8);

	    generatorPill.setBounds(btnArea.reduced(0, 4));

    section.removeFromTop(8);

    auto groove = section.removeFromTop(44);
    const int grooveGap = 10;
    const int pillW = (groove.getWidth() - (grooveGap * 3)) / 4;
    swingPill.setBounds(groove.removeFromLeft(pillW).reduced(0, 4));
    groove.removeFromLeft(grooveGap);
    laybackPill.setBounds(groove.removeFromLeft(pillW).reduced(0, 4));
    groove.removeFromLeft(grooveGap);
    humanizePill.setBounds(groove.removeFromLeft(pillW).reduced(0, 4));
    groove.removeFromLeft(grooveGap);
    accentPill.setBounds(groove.removeFromLeft(pillW).reduced(0, 4));

    section.removeFromTop(8);
    sequencer.setBounds(section);
  };

	  layoutSequencerSection(baseSection,
	                         baseLabel_,
	                         baseStepsPill_,
	                         baseGeneratorPill_,
	                         baseSwingPill_,
	                         baseLaybackPill_,
	                         baseHumanizePill_,
	                         baseAccentPill_,
	                         baseSequencer_,
                         baseClearButton_,
                         baseShiftLeftButton_,
                         baseShiftRightButton_);

	  layoutSequencerSection(compoundSection,
	                         compoundLabel_,
	                         compoundStepsPill_,
	                         compoundGeneratorPill_,
	                         compoundSwingPill_,
	                         compoundLaybackPill_,
	                         compoundHumanizePill_,
	                         compoundAccentPill_,
	                         compoundSequencer_,
                         compoundClearButton_,
                         compoundShiftLeftButton_,
                         compoundShiftRightButton_);
}

void EditTabComponent::timerCallback()
{
  syncFromProcessorIfChanged();

  const auto snap = processor.getUiTransportSnapshot();
  baseSequencer_.setPlayheadStep(snap.baseStepIndex);
  compoundSequencer_.setPlayheadStep(snap.compoundStepIndex);

  updatePresetDirtyState();
  lastUndoSnapshot_ = captureCurrentPresetSnapshot(false);
  hasLastUndoSnapshot_ = true;
}

bool EditTabComponent::keyPressed(const juce::KeyPress& key)
{
  return keyPressed(key, this);
}

bool EditTabComponent::keyPressed(const juce::KeyPress& key, juce::Component*)
{
  const auto mods = key.getModifiers();
  const bool cmdOrCtrl = mods.isCommandDown() || mods.isCtrlDown();
  if (!cmdOrCtrl)
    return false;

  const int code = key.getKeyCode();
  if (code == 'z' || code == 'Z')
  {
    if (mods.isShiftDown())
      redo();
    else
      undo();
    return true;
  }

  if (code == 'y' || code == 'Y')
  {
    redo();
    return true;
  }

  return false;
}

EditTabComponent::PresetSnapshot EditTabComponent::captureCurrentPresetSnapshot(bool maskToStepCounts) const
{
  PresetSnapshot snapshot;
  snapshot.baseSteps =
      stepsFromChoiceIndex(static_cast<int>(std::round(processor.apvts.getRawParameterValue("baseSteps")->load())));
  snapshot.compoundSteps =
      stepsFromChoiceIndex(static_cast<int>(std::round(processor.apvts.getRawParameterValue("compoundSteps")->load())));

  snapshot.baseSwingPermille =
      static_cast<int>(std::lround(processor.apvts.getRawParameterValue("baseSwing")->load() * 1000.0f));
  snapshot.compoundSwingPermille =
      static_cast<int>(std::lround(processor.apvts.getRawParameterValue("compoundSwing")->load() * 1000.0f));

  snapshot.baseLaybackTenthMs =
      static_cast<int>(std::lround(processor.apvts.getRawParameterValue("baseLaybackMs")->load() * 10.0f));
  snapshot.compoundLaybackTenthMs =
      static_cast<int>(std::lround(processor.apvts.getRawParameterValue("compoundLaybackMs")->load() * 10.0f));

  snapshot.baseHumanizeTenthMs =
      static_cast<int>(std::lround(processor.apvts.getRawParameterValue("baseHumanizeMs")->load() * 10.0f));
  snapshot.compoundHumanizeTenthMs =
      static_cast<int>(std::lround(processor.apvts.getRawParameterValue("compoundHumanizeMs")->load() * 10.0f));

  snapshot.baseAccentPermille =
      static_cast<int>(std::lround(processor.apvts.getRawParameterValue("baseAccent")->load() * 1000.0f));
  snapshot.compoundAccentPermille =
      static_cast<int>(std::lround(processor.apvts.getRawParameterValue("compoundAccent")->load() * 1000.0f));

  const auto fullMask = DrumStepSequencerComponent::maskForSteps(24);
  const auto baseActive = DrumStepSequencerComponent::maskForSteps(snapshot.baseSteps);
  const auto compoundActive = DrumStepSequencerComponent::maskForSteps(snapshot.compoundSteps);

  for (int lane = 0; lane < PolyPhaseBlenderAudioProcessor::kNumInstruments; ++lane)
  {
    const auto laneIndex = static_cast<size_t>(lane);
    const auto baseMask = processor.getBaseLaneMask(lane) & fullMask;
    const auto compoundMask = processor.getCompoundLaneMask(lane) & fullMask;
    const auto baseAccentMask = processor.getBaseLaneAccentMask(lane) & baseMask;
    const auto compoundAccentMask = processor.getCompoundLaneAccentMask(lane) & compoundMask;

    snapshot.baseMasks[laneIndex] = maskToStepCounts ? (baseMask & baseActive) : baseMask;
    snapshot.compoundMasks[laneIndex] = maskToStepCounts ? (compoundMask & compoundActive) : compoundMask;
    snapshot.baseAccentMasks[laneIndex] = maskToStepCounts ? (baseAccentMask & baseActive) : baseAccentMask;
    snapshot.compoundAccentMasks[laneIndex] = maskToStepCounts ? (compoundAccentMask & compoundActive) : compoundAccentMask;
  }

  return snapshot;
}

void EditTabComponent::setLoadedPresetSnapshotFromCurrentState()
{
  loadedPresetSnapshot_ = captureCurrentPresetSnapshot(true);
  hasLoadedPresetSnapshot_ = true;
  presetDirty_ = false;
  presetPill_.setLabelText("Preset");
}

void EditTabComponent::updatePresetDirtyState()
{
  const bool canTrack = hasLoadedPresetSnapshot_ && currentPresetFile_.existsAsFile();
  if (!canTrack)
  {
    if (presetDirty_)
    {
      presetDirty_ = false;
      presetPill_.setLabelText("Preset");
    }
    return;
  }

  const auto current = captureCurrentPresetSnapshot(true);

  bool dirty = false;
  dirty |= (current.baseSteps != loadedPresetSnapshot_.baseSteps);
  dirty |= (current.compoundSteps != loadedPresetSnapshot_.compoundSteps);
  dirty |= (current.baseSwingPermille != loadedPresetSnapshot_.baseSwingPermille);
  dirty |= (current.compoundSwingPermille != loadedPresetSnapshot_.compoundSwingPermille);
  dirty |= (current.baseLaybackTenthMs != loadedPresetSnapshot_.baseLaybackTenthMs);
  dirty |= (current.compoundLaybackTenthMs != loadedPresetSnapshot_.compoundLaybackTenthMs);
  dirty |= (current.baseHumanizeTenthMs != loadedPresetSnapshot_.baseHumanizeTenthMs);
  dirty |= (current.compoundHumanizeTenthMs != loadedPresetSnapshot_.compoundHumanizeTenthMs);
  dirty |= (current.baseAccentPermille != loadedPresetSnapshot_.baseAccentPermille);
  dirty |= (current.compoundAccentPermille != loadedPresetSnapshot_.compoundAccentPermille);

  for (int lane = 0; lane < PolyPhaseBlenderAudioProcessor::kNumInstruments && !dirty; ++lane)
  {
    const auto laneIndex = static_cast<size_t>(lane);
    dirty |= (current.baseMasks[laneIndex] != loadedPresetSnapshot_.baseMasks[laneIndex]);
    dirty |= (current.compoundMasks[laneIndex] != loadedPresetSnapshot_.compoundMasks[laneIndex]);
    dirty |= (current.baseAccentMasks[laneIndex] != loadedPresetSnapshot_.baseAccentMasks[laneIndex]);
    dirty |= (current.compoundAccentMasks[laneIndex] != loadedPresetSnapshot_.compoundAccentMasks[laneIndex]);
  }

  if (dirty != presetDirty_)
  {
    presetDirty_ = dirty;
    presetPill_.setLabelText(presetDirty_ ? "Preset*" : "Preset");
  }
}

void EditTabComponent::beginUndoGesture()
{
  if (undoTrackingSuspended_ || undoGestureActive_)
    return;

  undoGestureStartSnapshot_ = captureCurrentPresetSnapshot(false);
  undoGestureActive_ = true;
}

void EditTabComponent::endUndoGesture()
{
  if (undoTrackingSuspended_ || !undoGestureActive_)
    return;

  undoGestureActive_ = false;
  pushUndoSnapshotIfChanged(undoGestureStartSnapshot_);
}

void EditTabComponent::pushUndoSnapshotIfChanged(const PresetSnapshot& before)
{
  if (undoTrackingSuspended_)
    return;

  const auto after = captureCurrentPresetSnapshot(false);
  hasLastUndoSnapshot_ = true;
  lastUndoSnapshot_ = after;

  if (after == before)
    return;

  undoStack_.push_back(before);
  if (undoStack_.size() > kMaxUndoSteps)
    undoStack_.erase(undoStack_.begin());

  redoStack_.clear();
  updateUndoRedoButtons();
}

void EditTabComponent::applySnapshotToCurrentState(const PresetSnapshot& snapshot)
{
  undoTrackingSuspended_ = true;

  if (auto* param = processor.apvts.getParameter("baseSteps"))
    param->setValueNotifyingHost(param->convertTo0to1(static_cast<float>(choiceIndexFromSteps(snapshot.baseSteps))));
  if (auto* param = processor.apvts.getParameter("compoundSteps"))
    param->setValueNotifyingHost(param->convertTo0to1(static_cast<float>(choiceIndexFromSteps(snapshot.compoundSteps))));

  if (auto* param = processor.apvts.getParameter("baseSwing"))
    param->setValueNotifyingHost(param->convertTo0to1(static_cast<float>(snapshot.baseSwingPermille) / 1000.0f));
  if (auto* param = processor.apvts.getParameter("compoundSwing"))
    param->setValueNotifyingHost(param->convertTo0to1(static_cast<float>(snapshot.compoundSwingPermille) / 1000.0f));
  if (auto* param = processor.apvts.getParameter("baseLaybackMs"))
    param->setValueNotifyingHost(param->convertTo0to1(static_cast<float>(snapshot.baseLaybackTenthMs) / 10.0f));
  if (auto* param = processor.apvts.getParameter("compoundLaybackMs"))
    param->setValueNotifyingHost(param->convertTo0to1(static_cast<float>(snapshot.compoundLaybackTenthMs) / 10.0f));
  if (auto* param = processor.apvts.getParameter("baseHumanizeMs"))
    param->setValueNotifyingHost(param->convertTo0to1(static_cast<float>(snapshot.baseHumanizeTenthMs) / 10.0f));
  if (auto* param = processor.apvts.getParameter("compoundHumanizeMs"))
    param->setValueNotifyingHost(param->convertTo0to1(static_cast<float>(snapshot.compoundHumanizeTenthMs) / 10.0f));
  if (auto* param = processor.apvts.getParameter("baseAccent"))
    param->setValueNotifyingHost(param->convertTo0to1(static_cast<float>(snapshot.baseAccentPermille) / 1000.0f));
  if (auto* param = processor.apvts.getParameter("compoundAccent"))
    param->setValueNotifyingHost(param->convertTo0to1(static_cast<float>(snapshot.compoundAccentPermille) / 1000.0f));

  lastBaseSteps_ = snapshot.baseSteps;
  lastCompoundSteps_ = snapshot.compoundSteps;
  baseSequencer_.setStepCount(lastBaseSteps_);
  compoundSequencer_.setStepCount(lastCompoundSteps_);

  const auto fullMask = DrumStepSequencerComponent::maskForSteps(24);
  const auto baseActive = DrumStepSequencerComponent::maskForSteps(lastBaseSteps_);
  const auto compoundActive = DrumStepSequencerComponent::maskForSteps(lastCompoundSteps_);

  for (int lane = 0; lane < PolyPhaseBlenderAudioProcessor::kNumInstruments; ++lane)
  {
    const auto laneIndex = static_cast<size_t>(lane);
    const auto baseMask = (snapshot.baseMasks[laneIndex] | snapshot.baseAccentMasks[laneIndex]) & fullMask;
    const auto compoundMask = (snapshot.compoundMasks[laneIndex] | snapshot.compoundAccentMasks[laneIndex]) & fullMask;
    const auto baseAccentMask = snapshot.baseAccentMasks[laneIndex] & baseMask & fullMask;
    const auto compoundAccentMask = snapshot.compoundAccentMasks[laneIndex] & compoundMask & fullMask;

    processor.setBaseLaneMask(lane, baseMask);
    processor.setCompoundLaneMask(lane, compoundMask);
    processor.setBaseLaneAccentMask(lane, baseAccentMask);
    processor.setCompoundLaneAccentMask(lane, compoundAccentMask);

    lastBaseLaneMasks_[laneIndex] = baseMask & baseActive;
    lastBaseLaneAccentMasks_[laneIndex] = baseAccentMask & baseActive;
    baseSequencer_.setLaneMask(lane, lastBaseLaneMasks_[laneIndex]);
    baseSequencer_.setLaneAccentMask(lane, lastBaseLaneAccentMasks_[laneIndex]);

    lastCompoundLaneMasks_[laneIndex] = compoundMask & compoundActive;
    lastCompoundLaneAccentMasks_[laneIndex] = compoundAccentMask & compoundActive;
    compoundSequencer_.setLaneMask(lane, lastCompoundLaneMasks_[laneIndex]);
    compoundSequencer_.setLaneAccentMask(lane, lastCompoundLaneAccentMasks_[laneIndex]);
  }

  undoTrackingSuspended_ = false;
  undoGestureActive_ = false;

  lastUndoSnapshot_ = captureCurrentPresetSnapshot(false);
  hasLastUndoSnapshot_ = true;

  updateUndoRedoButtons();
  updatePresetDirtyState();
}

void EditTabComponent::undo()
{
  if (undoStack_.empty())
    return;

  if (undoGestureActive_)
    endUndoGesture();

  const auto current = captureCurrentPresetSnapshot(false);
  redoStack_.push_back(current);
  if (redoStack_.size() > kMaxUndoSteps)
    redoStack_.erase(redoStack_.begin());

  const auto target = undoStack_.back();
  undoStack_.pop_back();
  applySnapshotToCurrentState(target);
}

void EditTabComponent::redo()
{
  if (redoStack_.empty())
    return;

  if (undoGestureActive_)
    endUndoGesture();

  const auto current = captureCurrentPresetSnapshot(false);
  undoStack_.push_back(current);
  if (undoStack_.size() > kMaxUndoSteps)
    undoStack_.erase(undoStack_.begin());

  const auto target = redoStack_.back();
  redoStack_.pop_back();
  applySnapshotToCurrentState(target);
}

void EditTabComponent::clearUndoHistory()
{
  undoGestureActive_ = false;
  undoStack_.clear();
  redoStack_.clear();
  updateUndoRedoButtons();
}

void EditTabComponent::updateUndoRedoButtons()
{
  undoButton_.setEnabled(!undoStack_.empty());
  redoButton_.setEnabled(!redoStack_.empty());
}

void EditTabComponent::refreshPresetList()
{
  presetUiUpdating_ = true;
  presetBox_.clear(juce::dontSendNotification);
  presetFiles_.clear();

  if (!presetDirectory_.exists())
    presetDirectory_.createDirectory();

  juce::Array<juce::File> files;
  presetDirectory_.findChildFiles(files, juce::File::findFiles, false, "*" + juce::String(kPresetExtension));

  presetFiles_.reserve(static_cast<size_t>(files.size()));
  for (int i = 0; i < files.size(); ++i)
    presetFiles_.push_back(files.getReference(i));

  std::sort(presetFiles_.begin(), presetFiles_.end(), [](const juce::File& a, const juce::File& b) {
    return a.getFileNameWithoutExtension().compareIgnoreCase(b.getFileNameWithoutExtension()) < 0;
  });

  for (size_t i = 0; i < presetFiles_.size(); ++i)
    presetBox_.addItem(presetFiles_[i].getFileNameWithoutExtension(), static_cast<int>(i) + 1);

  int selectId = 0;
  if (currentPresetFile_.existsAsFile())
  {
    for (size_t i = 0; i < presetFiles_.size(); ++i)
    {
      if (presetFiles_[i] == currentPresetFile_)
      {
        selectId = static_cast<int>(i) + 1;
        break;
      }
    }
  }

  presetBox_.setSelectedId(selectId, juce::dontSendNotification);
  presetDeleteButton_.setEnabled(currentPresetFile_.existsAsFile());
  presetUiUpdating_ = false;
}

void EditTabComponent::applyPresetFromFile(const juce::File& file)
{
  juce::ScopedValueSetter<bool> suspendUndo(undoTrackingSuspended_, true);
  undoGestureActive_ = false;

  auto xml = juce::parseXML(file);
  if (xml == nullptr)
  {
    juce::AlertWindow::showMessageBoxAsync(juce::AlertWindow::WarningIcon, "Preset Load Failed", "Invalid preset file.");
    return;
  }

  const auto preset = juce::ValueTree::fromXml(*xml);
  const auto presetValidationError = validatePresetTree(preset);
  if (presetValidationError.isNotEmpty())
  {
    juce::AlertWindow::showMessageBoxAsync(
        juce::AlertWindow::WarningIcon, "Preset Load Failed", presetValidationError);
    return;
  }

  const int baseSteps = static_cast<int>(preset.getProperty("baseSteps", 16));
  const int compoundSteps = static_cast<int>(preset.getProperty("compoundSteps", 24));

  const float baseSwing = juce::jlimit(0.0f, 1.0f, static_cast<float>(static_cast<double>(preset.getProperty("baseSwing", 0.0))));
  const float compoundSwing =
      juce::jlimit(0.0f, 1.0f, static_cast<float>(static_cast<double>(preset.getProperty("compoundSwing", 0.0))));
  const float baseLaybackMs =
      juce::jlimit(0.0f, 60.0f, static_cast<float>(static_cast<double>(preset.getProperty("baseLaybackMs", 0.0))));
  const float compoundLaybackMs =
      juce::jlimit(0.0f, 60.0f, static_cast<float>(static_cast<double>(preset.getProperty("compoundLaybackMs", 0.0))));
  const float baseHumanizeMs =
      juce::jlimit(0.0f, 40.0f, static_cast<float>(static_cast<double>(preset.getProperty("baseHumanizeMs", 0.0))));
  const float compoundHumanizeMs =
      juce::jlimit(0.0f, 40.0f, static_cast<float>(static_cast<double>(preset.getProperty("compoundHumanizeMs", 0.0))));
  const auto* baseAccentParam = processor.apvts.getRawParameterValue("baseAccent");
  const auto* compoundAccentParam = processor.apvts.getRawParameterValue("compoundAccent");
  const float baseAccentDefault = (baseAccentParam != nullptr) ? baseAccentParam->load() : 0.50f;
  const float compoundAccentDefault = (compoundAccentParam != nullptr) ? compoundAccentParam->load() : 0.50f;
  const float baseAccent =
      juce::jlimit(0.0f, 1.0f, static_cast<float>(static_cast<double>(preset.getProperty("baseAccent", static_cast<double>(baseAccentDefault)))));
  const float compoundAccent = juce::jlimit(
      0.0f,
      1.0f,
      static_cast<float>(static_cast<double>(preset.getProperty("compoundAccent", static_cast<double>(compoundAccentDefault)))));

  if (auto* param = processor.apvts.getParameter("baseSteps"))
    param->setValueNotifyingHost(param->convertTo0to1(static_cast<float>(choiceIndexFromSteps(baseSteps))));
  if (auto* param = processor.apvts.getParameter("compoundSteps"))
    param->setValueNotifyingHost(param->convertTo0to1(static_cast<float>(choiceIndexFromSteps(compoundSteps))));

  if (auto* param = processor.apvts.getParameter("baseSwing"))
    param->setValueNotifyingHost(param->convertTo0to1(baseSwing));
  if (auto* param = processor.apvts.getParameter("compoundSwing"))
    param->setValueNotifyingHost(param->convertTo0to1(compoundSwing));
  if (auto* param = processor.apvts.getParameter("baseLaybackMs"))
    param->setValueNotifyingHost(param->convertTo0to1(baseLaybackMs));
  if (auto* param = processor.apvts.getParameter("compoundLaybackMs"))
    param->setValueNotifyingHost(param->convertTo0to1(compoundLaybackMs));
  if (auto* param = processor.apvts.getParameter("baseHumanizeMs"))
    param->setValueNotifyingHost(param->convertTo0to1(baseHumanizeMs));
  if (auto* param = processor.apvts.getParameter("compoundHumanizeMs"))
    param->setValueNotifyingHost(param->convertTo0to1(compoundHumanizeMs));
  if (auto* param = processor.apvts.getParameter("baseAccent"))
    param->setValueNotifyingHost(param->convertTo0to1(baseAccent));
  if (auto* param = processor.apvts.getParameter("compoundAccent"))
    param->setValueNotifyingHost(param->convertTo0to1(compoundAccent));

  lastBaseSteps_ = baseSteps;
  lastCompoundSteps_ = compoundSteps;
  baseSequencer_.setStepCount(baseSteps);
  compoundSequencer_.setStepCount(compoundSteps);

  const auto baseActive = DrumStepSequencerComponent::maskForSteps(baseSteps);
  const auto compActive = DrumStepSequencerComponent::maskForSteps(compoundSteps);

  for (int lane = 0; lane < PolyPhaseBlenderAudioProcessor::kNumInstruments; ++lane)
  {
    const auto laneIndex = static_cast<size_t>(lane);
    const auto baseKey = juce::String("baseLane") + juce::String(lane);
    const auto baseAccentKey = juce::String("baseAccentLane") + juce::String(lane);
    const auto compKey = juce::String("compoundLane") + juce::String(lane);
    const auto compAccentKey = juce::String("compoundAccentLane") + juce::String(lane);

    const auto baseAccentMaskRaw =
        static_cast<uint32_t>(static_cast<int>(preset.getProperty(juce::Identifier(baseAccentKey), 0))) & baseActive;
    const auto compAccentMaskRaw =
        static_cast<uint32_t>(static_cast<int>(preset.getProperty(juce::Identifier(compAccentKey), 0))) & compActive;
    const auto baseMask =
        (static_cast<uint32_t>(static_cast<int>(preset.getProperty(juce::Identifier(baseKey), 0))) | baseAccentMaskRaw) & baseActive;
    const auto compMask =
        (static_cast<uint32_t>(static_cast<int>(preset.getProperty(juce::Identifier(compKey), 0))) | compAccentMaskRaw) & compActive;

    lastBaseLaneMasks_[laneIndex] = baseMask;
    processor.setBaseLaneMask(lane, baseMask);
    baseSequencer_.setLaneMask(lane, baseMask);

    lastBaseLaneAccentMasks_[laneIndex] = baseAccentMaskRaw & baseMask;
    processor.setBaseLaneAccentMask(lane, lastBaseLaneAccentMasks_[laneIndex]);
    baseSequencer_.setLaneAccentMask(lane, lastBaseLaneAccentMasks_[laneIndex]);

    lastCompoundLaneMasks_[laneIndex] = compMask;
    processor.setCompoundLaneMask(lane, compMask);
    compoundSequencer_.setLaneMask(lane, compMask);

    lastCompoundLaneAccentMasks_[laneIndex] = compAccentMaskRaw & compMask;
    processor.setCompoundLaneAccentMask(lane, lastCompoundLaneAccentMasks_[laneIndex]);
    compoundSequencer_.setLaneAccentMask(lane, lastCompoundLaneAccentMasks_[laneIndex]);
  }

  setLoadedPresetSnapshotFromCurrentState();
  clearUndoHistory();
  lastUndoSnapshot_ = captureCurrentPresetSnapshot(false);
  hasLastUndoSnapshot_ = true;
}

void EditTabComponent::savePresetToFile(const juce::File& file, const juce::String& presetName)
{
  PresetLaneMasks base{};
  PresetLaneMasks baseAccents{};
  PresetLaneMasks compound{};
  PresetLaneMasks compoundAccents{};
  for (int lane = 0; lane < PolyPhaseBlenderAudioProcessor::kNumInstruments; ++lane)
  {
    base[static_cast<size_t>(lane)] = processor.getBaseLaneMask(lane);
    baseAccents[static_cast<size_t>(lane)] = processor.getBaseLaneAccentMask(lane);
    compound[static_cast<size_t>(lane)] = processor.getCompoundLaneMask(lane);
    compoundAccents[static_cast<size_t>(lane)] = processor.getCompoundLaneAccentMask(lane);
  }

  const int baseSteps =
      stepsFromChoiceIndex(static_cast<int>(std::round(processor.apvts.getRawParameterValue("baseSteps")->load())));
  const int compoundSteps =
      stepsFromChoiceIndex(static_cast<int>(std::round(processor.apvts.getRawParameterValue("compoundSteps")->load())));

  const float baseSwing = processor.apvts.getRawParameterValue("baseSwing")->load();
  const float baseLaybackMs = processor.apvts.getRawParameterValue("baseLaybackMs")->load();
  const float baseAccent = processor.apvts.getRawParameterValue("baseAccent")->load();
  const float compoundSwing = processor.apvts.getRawParameterValue("compoundSwing")->load();
  const float compoundLaybackMs = processor.apvts.getRawParameterValue("compoundLaybackMs")->load();
  const float compoundAccent = processor.apvts.getRawParameterValue("compoundAccent")->load();
  const float baseHumanizeMs = processor.apvts.getRawParameterValue("baseHumanizeMs")->load();
  const float compoundHumanizeMs = processor.apvts.getRawParameterValue("compoundHumanizeMs")->load();

  const auto preset = makePresetTree(presetName,
                                     baseSteps,
                                     compoundSteps,
                                     base,
                                     baseAccents,
                                     compound,
                                     compoundAccents,
                                     baseSwing,
                                     baseLaybackMs,
                                     baseAccent,
                                     compoundSwing,
                                     compoundLaybackMs,
                                     compoundAccent,
                                     baseHumanizeMs,
                                     compoundHumanizeMs);

  juce::String error;
  if (!writePresetTreeToFile(preset, file, &error))
  {
    juce::AlertWindow::showMessageBoxAsync(juce::AlertWindow::WarningIcon,
                                          "Preset Save Failed",
                                          error + "\n" + file.getFullPathName());
    return;
  }

  currentPresetFile_ = file;
  refreshPresetList();
  setLoadedPresetSnapshotFromCurrentState();
}

void EditTabComponent::savePresetAs()
{
  if (!presetDirectory_.exists())
    presetDirectory_.createDirectory();

  const auto initial = currentPresetFile_.existsAsFile() ? currentPresetFile_.getFileNameWithoutExtension() : "New Preset";

  auto* window = new juce::AlertWindow("Save Preset", "Enter a preset name:", juce::AlertWindow::NoIcon);
  window->addTextEditor("name", initial, "Name");
  window->addButton("Cancel", 0);
  window->addButton("Save", 1, juce::KeyPress(juce::KeyPress::returnKey));
  window->setEscapeKeyCancels(true);

  juce::Component::SafePointer<EditTabComponent> safeThis(this);
  juce::Component::SafePointer<juce::AlertWindow> safeWindow(window);

  window->enterModalState(
      true,
      juce::ModalCallbackFunction::create([safeThis, safeWindow](int result) mutable {
        if (safeThis == nullptr || safeWindow == nullptr || result != 1)
          return;

        const auto name = safeWindow->getTextEditor("name")->getText().trim();
        if (name.isEmpty())
          return;

        const auto legal = juce::File::createLegalFileName(name);
        const auto file = safeThis->presetDirectory_.getChildFile(legal).withFileExtension(kPresetExtension);

        if (!file.existsAsFile())
        {
          safeThis->savePresetToFile(file, name);
          return;
        }

        juce::AlertWindow::showOkCancelBox(
            juce::AlertWindow::WarningIcon,
            "Overwrite Preset?",
            "A preset with this name already exists.\n\nOverwrite it?",
            "Overwrite",
            "Cancel",
            safeThis.getComponent(),
            juce::ModalCallbackFunction::create([safeThis, file, name](int overwriteResult) mutable {
              if (safeThis == nullptr || overwriteResult != 1)
                return;
              safeThis->savePresetToFile(file, name);
            }));
      }),
      true);
}

void EditTabComponent::deleteCurrentPreset()
{
  if (!currentPresetFile_.existsAsFile())
    return;

  const auto fileToDelete = currentPresetFile_;
  const auto name = fileToDelete.getFileNameWithoutExtension();

  juce::Component::SafePointer<EditTabComponent> safeThis(this);
  juce::AlertWindow::showOkCancelBox(
      juce::AlertWindow::WarningIcon,
      "Delete Preset?",
      "Delete preset \"" + name + "\"?",
      "Delete",
      "Cancel",
      this,
      juce::ModalCallbackFunction::create([safeThis, fileToDelete](int result) mutable {
        if (safeThis == nullptr || result != 1)
          return;

        if (!fileToDelete.deleteFile())
        {
          juce::AlertWindow::showMessageBoxAsync(juce::AlertWindow::WarningIcon,
                                                "Preset Delete Failed",
                                                "Could not delete preset file:\n" + fileToDelete.getFullPathName());
          return;
        }

        if (safeThis->currentPresetFile_ == fileToDelete)
          safeThis->currentPresetFile_ = juce::File();
        safeThis->hasLoadedPresetSnapshot_ = false;
        safeThis->presetDirty_ = false;
        safeThis->presetPill_.setLabelText("Preset");
        safeThis->refreshPresetList();
      }));
}

void EditTabComponent::showPresetActionsMenu()
{
  juce::PopupMenu menu;
  menu.addItem(1, "Open Preset Folder");
  menu.addSeparator();
  menu.addItem(2, "Import Preset...");
  menu.addItem(3, "Export Preset...");
  menu.addSeparator();
  menu.addItem(4, "Import MIDI → Base...");
  menu.addItem(5, "Import MIDI → Compound...");
  menu.addSeparator();
  menu.addItem(6, "Export MIDI → Base...");
  menu.addItem(7, "Export MIDI → Compound...");
  menu.addItem(8, "Export MIDI → Both...");

  juce::Component::SafePointer<EditTabComponent> safeThis(this);
  menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&presetActionsButton_),
                     [safeThis](int result) mutable {
                       if (safeThis == nullptr || result == 0)
                         return;

                       switch (result)
                       {
                         case 1:
                           safeThis->openPresetFolder();
                           break;
                         case 2:
                           safeThis->importPresetFromDisk();
                           break;
                         case 3:
                           safeThis->exportPresetToDisk();
                           break;
                         case 4:
                           safeThis->importMidiToBaseFromDisk();
                           break;
                         case 5:
                           safeThis->importMidiToCompoundFromDisk();
                           break;
                         case 6:
                           safeThis->exportMidiBaseToDisk();
                           break;
                         case 7:
                           safeThis->exportMidiCompoundToDisk();
                           break;
                         case 8:
                           safeThis->exportMidiBothToDisk();
                           break;
                         default:
                           break;
                       }
                     });
}

void EditTabComponent::openPresetFolder()
{
  if (!presetDirectory_.exists())
    presetDirectory_.createDirectory();
  presetDirectory_.revealToUser();
}

void EditTabComponent::importPresetFromDisk()
{
  if (!presetDirectory_.exists())
    presetDirectory_.createDirectory();

  presetFileChooser_ = std::make_unique<juce::FileChooser>("Import Preset",
                                                          presetDirectory_,
                                                          "*" + juce::String(kPresetExtension));

  const auto flags = juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles;
  juce::Component::SafePointer<EditTabComponent> safeThis(this);
  presetFileChooser_->launchAsync(flags, [safeThis](const juce::FileChooser& chooser) mutable {
    if (safeThis == nullptr)
      return;

    const auto file = chooser.getResult();
    safeThis->presetFileChooser_.reset();

    if (!file.existsAsFile())
      return;

    safeThis->importPresetFile(file);
  });
}

void EditTabComponent::exportPresetToDisk()
{
  const auto suggestedName = currentPresetFile_.existsAsFile() ? currentPresetFile_.getFileNameWithoutExtension() : "Pattern";
  const auto legal = juce::File::createLegalFileName(suggestedName);
  const auto initial = juce::File::getSpecialLocation(juce::File::userDocumentsDirectory)
                           .getChildFile(legal)
                           .withFileExtension(kPresetExtension);

  presetFileChooser_ =
      std::make_unique<juce::FileChooser>("Export Preset", initial, "*" + juce::String(kPresetExtension));

  const auto flags = juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles;
  juce::Component::SafePointer<EditTabComponent> safeThis(this);
  presetFileChooser_->launchAsync(flags, [safeThis](const juce::FileChooser& chooser) mutable {
    if (safeThis == nullptr)
      return;

    auto file = chooser.getResult();
    safeThis->presetFileChooser_.reset();

    if (file == juce::File())
      return;

    safeThis->exportPresetFile(file);
  });
}

void EditTabComponent::importMidiToBaseFromDisk()
{
  const auto initialDir = juce::File::getSpecialLocation(juce::File::userDocumentsDirectory);
  presetFileChooser_ = std::make_unique<juce::FileChooser>("Import MIDI → Base", initialDir, "*.mid;*.midi");

  const auto flags = juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles;
  juce::Component::SafePointer<EditTabComponent> safeThis(this);
  presetFileChooser_->launchAsync(flags, [safeThis](const juce::FileChooser& chooser) mutable {
    if (safeThis == nullptr)
      return;

    const auto file = chooser.getResult();
    safeThis->presetFileChooser_.reset();

    if (!file.existsAsFile())
      return;

    safeThis->importMidiFileToSequencer(true /* isBase */, file);
  });
}

void EditTabComponent::importMidiToCompoundFromDisk()
{
  const auto initialDir = juce::File::getSpecialLocation(juce::File::userDocumentsDirectory);
  presetFileChooser_ = std::make_unique<juce::FileChooser>("Import MIDI → Compound", initialDir, "*.mid;*.midi");

  const auto flags = juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles;
  juce::Component::SafePointer<EditTabComponent> safeThis(this);
  presetFileChooser_->launchAsync(flags, [safeThis](const juce::FileChooser& chooser) mutable {
    if (safeThis == nullptr)
      return;

    const auto file = chooser.getResult();
    safeThis->presetFileChooser_.reset();

    if (!file.existsAsFile())
      return;

    safeThis->importMidiFileToSequencer(false /* isBase */, file);
  });
}

void EditTabComponent::exportMidiBaseToDisk()
{
  const auto suggestedName = currentPresetFile_.existsAsFile() ? currentPresetFile_.getFileNameWithoutExtension() : "Pattern";
  const auto legal = juce::File::createLegalFileName(suggestedName) + " - Base";
  const auto initial = juce::File::getSpecialLocation(juce::File::userDocumentsDirectory).getChildFile(legal).withFileExtension(kMidiExtension);

  presetFileChooser_ = std::make_unique<juce::FileChooser>("Export MIDI → Base", initial, "*.mid;*.midi");

  const auto flags = juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles;
  juce::Component::SafePointer<EditTabComponent> safeThis(this);
  presetFileChooser_->launchAsync(flags, [safeThis](const juce::FileChooser& chooser) mutable {
    if (safeThis == nullptr)
      return;

    auto file = chooser.getResult();
    safeThis->presetFileChooser_.reset();

    if (file == juce::File())
      return;

    const auto doWrite = [safeThis, file] {
      if (safeThis == nullptr)
        return;

      juce::String error;
      if (!safeThis->writeMidiFileFromCurrentState(file, true, false, &error))
      {
        juce::AlertWindow::showMessageBoxAsync(juce::AlertWindow::WarningIcon,
                                              "MIDI Export Failed",
                                              error + "\n" + file.getFullPathName());
      }
    };

    if (file.existsAsFile())
    {
      juce::AlertWindow::showOkCancelBox(juce::AlertWindow::WarningIcon,
                                        "Overwrite File?",
                                        "The file already exists:\n" + file.getFullPathName() + "\n\nOverwrite it?",
                                        "Overwrite",
                                        "Cancel",
                                        safeThis.getComponent(),
                                        juce::ModalCallbackFunction::create([safeThis, doWrite](int result) mutable {
                                          if (safeThis == nullptr || result != 1)
                                            return;
                                          doWrite();
                                        }));
      return;
    }

    doWrite();
  });
}

void EditTabComponent::exportMidiCompoundToDisk()
{
  const auto suggestedName = currentPresetFile_.existsAsFile() ? currentPresetFile_.getFileNameWithoutExtension() : "Pattern";
  const auto legal = juce::File::createLegalFileName(suggestedName) + " - Compound";
  const auto initial = juce::File::getSpecialLocation(juce::File::userDocumentsDirectory).getChildFile(legal).withFileExtension(kMidiExtension);

  presetFileChooser_ = std::make_unique<juce::FileChooser>("Export MIDI → Compound", initial, "*.mid;*.midi");

  const auto flags = juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles;
  juce::Component::SafePointer<EditTabComponent> safeThis(this);
  presetFileChooser_->launchAsync(flags, [safeThis](const juce::FileChooser& chooser) mutable {
    if (safeThis == nullptr)
      return;

    auto file = chooser.getResult();
    safeThis->presetFileChooser_.reset();

    if (file == juce::File())
      return;

    const auto doWrite = [safeThis, file] {
      if (safeThis == nullptr)
        return;

      juce::String error;
      if (!safeThis->writeMidiFileFromCurrentState(file, false, true, &error))
      {
        juce::AlertWindow::showMessageBoxAsync(juce::AlertWindow::WarningIcon,
                                              "MIDI Export Failed",
                                              error + "\n" + file.getFullPathName());
      }
    };

    if (file.existsAsFile())
    {
      juce::AlertWindow::showOkCancelBox(juce::AlertWindow::WarningIcon,
                                        "Overwrite File?",
                                        "The file already exists:\n" + file.getFullPathName() + "\n\nOverwrite it?",
                                        "Overwrite",
                                        "Cancel",
                                        safeThis.getComponent(),
                                        juce::ModalCallbackFunction::create([safeThis, doWrite](int result) mutable {
                                          if (safeThis == nullptr || result != 1)
                                            return;
                                          doWrite();
                                        }));
      return;
    }

    doWrite();
  });
}

void EditTabComponent::exportMidiBothToDisk()
{
  const auto suggestedName = currentPresetFile_.existsAsFile() ? currentPresetFile_.getFileNameWithoutExtension() : "Pattern";
  const auto legal = juce::File::createLegalFileName(suggestedName) + " - Both";
  const auto initial = juce::File::getSpecialLocation(juce::File::userDocumentsDirectory).getChildFile(legal).withFileExtension(kMidiExtension);

  presetFileChooser_ = std::make_unique<juce::FileChooser>("Export MIDI → Both", initial, "*.mid;*.midi");

  const auto flags = juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles;
  juce::Component::SafePointer<EditTabComponent> safeThis(this);
  presetFileChooser_->launchAsync(flags, [safeThis](const juce::FileChooser& chooser) mutable {
    if (safeThis == nullptr)
      return;

    auto file = chooser.getResult();
    safeThis->presetFileChooser_.reset();

    if (file == juce::File())
      return;

    const auto doWrite = [safeThis, file] {
      if (safeThis == nullptr)
        return;

      juce::String error;
      if (!safeThis->writeMidiFileFromCurrentState(file, true, true, &error))
      {
        juce::AlertWindow::showMessageBoxAsync(juce::AlertWindow::WarningIcon,
                                              "MIDI Export Failed",
                                              error + "\n" + file.getFullPathName());
      }
    };

    if (file.existsAsFile())
    {
      juce::AlertWindow::showOkCancelBox(juce::AlertWindow::WarningIcon,
                                        "Overwrite File?",
                                        "The file already exists:\n" + file.getFullPathName() + "\n\nOverwrite it?",
                                        "Overwrite",
                                        "Cancel",
                                        safeThis.getComponent(),
                                        juce::ModalCallbackFunction::create([safeThis, doWrite](int result) mutable {
                                          if (safeThis == nullptr || result != 1)
                                            return;
                                          doWrite();
                                        }));
      return;
    }

    doWrite();
  });
}

void EditTabComponent::importMidiFileToSequencer(bool isBase, const juce::File& file)
{
  auto inputStream = file.createInputStream();
  if (inputStream == nullptr || !inputStream->openedOk())
  {
    juce::AlertWindow::showMessageBoxAsync(juce::AlertWindow::WarningIcon,
                                          "MIDI Import Failed",
                                          "Could not read file:\n" + file.getFullPathName());
    return;
  }

  juce::MidiFile midi;
  if (!midi.readFrom(*inputStream))
  {
    juce::AlertWindow::showMessageBoxAsync(juce::AlertWindow::WarningIcon,
                                          "MIDI Import Failed",
                                          "Invalid MIDI file:\n" + file.getFullPathName());
    return;
  }

  const int timeFormat = static_cast<int>(midi.getTimeFormat());
  if (timeFormat <= 0)
  {
    juce::AlertWindow::showMessageBoxAsync(juce::AlertWindow::WarningIcon,
                                          "MIDI Import Failed",
                                          "SMPTE-timed MIDI files are not supported yet.");
    return;
  }

  int numerator = 4;
  int denominator = 4;
  {
    juce::MidiMessageSequence timeSigs;
    midi.findAllTimeSigEvents(timeSigs);
    if (timeSigs.getNumEvents() > 0)
      timeSigs.getEventPointer(0)->message.getTimeSignatureInfo(numerator, denominator);

    if (numerator <= 0)
      numerator = 4;
    if (denominator <= 0)
      denominator = 4;
  }

  const double barLenPpq = static_cast<double>(numerator) * (4.0 / static_cast<double>(denominator));
  const double barLenTicks = barLenPpq * static_cast<double>(timeFormat);
  if (barLenTicks <= 1.0)
  {
    juce::AlertWindow::showMessageBoxAsync(juce::AlertWindow::WarningIcon,
                                          "MIDI Import Failed",
                                          "Unsupported time signature / time format.");
    return;
  }

  struct NoteOnEvent
  {
    int noteNumber = 0;
    double tick = 0.0;
    float velocity = 0.0f;
  };

  std::vector<NoteOnEvent> noteOns;
  for (int trackIndex = 0; trackIndex < midi.getNumTracks(); ++trackIndex)
  {
    const auto* track = midi.getTrack(trackIndex);
    if (track == nullptr)
      continue;

    for (int i = 0; i < track->getNumEvents(); ++i)
    {
      const auto* event = track->getEventPointer(i);
      if (event == nullptr)
        continue;

      const auto& msg = event->message;
      if (!msg.isNoteOn())
        continue;

      const float velocity = juce::jlimit(0.0f, 1.0f, static_cast<float>(msg.getVelocity()) / 127.0f);
      noteOns.push_back(NoteOnEvent{msg.getNoteNumber(), msg.getTimeStamp(), velocity});
    }
  }

  if (noteOns.empty())
  {
    juce::AlertWindow::showMessageBoxAsync(juce::AlertWindow::InfoIcon,
                                          "MIDI Import",
                                          "No note-on events found in:\n" + file.getFullPathName());
    return;
  }

  const auto quantError = [&](int steps) -> double {
    const double stepLen = barLenTicks / static_cast<double>(steps);
    if (stepLen <= 0.0)
      return std::numeric_limits<double>::infinity();

    double total = 0.0;
    for (const auto& e : noteOns)
    {
      double pos = std::fmod(e.tick, barLenTicks);
      if (pos < 0.0)
        pos += barLenTicks;

      const double q = std::round(pos / stepLen) * stepLen;
      total += std::abs(pos - q);
    }

    return total / static_cast<double>(noteOns.size());
  };

  const int currentSteps = isBase ? baseSequencer_.getStepCount() : compoundSequencer_.getStepCount();

  const double err16 = quantError(16);
  const double err24 = quantError(24);
  const double tolerance = (barLenTicks / 24.0) * 0.05; // 5% of the smaller step

  int steps = currentSteps;
  if (std::abs(err16 - err24) > tolerance)
    steps = (err24 < err16) ? 24 : 16;

  const double stepLen = barLenTicks / static_cast<double>(steps);
  const auto activeMask = DrumStepSequencerComponent::maskForSteps(steps);

  std::array<uint32_t, PolyPhaseBlenderAudioProcessor::kNumInstruments> importedMasks{};
  std::array<uint32_t, PolyPhaseBlenderAudioProcessor::kNumInstruments> importedAccentMasks{};

  const auto outputNote = static_cast<int>(std::round(processor.apvts.getRawParameterValue("outputNote")->load()));
  std::array<float, PolyPhaseBlenderAudioProcessor::kNumInstruments> laneMinVel;
  std::array<float, PolyPhaseBlenderAudioProcessor::kNumInstruments> laneMaxVel;
  std::array<bool, PolyPhaseBlenderAudioProcessor::kNumInstruments> laneHasVel{};
  laneMinVel.fill(1.0f);
  laneMaxVel.fill(0.0f);

  bool anyMapped = false;
  for (const auto& e : noteOns)
  {
    const int lane = laneForNote(outputNote, e.noteNumber);
    if (lane < 0 || lane >= PolyPhaseBlenderAudioProcessor::kNumInstruments)
      continue;

    anyMapped = true;
    laneHasVel[static_cast<size_t>(lane)] = true;
    laneMinVel[static_cast<size_t>(lane)] = std::min(laneMinVel[static_cast<size_t>(lane)], e.velocity);
    laneMaxVel[static_cast<size_t>(lane)] = std::max(laneMaxVel[static_cast<size_t>(lane)], e.velocity);
  }

  if (!anyMapped)
  {
    juce::AlertWindow::showMessageBoxAsync(
        juce::AlertWindow::WarningIcon,
        "MIDI Import Failed",
        "No notes matched the Poly-Phase Blender drum map (relative to current Kit Root Note).\n\n"
        "Expected notes: " + juce::String(noteForLane(outputNote, 0)) + ", " + juce::String(noteForLane(outputNote, 1))
            + ", " + juce::String(noteForLane(outputNote, 2)) + ", " + juce::String(noteForLane(outputNote, 3)) + ", "
            + juce::String(noteForLane(outputNote, 4)) + ", " + juce::String(noteForLane(outputNote, 5)) + ", "
            + juce::String(noteForLane(outputNote, 6)) + ", " + juce::String(noteForLane(outputNote, 7)));
    return;
  }

  std::array<float, PolyPhaseBlenderAudioProcessor::kNumInstruments> laneAccentThreshold;
  laneAccentThreshold.fill(2.0f); // disabled by default
  for (int lane = 0; lane < PolyPhaseBlenderAudioProcessor::kNumInstruments; ++lane)
  {
    const auto laneIndex = static_cast<size_t>(lane);
    if (!laneHasVel[laneIndex])
      continue;

    const float span = laneMaxVel[laneIndex] - laneMinVel[laneIndex];
    if (span < 0.07f)
      continue;

    laneAccentThreshold[laneIndex] = laneMinVel[laneIndex] + (span * 0.75f);
  }

  for (const auto& e : noteOns)
  {
    const int lane = laneForNote(outputNote, e.noteNumber);
    if (lane < 0 || lane >= PolyPhaseBlenderAudioProcessor::kNumInstruments)
      continue;

    double pos = std::fmod(e.tick, barLenTicks);
    if (pos < 0.0)
      pos += barLenTicks;

    int stepIndex = static_cast<int>(std::lround(pos / stepLen));
    stepIndex %= steps;
    if (stepIndex < 0)
      stepIndex += steps;

    importedMasks[static_cast<size_t>(lane)] |= (1u << static_cast<uint32_t>(stepIndex));
    if (e.velocity >= laneAccentThreshold[static_cast<size_t>(lane)])
      importedAccentMasks[static_cast<size_t>(lane)] |= (1u << static_cast<uint32_t>(stepIndex));
  }

  const auto before = captureCurrentPresetSnapshot(false);

  {
    juce::ScopedValueSetter<bool> suspendUndo(undoTrackingSuspended_, true);
    undoGestureActive_ = false;

    const auto targetStepsParam = isBase ? "baseSteps" : "compoundSteps";
    if (auto* param = processor.apvts.getParameter(targetStepsParam))
      param->setValueNotifyingHost(param->convertTo0to1(static_cast<float>(choiceIndexFromSteps(steps))));

    if (isBase)
    {
      lastBaseSteps_ = steps;
      baseSequencer_.setStepCount(steps);
    }
    else
    {
      lastCompoundSteps_ = steps;
      compoundSequencer_.setStepCount(steps);
    }

    for (int lane = 0; lane < PolyPhaseBlenderAudioProcessor::kNumInstruments; ++lane)
    {
      const auto laneIndex = static_cast<size_t>(lane);
      const auto m = importedMasks[laneIndex] & activeMask;
      const auto a = importedAccentMasks[laneIndex] & m;

      if (isBase)
      {
        lastBaseLaneMasks_[laneIndex] = m;
        lastBaseLaneAccentMasks_[laneIndex] = a;
        processor.setBaseLaneMask(lane, m);
        processor.setBaseLaneAccentMask(lane, a);
        baseSequencer_.setLaneMask(lane, m);
        baseSequencer_.setLaneAccentMask(lane, a);
      }
      else
      {
        lastCompoundLaneMasks_[laneIndex] = m;
        lastCompoundLaneAccentMasks_[laneIndex] = a;
        processor.setCompoundLaneMask(lane, m);
        processor.setCompoundLaneAccentMask(lane, a);
        compoundSequencer_.setLaneMask(lane, m);
        compoundSequencer_.setLaneAccentMask(lane, a);
      }
    }
  }

  pushUndoSnapshotIfChanged(before);
}

bool EditTabComponent::writeMidiFileFromCurrentState(const juce::File& selectedFile,
                                                    bool includeBase,
                                                    bool includeCompound,
                                                    juce::String* errorOut)
{
  if (!includeBase && !includeCompound)
  {
    if (errorOut != nullptr)
      *errorOut = "No sequencers selected.";
    return false;
  }

  auto file = selectedFile;
  if (!file.hasFileExtension("mid") && !file.hasFileExtension("midi") && !file.hasFileExtension(kMidiExtension))
    file = file.withFileExtension(kMidiExtension);

  auto stream = file.createOutputStream();
  if (stream == nullptr || !stream->openedOk())
  {
    if (errorOut != nullptr)
      *errorOut = "Could not write MIDI file.";
    return false;
  }

  constexpr int kTicksPerQuarter = 960;

  auto snap = processor.getUiTransportSnapshot();
  int numerator = (snap.timeSigNumerator > 0) ? snap.timeSigNumerator : 4;
  int denominator = (snap.timeSigDenominator > 0) ? snap.timeSigDenominator : 4;
  double bpm = snap.bpm;
  if (!(bpm > 0.0))
    bpm = 120.0;

  const double barLenPpq = static_cast<double>(numerator) * (4.0 / static_cast<double>(denominator));
  const double barLenTicks = barLenPpq * static_cast<double>(kTicksPerQuarter);

  if (barLenTicks <= 1.0)
  {
    if (errorOut != nullptr)
      *errorOut = "Invalid time signature.";
    return false;
  }

  const auto outputNote = static_cast<int>(std::round(processor.apvts.getRawParameterValue("outputNote")->load()));
  const auto outputVelocity = static_cast<int>(std::round(processor.apvts.getRawParameterValue("outputVelocity")->load()));
  const float gate = juce::jlimit(0.05f, 1.0f, processor.apvts.getRawParameterValue("gate")->load());
  const float baseAccentAmount = juce::jlimit(0.0f, 1.0f, processor.apvts.getRawParameterValue("baseAccent")->load());
  const float compoundAccentAmount =
      juce::jlimit(0.0f, 1.0f, processor.apvts.getRawParameterValue("compoundAccent")->load());

  const int baseSteps =
      stepsFromChoiceIndex(static_cast<int>(std::round(processor.apvts.getRawParameterValue("baseSteps")->load())));
  const int compoundSteps =
      stepsFromChoiceIndex(static_cast<int>(std::round(processor.apvts.getRawParameterValue("compoundSteps")->load())));

  const auto buildTrack = [&](const juce::String& name,
                              int steps,
                              float accentAmount,
                              const std::function<uint32_t(int lane)>& laneMaskForLane,
                              const std::function<uint32_t(int lane)>& accentMaskForLane) -> juce::MidiMessageSequence {
    juce::MidiMessageSequence track;

    auto nameEvent = juce::MidiMessage::textMetaEvent(0x03, name);
    nameEvent.setTimeStamp(0.0);
    track.addEvent(nameEvent);

    const double stepLenTicks = barLenTicks / static_cast<double>(steps);
    const auto activeMask = DrumStepSequencerComponent::maskForSteps(steps);
    const float accent = juce::jlimit(0.0f, 1.0f, accentAmount);

    for (int lane = 0; lane < PolyPhaseBlenderAudioProcessor::kNumInstruments; ++lane)
    {
      const uint32_t mask = laneMaskForLane(lane) & activeMask;
      const uint32_t accentMask = accentMaskForLane(lane) & mask;
      if (mask == 0u)
        continue;

      const int noteNumber = noteForLane(outputNote, lane);
      const float vel = juce::jlimit(0.0f, 1.0f, static_cast<float>(outputVelocity) / 127.0f);
      const float velAccent = juce::jlimit(0.0f, 1.0f, vel + (accent * (1.0f - vel)));

      for (int step = 0; step < steps; ++step)
      {
        const uint32_t bit = 1u << static_cast<uint32_t>(step);
        if ((mask & bit) == 0u)
          continue;

        const double onTick = std::lround(static_cast<double>(step) * stepLenTicks);
        double offTick = onTick + (static_cast<double>(gate) * stepLenTicks);
        if (offTick <= onTick)
          offTick = onTick + 1.0;

        auto on = juce::MidiMessage::noteOn(1, noteNumber, ((accentMask & bit) != 0u) ? velAccent : vel);
        on.setTimeStamp(onTick);
        track.addEvent(on);

        auto off = juce::MidiMessage::noteOff(1, noteNumber);
        off.setTimeStamp(offTick);
        track.addEvent(off);
      }
    }

    track.updateMatchedPairs();
    return track;
  };

  juce::MidiMessageSequence meta;
  {
    auto nameEvent = juce::MidiMessage::textMetaEvent(0x03, "Poly-Phase Blender");
    nameEvent.setTimeStamp(0.0);
    meta.addEvent(nameEvent);

    const int usPerQuarter = static_cast<int>(std::lround(60000000.0 / bpm));
    auto tempoEvent = juce::MidiMessage::tempoMetaEvent(usPerQuarter);
    tempoEvent.setTimeStamp(0.0);
    meta.addEvent(tempoEvent);

    auto timeSigEvent = juce::MidiMessage::timeSignatureMetaEvent(numerator, denominator);
    timeSigEvent.setTimeStamp(0.0);
    meta.addEvent(timeSigEvent);
  }

  std::vector<juce::MidiMessageSequence> tracks;
  tracks.push_back(meta);

  if (includeBase)
  {
    tracks.push_back(buildTrack("Base",
                                baseSteps,
                                baseAccentAmount,
                                [this](int lane) { return processor.getBaseLaneMask(lane); },
                                [this](int lane) { return processor.getBaseLaneAccentMask(lane); }));
  }

  if (includeCompound)
  {
    tracks.push_back(buildTrack("Compound",
                                compoundSteps,
                                compoundAccentAmount,
                                [this](int lane) { return processor.getCompoundLaneMask(lane); },
                                [this](int lane) { return processor.getCompoundLaneAccentMask(lane); }));
  }

  double endTick = barLenTicks;
  for (const auto& t : tracks)
    endTick = std::max(endTick, t.getEndTime());

  const double endOfTrackTick = std::max(1.0, std::ceil(endTick) + 1.0);

  for (auto& t : tracks)
  {
    auto eot = juce::MidiMessage::endOfTrack();
    eot.setTimeStamp(endOfTrackTick);
    t.addEvent(eot);
  }

  juce::MidiFile midi;
  midi.setTicksPerQuarterNote(kTicksPerQuarter);
  for (const auto& t : tracks)
    midi.addTrack(t);

  const bool ok = midi.writeTo(*stream);
  if (!ok)
  {
    if (errorOut != nullptr)
      *errorOut = "Failed to write MIDI file.";
    return false;
  }

  return true;
}

void EditTabComponent::importPresetFile(const juce::File& file)
{
  auto xml = juce::parseXML(file);
  if (xml == nullptr)
  {
    juce::AlertWindow::showMessageBoxAsync(juce::AlertWindow::WarningIcon, "Preset Import Failed", "Invalid preset file.");
    return;
  }

  auto preset = juce::ValueTree::fromXml(*xml);
  const auto presetValidationError = validatePresetTree(preset);
  if (presetValidationError.isNotEmpty())
  {
    juce::AlertWindow::showMessageBoxAsync(juce::AlertWindow::WarningIcon,
                                          "Preset Import Failed",
                                          presetValidationError);
    return;
  }

  auto name = preset.getProperty("name").toString().trim();
  if (name.isEmpty())
    name = file.getFileNameWithoutExtension();

  const auto legal = juce::File::createLegalFileName(name);
  const auto destFile = presetDirectory_.getChildFile(legal).withFileExtension(kPresetExtension);

  const auto doWrite = [this, preset, name, destFile] {
    auto presetToWrite = preset;
    presetToWrite.setProperty("formatVersion", kPresetFormatVersion, nullptr);
    presetToWrite.setProperty("name", name, nullptr);
    presetToWrite.setProperty("savedAt", juce::Time::getCurrentTime().toISO8601(true), nullptr);

    juce::String error;
    if (!writePresetTreeToFile(presetToWrite, destFile, &error))
    {
      juce::AlertWindow::showMessageBoxAsync(juce::AlertWindow::WarningIcon,
                                            "Preset Import Failed",
                                            error + "\n" + destFile.getFullPathName());
      return;
    }

    currentPresetFile_ = destFile;
    applyPresetFromFile(destFile);
    refreshPresetList();
  };

  if (destFile.existsAsFile() && destFile != file)
  {
    juce::Component::SafePointer<EditTabComponent> safeThis(this);
    juce::AlertWindow::showOkCancelBox(
        juce::AlertWindow::WarningIcon,
        "Overwrite Preset?",
        "A preset named \"" + destFile.getFileNameWithoutExtension() + "\" already exists.\n\nOverwrite it?",
        "Overwrite",
        "Cancel",
        this,
        juce::ModalCallbackFunction::create([safeThis, doWrite](int result) mutable {
          if (safeThis == nullptr || result != 1)
            return;
          doWrite();
        }));
    return;
  }

  doWrite();
}

void EditTabComponent::exportPresetFile(const juce::File& selectedFile)
{
  auto file = selectedFile;
  if (!file.hasFileExtension(kPresetExtension))
    file = file.withFileExtension(kPresetExtension);

  const auto doWrite = [this, file] {
    PresetLaneMasks base{};
    PresetLaneMasks baseAccents{};
    PresetLaneMasks compound{};
    PresetLaneMasks compoundAccents{};
    for (int lane = 0; lane < PolyPhaseBlenderAudioProcessor::kNumInstruments; ++lane)
    {
      base[static_cast<size_t>(lane)] = processor.getBaseLaneMask(lane);
      baseAccents[static_cast<size_t>(lane)] = processor.getBaseLaneAccentMask(lane);
      compound[static_cast<size_t>(lane)] = processor.getCompoundLaneMask(lane);
      compoundAccents[static_cast<size_t>(lane)] = processor.getCompoundLaneAccentMask(lane);
    }

    const int baseSteps =
        stepsFromChoiceIndex(static_cast<int>(std::round(processor.apvts.getRawParameterValue("baseSteps")->load())));
    const int compoundSteps =
        stepsFromChoiceIndex(static_cast<int>(std::round(processor.apvts.getRawParameterValue("compoundSteps")->load())));

    const float baseSwing = processor.apvts.getRawParameterValue("baseSwing")->load();
    const float baseLaybackMs = processor.apvts.getRawParameterValue("baseLaybackMs")->load();
    const float baseAccent = processor.apvts.getRawParameterValue("baseAccent")->load();
    const float compoundSwing = processor.apvts.getRawParameterValue("compoundSwing")->load();
    const float compoundLaybackMs = processor.apvts.getRawParameterValue("compoundLaybackMs")->load();
    const float compoundAccent = processor.apvts.getRawParameterValue("compoundAccent")->load();
    const float baseHumanizeMs = processor.apvts.getRawParameterValue("baseHumanizeMs")->load();
    const float compoundHumanizeMs = processor.apvts.getRawParameterValue("compoundHumanizeMs")->load();

    const auto presetName = file.getFileNameWithoutExtension();
    const auto preset = makePresetTree(presetName,
                                       baseSteps,
                                       compoundSteps,
                                       base,
                                       baseAccents,
                                       compound,
                                       compoundAccents,
                                       baseSwing,
                                       baseLaybackMs,
                                       baseAccent,
                                       compoundSwing,
                                       compoundLaybackMs,
                                       compoundAccent,
                                       baseHumanizeMs,
                                       compoundHumanizeMs);

    juce::String error;
    if (!writePresetTreeToFile(preset, file, &error))
    {
      juce::AlertWindow::showMessageBoxAsync(juce::AlertWindow::WarningIcon,
                                            "Preset Export Failed",
                                            error + "\n" + file.getFullPathName());
    }
  };

  if (file.existsAsFile())
  {
    juce::Component::SafePointer<EditTabComponent> safeThis(this);
    juce::AlertWindow::showOkCancelBox(
        juce::AlertWindow::WarningIcon,
        "Overwrite File?",
        "The file already exists:\n" + file.getFullPathName() + "\n\nOverwrite it?",
        "Overwrite",
        "Cancel",
        this,
        juce::ModalCallbackFunction::create([safeThis, doWrite](int result) mutable {
          if (safeThis == nullptr || result != 1)
            return;
          doWrite();
        }));
    return;
  }

  doWrite();
}

void EditTabComponent::syncFromProcessorIfChanged()
{
  const int baseSteps =
      stepsFromChoiceIndex(static_cast<int>(std::round(processor.apvts.getRawParameterValue("baseSteps")->load())));
  const int compoundSteps =
      stepsFromChoiceIndex(static_cast<int>(std::round(processor.apvts.getRawParameterValue("compoundSteps")->load())));

  if (baseSteps != lastBaseSteps_)
  {
    lastBaseSteps_ = baseSteps;
    baseSequencer_.setStepCount(baseSteps);
  }

  if (compoundSteps != lastCompoundSteps_)
  {
    lastCompoundSteps_ = compoundSteps;
    compoundSequencer_.setStepCount(compoundSteps);
  }

  const auto baseActive = DrumStepSequencerComponent::maskForSteps(lastBaseSteps_);
  const auto compActive = DrumStepSequencerComponent::maskForSteps(lastCompoundSteps_);

  for (int lane = 0; lane < PolyPhaseBlenderAudioProcessor::kNumInstruments; ++lane)
  {
    const auto baseMask = processor.getBaseLaneMask(lane) & baseActive;
    const auto compMask = processor.getCompoundLaneMask(lane) & compActive;
    const auto baseAccentMask = processor.getBaseLaneAccentMask(lane) & baseMask;
    const auto compAccentMask = processor.getCompoundLaneAccentMask(lane) & compMask;

    if (baseMask != lastBaseLaneMasks_[static_cast<size_t>(lane)])
    {
      lastBaseLaneMasks_[static_cast<size_t>(lane)] = baseMask;
      baseSequencer_.setLaneMask(lane, baseMask);
    }

    if (baseAccentMask != lastBaseLaneAccentMasks_[static_cast<size_t>(lane)])
    {
      lastBaseLaneAccentMasks_[static_cast<size_t>(lane)] = baseAccentMask;
      baseSequencer_.setLaneAccentMask(lane, baseAccentMask);
    }

    if (compMask != lastCompoundLaneMasks_[static_cast<size_t>(lane)])
    {
      lastCompoundLaneMasks_[static_cast<size_t>(lane)] = compMask;
      compoundSequencer_.setLaneMask(lane, compMask);
    }

    if (compAccentMask != lastCompoundLaneAccentMasks_[static_cast<size_t>(lane)])
    {
      lastCompoundLaneAccentMasks_[static_cast<size_t>(lane)] = compAccentMask;
      compoundSequencer_.setLaneAccentMask(lane, compAccentMask);
    }
  }
}

void EditTabComponent::generatePatternForSequencer(bool isBase)
{
  const auto before = captureCurrentPresetSnapshot(false);

  auto& sequencer = isBase ? baseSequencer_ : compoundSequencer_;
  auto& controls = isBase ? baseGeneratorControls_ : compoundGeneratorControls_;

  int genreId = controls.genreBox.getSelectedId();
  if (genreId <= 0)
    genreId = 1;
  genreId = juce::jlimit(1, static_cast<int>(kGeneratorGenreLabels.size()), genreId);

  const int steps = sequencer.getStepCount();
  const auto active = DrumStepSequencerComponent::maskForSteps(steps);

  juce::Random rng{juce::Random::getSystemRandom().nextInt()};
  const auto generated = generatePatternForGenre(genreId, steps, rng);

  for (int lane = 0; lane < PolyPhaseBlenderAudioProcessor::kNumInstruments; ++lane)
  {
    const auto laneIndex = static_cast<size_t>(lane);
    const uint32_t mask = generated.masks[laneIndex] & active;
    const uint32_t accentMask = generated.accentMasks[laneIndex] & mask;

    if (isBase)
    {
      lastBaseLaneMasks_[laneIndex] = mask;
      lastBaseLaneAccentMasks_[laneIndex] = accentMask;
      processor.setBaseLaneMask(lane, mask);
      processor.setBaseLaneAccentMask(lane, accentMask);
      baseSequencer_.setLaneMask(lane, mask);
      baseSequencer_.setLaneAccentMask(lane, accentMask);
    }
    else
    {
      lastCompoundLaneMasks_[laneIndex] = mask;
      lastCompoundLaneAccentMasks_[laneIndex] = accentMask;
      processor.setCompoundLaneMask(lane, mask);
      processor.setCompoundLaneAccentMask(lane, accentMask);
      compoundSequencer_.setLaneMask(lane, mask);
      compoundSequencer_.setLaneAccentMask(lane, accentMask);
    }
  }

  pushUndoSnapshotIfChanged(before);
}

void EditTabComponent::wireUiCallbacks()
{
  presetBox_.onChange = [this] {
    if (presetUiUpdating_)
      return;

    const int id = presetBox_.getSelectedId();
    if (id <= 0 || static_cast<size_t>(id) > presetFiles_.size())
      return;

    const auto file = presetFiles_[static_cast<size_t>(id - 1)];
    currentPresetFile_ = file;
    presetDeleteButton_.setEnabled(currentPresetFile_.existsAsFile());
    applyPresetFromFile(file);
  };

  presetSaveButton_.onClick = [this] {
    if (currentPresetFile_.existsAsFile())
    {
      const auto name = currentPresetFile_.getFileNameWithoutExtension();
      savePresetToFile(currentPresetFile_, name);
      return;
    }

    savePresetAs();
  };

  presetSaveAsButton_.onClick = [this] { savePresetAs(); };
  presetDeleteButton_.onClick = [this] { deleteCurrentPreset(); };
  presetActionsButton_.onClick = [this] { showPresetActionsMenu(); };
  undoButton_.onClick = [this] { undo(); };
  redoButton_.onClick = [this] { redo(); };

  baseStepsBox_.onChange = [this] {
    if (undoTrackingSuspended_ || !hasLastUndoSnapshot_)
      return;
    pushUndoSnapshotIfChanged(lastUndoSnapshot_);
  };

  compoundStepsBox_.onChange = [this] {
    if (undoTrackingSuspended_ || !hasLastUndoSnapshot_)
      return;
    pushUndoSnapshotIfChanged(lastUndoSnapshot_);
  };

  for (auto* slider : {&baseSwingSlider_,
                       &baseLaybackSlider_,
                       &baseHumanizeSlider_,
                       &baseAccentSlider_,
                       &compoundSwingSlider_,
                       &compoundLaybackSlider_,
                       &compoundHumanizeSlider_,
                       &compoundAccentSlider_})
  {
    slider->onDragStart = [this] { beginUndoGesture(); };
    slider->onDragEnd = [this] { endUndoGesture(); };
  }

  baseSequencer_.onEditGestureStart = [this] { beginUndoGesture(); };
  baseSequencer_.onEditGestureEnd = [this] { endUndoGesture(); };
  compoundSequencer_.onEditGestureStart = [this] { beginUndoGesture(); };
  compoundSequencer_.onEditGestureEnd = [this] { endUndoGesture(); };

  baseGeneratorControls_.generateButton.onClick = [this] { generatePatternForSequencer(true /* isBase */); };
  compoundGeneratorControls_.generateButton.onClick = [this] { generatePatternForSequencer(false /* isBase */); };

  baseClearButton_.onClick = [this] {
    const auto before = captureCurrentPresetSnapshot(false);
    for (int lane = 0; lane < PolyPhaseBlenderAudioProcessor::kNumInstruments; ++lane)
    {
      lastBaseLaneMasks_[static_cast<size_t>(lane)] = 0;
      lastBaseLaneAccentMasks_[static_cast<size_t>(lane)] = 0;
      processor.setBaseLaneMask(lane, 0);
      processor.setBaseLaneAccentMask(lane, 0);
      baseSequencer_.setLaneMask(lane, 0);
      baseSequencer_.setLaneAccentMask(lane, 0);
    }
    pushUndoSnapshotIfChanged(before);
  };

  compoundClearButton_.onClick = [this] {
    const auto before = captureCurrentPresetSnapshot(false);
    for (int lane = 0; lane < PolyPhaseBlenderAudioProcessor::kNumInstruments; ++lane)
    {
      lastCompoundLaneMasks_[static_cast<size_t>(lane)] = 0;
      lastCompoundLaneAccentMasks_[static_cast<size_t>(lane)] = 0;
      processor.setCompoundLaneMask(lane, 0);
      processor.setCompoundLaneAccentMask(lane, 0);
      compoundSequencer_.setLaneMask(lane, 0);
      compoundSequencer_.setLaneAccentMask(lane, 0);
    }
    pushUndoSnapshotIfChanged(before);
  };

  baseShiftLeftButton_.onClick = [this] {
    const auto before = captureCurrentPresetSnapshot(false);
    const int steps = baseSequencer_.getStepCount();
    for (int lane = 0; lane < PolyPhaseBlenderAudioProcessor::kNumInstruments; ++lane)
    {
      const auto shifted = DrumStepSequencerComponent::rotateRight(processor.getBaseLaneMask(lane), steps);
      const auto shiftedAccent =
          DrumStepSequencerComponent::rotateRight(processor.getBaseLaneAccentMask(lane), steps) & shifted;
      lastBaseLaneMasks_[static_cast<size_t>(lane)] = shifted;
      lastBaseLaneAccentMasks_[static_cast<size_t>(lane)] = shiftedAccent;
      processor.setBaseLaneMask(lane, shifted);
      processor.setBaseLaneAccentMask(lane, shiftedAccent);
      baseSequencer_.setLaneMask(lane, shifted);
      baseSequencer_.setLaneAccentMask(lane, shiftedAccent);
    }
    pushUndoSnapshotIfChanged(before);
  };

  baseShiftRightButton_.onClick = [this] {
    const auto before = captureCurrentPresetSnapshot(false);
    const int steps = baseSequencer_.getStepCount();
    for (int lane = 0; lane < PolyPhaseBlenderAudioProcessor::kNumInstruments; ++lane)
    {
      const auto shifted = DrumStepSequencerComponent::rotateLeft(processor.getBaseLaneMask(lane), steps);
      const auto shiftedAccent =
          DrumStepSequencerComponent::rotateLeft(processor.getBaseLaneAccentMask(lane), steps) & shifted;
      lastBaseLaneMasks_[static_cast<size_t>(lane)] = shifted;
      lastBaseLaneAccentMasks_[static_cast<size_t>(lane)] = shiftedAccent;
      processor.setBaseLaneMask(lane, shifted);
      processor.setBaseLaneAccentMask(lane, shiftedAccent);
      baseSequencer_.setLaneMask(lane, shifted);
      baseSequencer_.setLaneAccentMask(lane, shiftedAccent);
    }
    pushUndoSnapshotIfChanged(before);
  };

  compoundShiftLeftButton_.onClick = [this] {
    const auto before = captureCurrentPresetSnapshot(false);
    const int steps = compoundSequencer_.getStepCount();
    for (int lane = 0; lane < PolyPhaseBlenderAudioProcessor::kNumInstruments; ++lane)
    {
      const auto shifted = DrumStepSequencerComponent::rotateRight(processor.getCompoundLaneMask(lane), steps);
      const auto shiftedAccent =
          DrumStepSequencerComponent::rotateRight(processor.getCompoundLaneAccentMask(lane), steps) & shifted;
      lastCompoundLaneMasks_[static_cast<size_t>(lane)] = shifted;
      lastCompoundLaneAccentMasks_[static_cast<size_t>(lane)] = shiftedAccent;
      processor.setCompoundLaneMask(lane, shifted);
      processor.setCompoundLaneAccentMask(lane, shiftedAccent);
      compoundSequencer_.setLaneMask(lane, shifted);
      compoundSequencer_.setLaneAccentMask(lane, shiftedAccent);
    }
    pushUndoSnapshotIfChanged(before);
  };

  compoundShiftRightButton_.onClick = [this] {
    const auto before = captureCurrentPresetSnapshot(false);
    const int steps = compoundSequencer_.getStepCount();
    for (int lane = 0; lane < PolyPhaseBlenderAudioProcessor::kNumInstruments; ++lane)
    {
      const auto shifted = DrumStepSequencerComponent::rotateLeft(processor.getCompoundLaneMask(lane), steps);
      const auto shiftedAccent =
          DrumStepSequencerComponent::rotateLeft(processor.getCompoundLaneAccentMask(lane), steps) & shifted;
      lastCompoundLaneMasks_[static_cast<size_t>(lane)] = shifted;
      lastCompoundLaneAccentMasks_[static_cast<size_t>(lane)] = shiftedAccent;
      processor.setCompoundLaneMask(lane, shifted);
      processor.setCompoundLaneAccentMask(lane, shiftedAccent);
      compoundSequencer_.setLaneMask(lane, shifted);
      compoundSequencer_.setLaneAccentMask(lane, shiftedAccent);
    }
    pushUndoSnapshotIfChanged(before);
  };

  copyBaseToCompoundButton_.onClick = [this] {
    const auto before = captureCurrentPresetSnapshot(false);
    const int steps = compoundSequencer_.getStepCount();
    const auto active = DrumStepSequencerComponent::maskForSteps(steps);
    for (int lane = 0; lane < PolyPhaseBlenderAudioProcessor::kNumInstruments; ++lane)
    {
      const auto copied = processor.getBaseLaneMask(lane) & active;
      const auto copiedAccent = processor.getBaseLaneAccentMask(lane) & copied;
      lastCompoundLaneMasks_[static_cast<size_t>(lane)] = copied;
      lastCompoundLaneAccentMasks_[static_cast<size_t>(lane)] = copiedAccent;
      processor.setCompoundLaneMask(lane, copied);
      processor.setCompoundLaneAccentMask(lane, copiedAccent);
      compoundSequencer_.setLaneMask(lane, copied);
      compoundSequencer_.setLaneAccentMask(lane, copiedAccent);
    }
    pushUndoSnapshotIfChanged(before);
  };

  copyCompoundToBaseButton_.onClick = [this] {
    const auto before = captureCurrentPresetSnapshot(false);
    const int steps = baseSequencer_.getStepCount();
    const auto active = DrumStepSequencerComponent::maskForSteps(steps);
    for (int lane = 0; lane < PolyPhaseBlenderAudioProcessor::kNumInstruments; ++lane)
    {
      const auto copied = processor.getCompoundLaneMask(lane) & active;
      const auto copiedAccent = processor.getCompoundLaneAccentMask(lane) & copied;
      lastBaseLaneMasks_[static_cast<size_t>(lane)] = copied;
      lastBaseLaneAccentMasks_[static_cast<size_t>(lane)] = copiedAccent;
      processor.setBaseLaneMask(lane, copied);
      processor.setBaseLaneAccentMask(lane, copiedAccent);
      baseSequencer_.setLaneMask(lane, copied);
      baseSequencer_.setLaneAccentMask(lane, copiedAccent);
    }
    pushUndoSnapshotIfChanged(before);
  };

  baseSequencer_.onLaneStateChanged = [this](int lane, uint32_t mask, uint32_t accentMask) {
    if (lane < 0 || lane >= PolyPhaseBlenderAudioProcessor::kNumInstruments)
      return;

    const auto active = DrumStepSequencerComponent::maskForSteps(baseSequencer_.getStepCount());
    mask &= active;
    accentMask &= mask;

    lastBaseLaneMasks_[static_cast<size_t>(lane)] = mask;
    lastBaseLaneAccentMasks_[static_cast<size_t>(lane)] = accentMask;
    processor.setBaseLaneMask(lane, mask);
    processor.setBaseLaneAccentMask(lane, accentMask);
  };

  compoundSequencer_.onLaneStateChanged = [this](int lane, uint32_t mask, uint32_t accentMask) {
    if (lane < 0 || lane >= PolyPhaseBlenderAudioProcessor::kNumInstruments)
      return;

    const auto active = DrumStepSequencerComponent::maskForSteps(compoundSequencer_.getStepCount());
    mask &= active;
    accentMask &= mask;

    lastCompoundLaneMasks_[static_cast<size_t>(lane)] = mask;
    lastCompoundLaneAccentMasks_[static_cast<size_t>(lane)] = accentMask;
    processor.setCompoundLaneMask(lane, mask);
    processor.setCompoundLaneAccentMask(lane, accentMask);
  };
}
