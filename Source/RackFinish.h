#pragma once
#include <juce_gui_extra/juce_gui_extra.h>

namespace rackFinish
{
inline const juce::Colour amber { 0xffedbb73 }, ink { 0xff161819 };

inline juce::Font lettering(float height, bool bold = false)
{
    return juce::Font(juce::FontOptions(juce::Font::getDefaultSansSerifFontName(),
                                       height, bold ? juce::Font::bold : juce::Font::plain));
}
inline juce::Font digits(float height)
{
    return juce::Font(juce::FontOptions(juce::Font::getDefaultMonospacedFontName(), height, juce::Font::bold));
}

inline void metal(juce::Graphics& g, juce::Rectangle<float> b, juce::Colour top, juce::Colour bottom)
{
    if (b.isEmpty()) return;
    juce::ColourGradient finish(top, b.getX(), b.getY(), bottom, b.getX(), b.getBottom(), false);
    finish.addColour(0.47, top.interpolatedWith(bottom, 0.65f));
    g.setGradientFill(finish);
    g.fillRoundedRectangle(b, 3.0f);
    g.setColour(juce::Colours::white.withAlpha(0.14f));
    g.drawHorizontalLine(juce::roundToInt(b.getY() + 1), b.getX() + 4, b.getRight() - 4);
    g.setColour(juce::Colours::black.withAlpha(0.55f));
    g.drawRoundedRectangle(b.reduced(0.5f), 3.0f, 1.0f);
}

inline void screw(juce::Graphics& g, float x, float y)
{
    const juce::Rectangle<float> head(x - 5, y - 5, 10, 10);
    g.setColour(juce::Colours::black.withAlpha(0.75f));
    g.fillEllipse(head.expanded(1.5f));
    g.setGradientFill(juce::ColourGradient(juce::Colour(0xffa4a39e), x, y - 5,
                                          juce::Colour(0xff323536), x, y + 5, false));
    g.fillEllipse(head);
    g.setColour(juce::Colour(0xff1a1b1c));
    g.drawLine(x - 3, y + 2, x + 3, y - 2, 1.4f);
}

class Theme final : public juce::LookAndFeel_V4
{
public:
    juce::Font getTextButtonFont(juce::TextButton&, int height) override
    {
        return lettering(juce::jlimit(10.0f, 14.0f, height * 0.43f), true);
    }

    void drawButtonBackground(juce::Graphics& g, juce::Button& button, const juce::Colour& base,
                              bool hover, bool down) override
    {
        auto b = button.getLocalBounds().toFloat().reduced(1.0f);
        auto colour = base;
        if (hover) colour = colour.brighter(0.13f);
        if (!button.isEnabled()) colour = colour.darker(0.55f);
        metal(g, b, colour.brighter(down ? 0.02f : 0.31f), colour.darker(down ? 0.55f : 0.28f));
        if (button.hasKeyboardFocus(false))
        {
            g.setColour(amber);
            g.drawRoundedRectangle(b.reduced(1.0f), 3.0f, 1.0f);
        }
    }

    void drawRotarySlider(juce::Graphics& g, int x, int y, int width, int height,
                          float position, float start, float end, juce::Slider& slider) override
    {
        const float radius = juce::jmin(width, height) * 0.5f - 3.0f;
        if (radius < 4.0f) return;
        const float cx = x + width * 0.5f, cy = y + height * 0.5f;
        const float angle = start + position * (end - start);
        juce::Path track;
        track.addCentredArc(cx, cy, radius, radius, 0.0f, start, end, true);
        g.setColour(juce::Colour(0xff0f1111));
        g.strokePath(track, juce::PathStrokeType(2.5f));
        if (angle > start)
        {
            juce::Path level;
            level.addCentredArc(cx, cy, radius, radius, 0.0f, start, angle, true);
            g.setColour(amber.withAlpha(slider.isEnabled() ? 1.0f : 0.38f));
            g.strokePath(level, juce::PathStrokeType(2.1f));
        }
        const float r = radius * 0.73f;
        const juce::Rectangle<float> cap(cx - r, cy - r, r * 2, r * 2);
        g.setColour(juce::Colour(0xff101113));
        g.fillEllipse(cap.expanded(1.4f));
        g.setGradientFill(juce::ColourGradient(juce::Colour(0xff858684), cx, cy - r,
                                              juce::Colour(0xff26292a), cx, cy + r, false));
        g.fillEllipse(cap);
        g.setColour(juce::Colours::white.withAlpha(0.22f));
        g.drawEllipse(cap.reduced(0.7f), 0.8f);
        g.setColour(juce::Colour(0xfff5dfbb));
        g.drawLine(cx + std::sin(angle) * r * 0.31f, cy - std::cos(angle) * r * 0.31f,
                   cx + std::sin(angle) * r * 0.83f, cy - std::cos(angle) * r * 0.83f, 1.8f);
    }
};
}
