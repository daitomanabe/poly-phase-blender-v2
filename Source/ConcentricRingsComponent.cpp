#include "ConcentricRingsComponent.h"

#include "UiLookAndFeel.h"

#include <algorithm>
#include <cmath>

namespace
{
double barLengthInPpq(int timeSigNumerator, int timeSigDenominator)
{
  const int num = (timeSigNumerator > 0) ? timeSigNumerator : 4;
  const int den = (timeSigDenominator > 0) ? timeSigDenominator : 4;
  return static_cast<double>(num) * (4.0 / static_cast<double>(den));
}

double positiveFmod(double x, double m)
{
  if (m <= 0.0)
    return 0.0;
  double r = std::fmod(x, m);
  if (r < 0.0)
    r += m;
  return r;
}

juce::Point<float> pointOnCircle(juce::Point<float> center, float radius, float phase)
{
  const float theta = -juce::MathConstants<float>::halfPi + (phase * juce::MathConstants<float>::twoPi);
  return {center.x + std::cos(theta) * radius, center.y + std::sin(theta) * radius};
}
} // namespace

ConcentricRingsComponent::ConcentricRingsComponent(PolyPhaseBlenderAudioProcessor& p)
    : processor(p)
{
  startTimerHz(30);
}

ConcentricRingsComponent::~ConcentricRingsComponent() = default;

void ConcentricRingsComponent::paint(juce::Graphics& g)
{
  auto bounds = getLocalBounds();

  g.setColour(UiLookAndFeel::colPanel2());
  g.fillRoundedRectangle(bounds.toFloat(), 4.0f);
  g.setColour(UiLookAndFeel::colStroke());
  g.drawRoundedRectangle(bounds.toFloat(), 4.0f, 1.0f);

  bounds = bounds.reduced(18);

  const auto snap = processor.getUiTransportSnapshot();

  const double ratio = std::max(1.0e-9, processor.getSelectedRatioAsDouble());

  const auto modeIndex = static_cast<int>(std::round(processor.apvts.getRawParameterValue("mode")->load()));
  const bool isPhaseMode = (modeIndex == 1); // 0=Sync, 1=Phase

  const auto loopControlIndex =
      static_cast<int>(std::round(processor.apvts.getRawParameterValue("loopControl")->load()));
  const bool isMutualReset = (loopControlIndex == 1); // 0=Independent, 1=Mutual Reset

  const double barLenPpq = barLengthInPpq(snap.timeSigNumerator, snap.timeSigDenominator);
  const double baseLoopLenPpq = std::max(1.0e-9, barLenPpq);
  const double compoundLoopLenPpq = std::max(1.0e-9, isPhaseMode ? (barLenPpq / ratio) : barLenPpq);

  const double relPpq = snap.ppqPosition - snap.ppqOrigin;

  double basePhase = 0.0;
  double compoundPhase = 0.0;

  if (snap.isPlaying)
  {
    if (!isMutualReset)
    {
      basePhase = positiveFmod(relPpq, baseLoopLenPpq) / baseLoopLenPpq;
      compoundPhase = positiveFmod(relPpq, compoundLoopLenPpq) / compoundLoopLenPpq;
    }
    else
    {
      const double cycleLenPpq = std::max(1.0e-9, std::min(baseLoopLenPpq, compoundLoopLenPpq));
      const double relCycle = positiveFmod(relPpq, cycleLenPpq);

      basePhase = relCycle / baseLoopLenPpq;
      compoundPhase = relCycle / compoundLoopLenPpq;
    }
  }

  const auto center = bounds.toFloat().getCentre();
  const float outerRadius = (std::min(bounds.getWidth(), bounds.getHeight()) * 0.5f) - 14.0f;
  const float stroke = 10.0f;

  const double deviation = std::max(ratio, 1.0 / ratio);
  float innerRadius = static_cast<float>(outerRadius / deviation);
  innerRadius = juce::jlimit(outerRadius * 0.42f, outerRadius * 0.91f, innerRadius);

  const auto baseStrokeA = juce::Colour{0xff62d2a2};
  const auto baseStrokeB = juce::Colour{0xff6c8ebf};
  const auto compStrokeA = juce::Colour{0xffff6b6b};
  const auto compStrokeB = juce::Colour{0xffb38bff};

  {
    juce::ColourGradient grad(baseStrokeA.withAlpha(0.95f),
                             center.x - outerRadius,
                             center.y - outerRadius,
                             baseStrokeB.withAlpha(0.85f),
                             center.x + outerRadius,
                             center.y + outerRadius,
                             false);
    g.setGradientFill(grad);
    g.drawEllipse(center.x - outerRadius, center.y - outerRadius, outerRadius * 2.0f, outerRadius * 2.0f, stroke);
  }

  {
    juce::ColourGradient grad(compStrokeA.withAlpha(0.95f),
                             center.x - innerRadius,
                             center.y - innerRadius,
                             compStrokeB.withAlpha(0.85f),
                             center.x + innerRadius,
                             center.y + innerRadius,
                             false);
    g.setGradientFill(grad);
    g.drawEllipse(center.x - innerRadius, center.y - innerRadius, innerRadius * 2.0f, innerRadius * 2.0f, stroke);
  }

  const float markerR = 7.0f;
  const auto baseMarker = juce::Colour{0xff6c8ebf};
  const auto compMarker = juce::Colour{0xffff6b6b};

  const auto basePoint = pointOnCircle(center, outerRadius, static_cast<float>(basePhase));
  const auto compPoint = pointOnCircle(center, innerRadius, static_cast<float>(compoundPhase));

  g.setColour(UiLookAndFeel::colBg().withAlpha(0.55f));
  g.fillEllipse(basePoint.x - (markerR + 2.0f), basePoint.y - (markerR + 2.0f), (markerR + 2.0f) * 2.0f, (markerR + 2.0f) * 2.0f);
  g.fillEllipse(compPoint.x - (markerR + 2.0f), compPoint.y - (markerR + 2.0f), (markerR + 2.0f) * 2.0f, (markerR + 2.0f) * 2.0f);

  g.setColour(baseMarker);
  g.fillEllipse(basePoint.x - markerR, basePoint.y - markerR, markerR * 2.0f, markerR * 2.0f);

  g.setColour(compMarker);
  g.fillEllipse(compPoint.x - markerR, compPoint.y - markerR, markerR * 2.0f, markerR * 2.0f);

  g.setColour(UiLookAndFeel::colMuted());
  g.setFont(juce::Font(juce::FontOptions(12.0f, juce::Font::bold)));
  g.drawFittedText("Base", bounds.removeFromTop(18), juce::Justification::centredLeft, 1);

  auto footer = bounds.removeFromBottom(18);
  const juce::String status = snap.isPlaying ? "Playing" : "Stopped";
  const juce::String clockText = snap.isInternalClock ? "Internal" : "Host";
  const juce::String modeText = isPhaseMode ? "Phase" : "Sync";
  const juce::String loopText = isMutualReset ? "Mutual Reset" : "Independent";
  const juce::String text = status + " · " + clockText + " · " + modeText + " · " + loopText;
  g.drawFittedText(text, footer, juce::Justification::centred, 1);
}

void ConcentricRingsComponent::resized()
{
}

void ConcentricRingsComponent::timerCallback()
{
  repaint();
}
