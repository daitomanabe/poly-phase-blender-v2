#pragma once

#include <juce_gui_extra/juce_gui_extra.h>

class UiLookAndFeel final : public juce::LookAndFeel_V4
{
public:
  UiLookAndFeel();
  ~UiLookAndFeel() override;

  void drawButtonBackground(juce::Graphics& g,
                            juce::Button& button,
                            const juce::Colour& backgroundColour,
                            bool isMouseOverButton,
                            bool isButtonDown) override;

  void drawButtonText(juce::Graphics& g, juce::TextButton& button, bool isMouseOverButton, bool isButtonDown) override;

  void drawComboBox(juce::Graphics& g,
                    int width,
                    int height,
                    bool isButtonDown,
                    int buttonX,
                    int buttonY,
                    int buttonW,
                    int buttonH,
                    juce::ComboBox& box) override;

  void positionComboBoxText(juce::ComboBox& box, juce::Label& label) override;

  void drawLinearSlider(juce::Graphics& g,
                        int x,
                        int y,
                        int width,
                        int height,
                        float sliderPos,
                        float minSliderPos,
                        float maxSliderPos,
                        const juce::Slider::SliderStyle style,
                        juce::Slider& slider) override;

  void drawPopupMenuItem(juce::Graphics& g,
                         const juce::Rectangle<int>& area,
                         bool isSeparator,
                         bool isActive,
                         bool isHighlighted,
                         bool isTicked,
                         bool hasSubMenu,
                         const juce::String& text,
                         const juce::String& shortcutKeyText,
                         const juce::Drawable* icon,
                         const juce::Colour* textColourToUse) override;

  void drawCallOutBoxBackground(juce::CallOutBox& box,
                                juce::Graphics& g,
                                const juce::Path& path,
                                juce::Image& cachedImage) override;

  void drawTabButton(juce::TabBarButton& button, juce::Graphics& g, bool isMouseOver, bool isMouseDown) override;

  // FIL design system alignment (dark mode-first, high contrast).
  static juce::Colour colBg() noexcept { return juce::Colour{0xff000000}; }          // --canvas-bg
  static juce::Colour colPanel() noexcept { return juce::Colour{0xff000000}; }       // --panel-bg
  static juce::Colour colPanel2() noexcept { return juce::Colour{0xff111111}; }      // --panel-control-bg
  static juce::Colour colPanel2Hover() noexcept { return juce::Colour{0xff222222}; } // --panel-control-bg-hover
  static juce::Colour colStroke() noexcept { return juce::Colour{0xff333333}; }      // --panel-border
  static juce::Colour colText() noexcept { return juce::Colour{0xffffffff}; }        // --panel-text
  static juce::Colour colMuted() noexcept { return juce::Colour{0x99ffffff}; }       // --text-muted
  static juce::Colour colFaint() noexcept { return juce::Colour{0x4dffffff}; }       // --text-faint
  static juce::Colour colAccent() noexcept;
  static juce::Colour colDanger() noexcept { return juce::Colour{0xffff6b6b}; }
  static juce::Colour colWarn() noexcept { return juce::Colour{0xfff6c453}; }

private:
  JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(UiLookAndFeel)
};
