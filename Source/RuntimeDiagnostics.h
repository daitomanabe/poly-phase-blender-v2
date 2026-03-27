#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_core/juce_core.h>

namespace ppb::diag
{
juce::File getRuntimeLogFile();
juce::String currentHostDescription();
juce::String wrapperTypeToString(juce::AudioProcessor::WrapperType wrapperType);
void log(const juce::String& message);
void logProcessorTopology(const juce::AudioProcessor& processor, const juce::String& context);
} // namespace ppb::diag
