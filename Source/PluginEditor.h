#pragma once

#include <juce_gui_extra/juce_gui_extra.h>

#include "PluginProcessor.h"

class PolyPhaseBlenderAudioProcessorEditor final : public juce::AudioProcessorEditor
                                                 , private juce::Timer
{
public:
  explicit PolyPhaseBlenderAudioProcessorEditor(PolyPhaseBlenderAudioProcessor&);
  ~PolyPhaseBlenderAudioProcessorEditor() override;

  void paint(juce::Graphics&) override;
  void resized() override;

private:
  static juce::File resolveBundledUiEntry();
  static juce::String createFallbackHtml(const juce::String& attemptedPath);

  juce::WebBrowserComponent::Options createBrowserOptions();
  void timerCallback() override;
  void handleFrontendReady(juce::var payload);
  void handleFrontendStatePatch(juce::var payload);
  void pushStateToBrowser(bool force);
  juce::var createStateSnapshot() const;
  juce::var createTransportSnapshot() const;

  PolyPhaseBlenderAudioProcessor& processorRef_;

  juce::File uiEntry_;
  juce::WebBrowserComponent browser_;
  juce::Label buildInfoLabel_;
  bool frontendReady_ = false;
  juce::String lastStateJson_;
  juce::String lastTransportJson_;

  JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PolyPhaseBlenderAudioProcessorEditor)
};
