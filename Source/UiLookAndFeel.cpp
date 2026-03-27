#include "UiLookAndFeel.h"

#include "PPBBuildInfo.h"

#include <algorithm>

namespace
{
juce::Colour applyBaseFill(juce::Colour base, bool isMouseOver, bool isDown)
{
  // FIL: neutral controls use solid fills (#111 → #222 on hover), accents use subtle translucent fills.
  const auto panel2 = UiLookAndFeel::colPanel2();
  if (base == panel2)
    return (isMouseOver || isDown) ? UiLookAndFeel::colPanel2Hover() : panel2;

  float a = 0.12f;
  if (isMouseOver)
    a = 0.16f;
  if (isDown)
    a = 0.20f;
  return base.withAlpha(a);
}

juce::Colour applyBaseOutline(juce::Colour base, bool isMouseOver, bool isDown)
{
  const auto stroke = UiLookAndFeel::colStroke();
  const auto panel2 = UiLookAndFeel::colPanel2();

  if (base == panel2)
  {
    if (isMouseOver || isDown)
      return UiLookAndFeel::colText();
    return stroke;
  }

  float a = 0.55f;
  if (isMouseOver)
    a = 0.70f;
  if (isDown)
    a = 0.85f;
  return base.withAlpha(a);
}

juce::Colour applyBaseText(juce::Colour base, bool isToggled)
{
  (void) base;
  return isToggled ? UiLookAndFeel::colText() : UiLookAndFeel::colText();
}
} // namespace

UiLookAndFeel::UiLookAndFeel()
{
  setColour(juce::TextButton::buttonColourId, colPanel2());
  setColour(juce::TextButton::buttonOnColourId, colAccent());

  setColour(juce::PopupMenu::backgroundColourId, colPanel());
  setColour(juce::PopupMenu::textColourId, colText());
  setColour(juce::PopupMenu::highlightedBackgroundColourId, colPanel2Hover());
  setColour(juce::PopupMenu::highlightedTextColourId, colText());

  setColour(juce::ComboBox::backgroundColourId, colPanel2());
  setColour(juce::ComboBox::textColourId, colText());
  setColour(juce::ComboBox::outlineColourId, colStroke());
  setColour(juce::ComboBox::arrowColourId, colMuted());

  setColour(juce::Slider::thumbColourId, colAccent());
  setColour(juce::Slider::trackColourId, colAccent().withAlpha(0.35f));
  setColour(juce::Slider::backgroundColourId, colStroke());
  setColour(juce::Slider::textBoxOutlineColourId, colStroke());
  setColour(juce::Slider::textBoxTextColourId, colText());
  setColour(juce::Slider::textBoxBackgroundColourId, colPanel2());

  setColour(juce::TabbedButtonBar::tabOutlineColourId, colStroke());
  setColour(juce::TabbedButtonBar::frontOutlineColourId, colStroke());
  setColour(juce::TabbedButtonBar::tabTextColourId, colMuted());
  setColour(juce::TabbedButtonBar::frontTextColourId, colText());
}

UiLookAndFeel::~UiLookAndFeel() = default;

juce::Colour UiLookAndFeel::colAccent() noexcept
{
  return juce::Colour{ppb::BuildInfo::themeAccentArgb};
}

void UiLookAndFeel::drawButtonBackground(juce::Graphics& g,
                                        juce::Button& button,
                                        const juce::Colour& backgroundColour,
                                        bool isMouseOverButton,
                                        bool isButtonDown)
{
  const auto baseOff = backgroundColour;
  const auto baseOn = button.findColour(juce::TextButton::buttonOnColourId);
  const auto base = button.getToggleState() ? baseOn : baseOff;

  const auto bounds = button.getLocalBounds().toFloat();
  const float r = 4.0f;

  g.setColour(applyBaseFill(base, isMouseOverButton, isButtonDown));
  g.fillRoundedRectangle(bounds, r);

  g.setColour(applyBaseOutline(base, isMouseOverButton, isButtonDown));
  g.drawRoundedRectangle(bounds.reduced(0.5f), r, 1.0f);
}

void UiLookAndFeel::drawButtonText(juce::Graphics& g, juce::TextButton& button, bool, bool)
{
  const auto baseOff = button.findColour(juce::TextButton::buttonColourId);
  const auto baseOn = button.findColour(juce::TextButton::buttonOnColourId);
  const auto base = button.getToggleState() ? baseOn : baseOff;

  g.setColour(applyBaseText(base, button.getToggleState()));
  g.setFont(juce::Font(juce::FontOptions(13.0f, juce::Font::bold)));

  const auto bounds = button.getLocalBounds();
  g.drawFittedText(button.getButtonText(), bounds.reduced(10, 0), juce::Justification::centred, 1);
}

void UiLookAndFeel::drawComboBox(juce::Graphics& g,
                                int width,
                                int height,
                                bool,
                                int,
                                int,
                                int,
                                int,
                                juce::ComboBox& box)
{
  const auto bounds = juce::Rectangle<float>(0.0f, 0.0f, static_cast<float>(width), static_cast<float>(height));
  const float r = 4.0f;

  const bool hasKeyboardFocus = box.hasKeyboardFocus(true);
  const bool isMouseOver = box.isMouseOverOrDragging(true);

  g.setColour(box.findColour(juce::ComboBox::backgroundColourId));
  g.fillRoundedRectangle(bounds, r);

  auto outline = box.findColour(juce::ComboBox::outlineColourId);
  if (hasKeyboardFocus || isMouseOver)
    outline = colText();

  g.setColour(outline);
  g.drawRoundedRectangle(bounds.reduced(0.5f), r, 1.0f);

  const auto arrowColour = box.findColour(juce::ComboBox::arrowColourId);
  g.setColour(arrowColour);

  const float arrowW = 10.0f;
  const float arrowH = 6.0f;
  const float cx = static_cast<float>(width) - 18.0f;
  const float cy = static_cast<float>(height) * 0.5f;

  juce::Path p;
  p.startNewSubPath(cx - arrowW * 0.5f, cy - arrowH * 0.25f);
  p.lineTo(cx + arrowW * 0.5f, cy - arrowH * 0.25f);
  p.lineTo(cx, cy + arrowH * 0.55f);
  p.closeSubPath();
  g.fillPath(p);
}

void UiLookAndFeel::positionComboBoxText(juce::ComboBox& box, juce::Label& label)
{
  label.setFont(juce::Font(juce::FontOptions(13.0f, juce::Font::bold)));
  label.setJustificationType(juce::Justification::centredLeft);
  label.setBorderSize(juce::BorderSize<int>(0, 10, 0, 28));

  label.setBounds(box.getLocalBounds());
}

void UiLookAndFeel::drawLinearSlider(juce::Graphics& g,
                                    int x,
                                    int y,
                                    int width,
                                    int height,
                                    float sliderPos,
                                    float minSliderPos,
                                    float maxSliderPos,
                                    const juce::Slider::SliderStyle style,
                                    juce::Slider& slider)
{
  const auto bounds = juce::Rectangle<float>(static_cast<float>(x),
                                            static_cast<float>(y),
                                            static_cast<float>(width),
                                            static_cast<float>(height));

  const auto trackColour = slider.findColour(juce::Slider::backgroundColourId);
  const auto fillColour = slider.findColour(juce::Slider::trackColourId);
  const auto thumbColour = slider.findColour(juce::Slider::thumbColourId);

  const float r = 6.0f;

  if (style == juce::Slider::LinearHorizontal)
  {
    const float trackH = 8.0f;
    const auto track = bounds.withHeight(trackH).withCentre({bounds.getCentreX(), bounds.getCentreY()});

    g.setColour(trackColour);
    g.fillRoundedRectangle(track, r);

    const auto filled = track.withWidth(std::max(0.0f, sliderPos - track.getX()));
    g.setColour(fillColour);
    g.fillRoundedRectangle(filled, r);

    const float thumbR = 10.0f;
    const auto thumb = juce::Rectangle<float>(thumbR * 2.0f, thumbR * 2.0f)
                           .withCentre({sliderPos, track.getCentreY()});
    g.setColour(thumbColour);
    g.fillEllipse(thumb);
    g.setColour(thumbColour.darker(0.35f));
    g.drawEllipse(thumb.reduced(0.5f), 1.0f);
    return;
  }

  if (style == juce::Slider::LinearVertical)
  {
    const float trackW = 8.0f;
    const auto track = bounds.withWidth(trackW).withCentre({bounds.getCentreX(), bounds.getCentreY()});

    g.setColour(trackColour);
    g.fillRoundedRectangle(track, r);

    const float bottom = std::max(minSliderPos, maxSliderPos);
    const auto filled = juce::Rectangle<float>(track.getX(),
                                               sliderPos,
                                               track.getWidth(),
                                               std::max(0.0f, bottom - sliderPos));
    g.setColour(fillColour);
    g.fillRoundedRectangle(filled, r);

    const float thumbR = 10.0f;
    const auto thumb = juce::Rectangle<float>(thumbR * 2.0f, thumbR * 2.0f)
                           .withCentre({track.getCentreX(), sliderPos});
    g.setColour(thumbColour);
    g.fillEllipse(thumb);
    g.setColour(thumbColour.darker(0.35f));
    g.drawEllipse(thumb.reduced(0.5f), 1.0f);
    return;
  }

  LookAndFeel_V4::drawLinearSlider(g,
                                  x,
                                  y,
                                  width,
                                  height,
                                  sliderPos,
                                  minSliderPos,
                                  maxSliderPos,
                                  style,
                                  slider);
}

void UiLookAndFeel::drawPopupMenuItem(juce::Graphics& g,
                                     const juce::Rectangle<int>& area,
                                     bool isSeparator,
                                     bool isActive,
                                     bool isHighlighted,
                                     bool isTicked,
                                     bool hasSubMenu,
                                     const juce::String& text,
                                     const juce::String& shortcutKeyText,
                                     const juce::Drawable* icon,
                                     const juce::Colour* textColourToUse)
{
  if (isSeparator)
  {
    g.setColour(colStroke());
    g.fillRect(area.withHeight(1).withCentre(area.getCentre()));
    return;
  }

  auto r = area.reduced(6, 2);

  if (isHighlighted)
  {
    g.setColour(colPanel2Hover());
    g.fillRoundedRectangle(r.toFloat(), 4.0f);
    g.setColour(colText().withAlpha(0.75f));
    g.drawRoundedRectangle(r.toFloat().reduced(0.5f), 4.0f, 1.0f);
  }

  juce::Colour tc = textColourToUse != nullptr ? *textColourToUse : colText();
  if (!isActive)
    tc = tc.withAlpha(0.55f);

  g.setColour(tc);
  g.setFont(juce::Font(juce::FontOptions(13.0f, juce::Font::bold)));

  auto left = r;
  left.removeFromLeft(10);

  if (isTicked)
  {
    g.setColour(colAccent());
    g.drawText("•", left.removeFromLeft(16), juce::Justification::centredLeft, false);
    g.setColour(tc);
  }
  else
  {
    left.removeFromLeft(16);
  }

  const auto rightText = shortcutKeyText.isNotEmpty() ? ("  " + shortcutKeyText) : juce::String();
  g.drawText(text + rightText, left, juce::Justification::centredLeft, true);

  if (hasSubMenu)
    g.drawText("›", r.removeFromRight(18), juce::Justification::centred, false);

  if (icon != nullptr)
  {
    (void) icon;
  }
}

void UiLookAndFeel::drawCallOutBoxBackground(juce::CallOutBox&, juce::Graphics& g, const juce::Path& path, juce::Image& cachedImage)
{
  cachedImage = {};

  g.setColour(colPanel2());
  g.fillPath(path);

  g.setColour(colStroke());
  g.strokePath(path, juce::PathStrokeType(1.0f));
}

void UiLookAndFeel::drawTabButton(juce::TabBarButton& button, juce::Graphics& g, bool isMouseOver, bool isMouseDown)
{
  auto area = button.getLocalBounds().toFloat().reduced(6.0f, 6.0f);
  const float r = 4.0f;

  const bool isFront = button.isFrontTab();

  juce::Colour fill = colPanel2();
  juce::Colour outline = colStroke();
  if (isFront || isMouseOver)
    outline = colText();

  if (isMouseDown)
    fill = colPanel2Hover();

  g.setColour(fill);
  g.fillRoundedRectangle(area, r);

  g.setColour(outline);
  g.drawRoundedRectangle(area, r, 1.0f);

  g.setColour(isFront ? colText() : colMuted());
  g.setFont(juce::Font(juce::FontOptions(13.0f, juce::Font::bold)));
  g.drawFittedText(button.getButtonText(), button.getLocalBounds().reduced(12, 6), juce::Justification::centred, 1);
}
