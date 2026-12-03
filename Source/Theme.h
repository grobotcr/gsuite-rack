#pragma once
#include <juce_gui_extra/juce_gui_extra.h>
#include "BinaryData.h"

// Visual language of GSUITE RACK: dark flat surfaces, neon pastel slots,
// condensed type, outline knobs with an orange arc and yellow activators.
namespace ui
{
inline const juce::Colour bg { 0xff1b1b1b }, side { 0xff252525 }, bar { 0xff2b2b2b },
    strip { 0xff2f2f2f }, stripSelected { 0xff3a3a3a }, panel { 0xff333333 }, well { 0xff161616 },
    button { 0xff3a3a3a }, buttonLine { 0xff121212 }, line { 0xff5a5a5a }, text { 0xffd6d6d6 },
    bright { 0xfff0f0f0 }, dim { 0xff8a8a8a }, faint { 0xff5e5e5e }, accent { 0xfff07a2a },
    yellow { 0xfff5c518 }, green { 0xff4bd865 }, playGreen { 0xff4bff6e }, red { 0xffe5484d },
    lcd { 0xff9fe8b0 }, device { 0xff2d2e30 }, deviceHead { 0xff3a3b3d };

inline juce::Colour rackColour(int rack)
{
    static const juce::uint32 palette[] { 0xff2bd9c3, 0xff4fe8f0, 0xfff7e39a, 0xffb6f23a,
                                          0xffc9b8f5, 0xff7cf29a, 0xfff03ad0, 0xffd9d21a };
    return juce::Colour(palette[(size_t) (juce::jmax(0, rack) % 8)]);
}

struct Fonts
{
    juce::Typeface::Ptr regular = juce::Typeface::createSystemTypefaceFor(
        BinaryData::RobotoCondensedRegular_ttf, (size_t) BinaryData::RobotoCondensedRegular_ttfSize);
    juce::Typeface::Ptr bold = juce::Typeface::createSystemTypefaceFor(
        BinaryData::RobotoCondensedBold_ttf, (size_t) BinaryData::RobotoCondensedBold_ttfSize);
};

inline juce::Font font(float height, bool isBold = false)
{
    static const juce::SharedResourcePointer<Fonts> fonts;
    auto face = isBold ? fonts->bold : fonts->regular;
    return juce::Font(juce::FontOptions(face).withHeight(height));
}

inline juce::Font mono(float height)
{
    return juce::Font(juce::FontOptions(juce::Font::getDefaultMonospacedFontName(), height, juce::Font::plain));
}

// UTF-8 text literal (accents are kept in source as UTF-8).
inline juce::String t(const char* utf8) { return juce::String::fromUTF8(utf8); }

inline void dashedRect(juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c)
{
    juce::Path p; p.addRoundedRectangle(r.reduced(0.5f), 3.0f);
    juce::Path dashed; const float dashes[] { 4.0f, 3.0f };
    juce::PathStrokeType(1.0f).createDashedStroke(dashed, p, dashes, 2);
    g.setColour(c); g.fillPath(dashed);
}

inline juce::String db(float level)
{
    return level <= 0.00001f ? "-inf" : juce::String(juce::Decibels::gainToDecibels(level), 1);
}

// Play-style square used for slots and devices: black box with a green triangle.
inline void drawPlayBox(juce::Graphics& g, juce::Rectangle<float> box, bool active)
{
    g.setColour(active ? juce::Colour(0xff111111) : juce::Colour(0xff2a2a2a));
    g.fillRect(box);
    auto t = box.reduced(box.getWidth() * 0.3f, box.getHeight() * 0.28f);
    juce::Path p;
    p.addTriangle(t.getX(), t.getY(), t.getRight(), t.getCentreY(), t.getX(), t.getBottom());
    g.setColour(active ? playGreen : juce::Colour(0xff666666));
    g.fillPath(p);
}

// Continuous green meter, as in the reference mixer.
inline void drawMeter(juce::Graphics& g, juce::Rectangle<float> r, float peak, bool vertical = true)
{
    g.setColour(juce::Colour(0xff111111));
    g.fillRect(r);
    const float value = juce::jlimit(0.0f, 1.0f, (juce::Decibels::gainToDecibels(peak, -60.0f) + 60.0f) / 60.0f);
    if (value <= 0.0f) return;
    auto fill = vertical ? r.withTop(r.getBottom() - r.getHeight() * value) : r.withWidth(r.getWidth() * value);
    juce::ColourGradient grad(juce::Colour(0xff1fb65a), vertical ? r.getX() : r.getX(), vertical ? r.getBottom() : r.getY(),
                              juce::Colour(0xffd6f59a), vertical ? r.getX() : r.getRight(), vertical ? r.getY() : r.getY(), false);
    grad.addColour(0.7, juce::Colour(0xff6fe08a));
    g.setGradientFill(grad);
    g.fillRect(fill);
    if (peak >= 1.0f)
    {
        g.setColour(red);
        g.fillRect(vertical ? r.withHeight(3.0f) : r.withLeft(r.getRight() - 3.0f));
    }
}

// Outlined value capsule, e.g. "-3.8 dB".
inline void drawPill(juce::Graphics& g, juce::Rectangle<float> r, const juce::String& textValue,
                     juce::Colour colour = text, float fontHeight = 13.0f)
{
    g.setColour(juce::Colour(0xff6a6a6a));
    g.drawRoundedRectangle(r.reduced(0.5f), r.getHeight() * 0.5f, 1.0f);
    g.setColour(colour);
    g.setFont(font(fontHeight));
    g.drawText(textValue, r, juce::Justification::centred, true);
}

class Look final : public juce::LookAndFeel_V4
{
public:
    Look()
    {
        setColour(juce::ResizableWindow::backgroundColourId, bg);
        setColour(juce::DocumentWindow::backgroundColourId, bg);
        setColour(juce::TextButton::buttonColourId, button);
        setColour(juce::TextButton::buttonOnColourId, yellow);
        setColour(juce::TextButton::textColourOffId, text);
        setColour(juce::TextButton::textColourOnId, juce::Colour(0xff111111));
        setColour(juce::ToggleButton::textColourId, text);
        setColour(juce::ToggleButton::tickColourId, accent);
        setColour(juce::Label::textColourId, text);
        setColour(juce::ComboBox::backgroundColourId, juce::Colour(0xff242424));
        setColour(juce::ComboBox::textColourId, text);
        setColour(juce::ComboBox::outlineColourId, line);
        setColour(juce::ComboBox::arrowColourId, dim);
        setColour(juce::PopupMenu::backgroundColourId, bar);
        setColour(juce::PopupMenu::textColourId, text);
        setColour(juce::PopupMenu::highlightedBackgroundColourId, accent);
        setColour(juce::PopupMenu::highlightedTextColourId, juce::Colour(0xff111111));
        setColour(juce::TextEditor::backgroundColourId, juce::Colour(0xff242424));
        setColour(juce::TextEditor::textColourId, bright);
        setColour(juce::TextEditor::outlineColourId, line);
        setColour(juce::TextEditor::focusedOutlineColourId, accent);
        setColour(juce::TextEditor::highlightColourId, accent.withAlpha(0.4f));
        setColour(juce::CaretComponent::caretColourId, accent);
        setColour(juce::ListBox::backgroundColourId, side);
        setColour(juce::ListBox::outlineColourId, juce::Colours::transparentBlack);
        setColour(juce::ScrollBar::thumbColourId, juce::Colour(0xff555555));
        setColour(juce::Slider::rotarySliderFillColourId, accent);
        setColour(juce::Slider::thumbColourId, juce::Colour(0xffbdbdbd));
        setColour(juce::Slider::trackColourId, accent);
        setColour(juce::Slider::backgroundColourId, juce::Colour(0xff111111));
        setColour(juce::Slider::textBoxTextColourId, text);
        setColour(juce::Slider::textBoxOutlineColourId, line);
        setColour(juce::AlertWindow::backgroundColourId, bar);
        setColour(juce::AlertWindow::textColourId, text);
        setColour(juce::AlertWindow::outlineColourId, line);
        setColour(juce::TooltipWindow::backgroundColourId, juce::Colour(0xff111111));
        setColour(juce::TooltipWindow::textColourId, text);
        setColour(juce::TooltipWindow::outlineColourId, line);
        setColour(juce::PropertyComponent::backgroundColourId, panel);
        setColour(juce::PropertyComponent::labelTextColourId, text);
        setColour(juce::DirectoryContentsDisplayComponent::highlightColourId, accent);
        setColour(juce::DirectoryContentsDisplayComponent::textColourId, text);
        setColour(juce::TableHeaderComponent::backgroundColourId, bar);
        setColour(juce::TableHeaderComponent::textColourId, text);
        setColour(juce::TableHeaderComponent::outlineColourId, buttonLine);
        setColour(juce::TableListBox::backgroundColourId, side);
        setColour(juce::GroupComponent::outlineColourId, line);
        setColour(juce::GroupComponent::textColourId, text);
        getCurrentColourScheme().setUIColour(ColourScheme::UIColour::windowBackground, bg);
        getCurrentColourScheme().setUIColour(ColourScheme::UIColour::widgetBackground, panel);
        getCurrentColourScheme().setUIColour(ColourScheme::UIColour::menuBackground, bar);
        getCurrentColourScheme().setUIColour(ColourScheme::UIColour::outline, line);
        getCurrentColourScheme().setUIColour(ColourScheme::UIColour::defaultText, text);
        getCurrentColourScheme().setUIColour(ColourScheme::UIColour::defaultFill, accent);
        getCurrentColourScheme().setUIColour(ColourScheme::UIColour::highlightedText, juce::Colour(0xff111111));
        getCurrentColourScheme().setUIColour(ColourScheme::UIColour::highlightedFill, accent);
        getCurrentColourScheme().setUIColour(ColourScheme::UIColour::menuText, text);
    }

    juce::Typeface::Ptr getTypefaceForFont(const juce::Font& f) override
    {
        if (f.getTypefaceName() == juce::Font::getDefaultSansSerifFontName())
            return font(f.getHeight(), f.isBold()).getTypefacePtr();
        return LookAndFeel_V4::getTypefaceForFont(f);
    }

    juce::Font getTextButtonFont(juce::TextButton&, int height) override
    {
        return font(juce::jmin(16.0f, (float) height * 0.56f), true);
    }

    void drawButtonBackground(juce::Graphics& g, juce::Button& b, const juce::Colour& colour,
                              bool highlighted, bool down) override
    {
        auto r = b.getLocalBounds().toFloat().reduced(0.5f);
        auto c = colour;
        if (down) c = c.darker(0.15f);
        else if (highlighted) c = c.brighter(0.08f);
        if (! b.isEnabled()) c = c.withMultipliedAlpha(0.5f);
        g.setColour(c);
        g.fillRoundedRectangle(r, 2.5f);
        g.setColour(buttonLine);
        g.drawRoundedRectangle(r, 2.5f, 1.0f);
    }

    void drawToggleButton(juce::Graphics& g, juce::ToggleButton& b, bool highlighted, bool) override
    {
        const float s = 13.0f;
        auto box = juce::Rectangle<float>(2.0f, ((float) b.getHeight() - s) * 0.5f, s, s);
        g.setColour(b.getToggleState() ? accent : (highlighted ? juce::Colour(0xff4a4a4a) : button));
        g.fillRoundedRectangle(box, 2.0f);
        g.setColour(b.getToggleState() ? accent.darker(0.3f) : buttonLine);
        g.drawRoundedRectangle(box, 2.0f, 1.0f);
        g.setColour(b.isEnabled() ? text : dim);
        g.setFont(font(14.0f));
        g.drawText(b.getButtonText(), b.getLocalBounds().withTrimmedLeft((int) s + 8),
                   juce::Justification::centredLeft, true);
    }

    void drawComboBox(juce::Graphics& g, int width, int height, bool, int, int, int, int, juce::ComboBox& box) override
    {
        auto r = juce::Rectangle<float>(0, 0, (float) width, (float) height).reduced(0.5f);
        g.setColour(box.findColour(juce::ComboBox::backgroundColourId).withMultipliedAlpha(box.isEnabled() ? 1.0f : 0.5f));
        g.fillRoundedRectangle(r, r.getHeight() * 0.5f);
        g.setColour(box.hasKeyboardFocus(false) ? accent : line);
        g.drawRoundedRectangle(r, r.getHeight() * 0.5f, 1.0f);
        juce::Path arrow;
        const float cx = (float) width - 14.0f, cy = (float) height * 0.5f;
        arrow.addTriangle(cx - 4.0f, cy - 2.0f, cx + 4.0f, cy - 2.0f, cx, cy + 3.0f);
        g.setColour(dim);
        g.fillPath(arrow);
    }

    juce::Font getComboBoxFont(juce::ComboBox&) override { return font(14.0f); }

    void positionComboBoxText(juce::ComboBox& box, juce::Label& label) override
    {
        label.setBounds(10, 1, box.getWidth() - 30, box.getHeight() - 2);
        label.setFont(getComboBoxFont(box));
    }

    juce::Font getPopupMenuFont() override { return font(15.0f); }
    juce::Font getLabelFont(juce::Label& l) override { return font(juce::jmax(12.0f, l.getFont().getHeight())); }
    juce::Font getAlertWindowMessageFont() override { return font(15.0f); }
    juce::Font getAlertWindowTitleFont() override { return font(17.0f, true); }

    void fillTextEditorBackground(juce::Graphics& g, int w, int h, juce::TextEditor& e) override
    {
        auto r = juce::Rectangle<float>(0, 0, (float) w, (float) h).reduced(0.5f);
        g.setColour(e.findColour(juce::TextEditor::backgroundColourId));
        g.fillRoundedRectangle(r, juce::jmin(14.0f, r.getHeight() * 0.5f));
    }

    void drawTextEditorOutline(juce::Graphics& g, int w, int h, juce::TextEditor& e) override
    {
        auto r = juce::Rectangle<float>(0, 0, (float) w, (float) h).reduced(0.5f);
        g.setColour(e.hasKeyboardFocus(true) ? accent : line);
        g.drawRoundedRectangle(r, juce::jmin(14.0f, r.getHeight() * 0.5f), 1.0f);
    }

    void drawRotarySlider(juce::Graphics& g, int x, int y, int w, int h, float pos,
                          float start, float end, juce::Slider& s) override
    {
        auto r = juce::Rectangle<float>((float) x, (float) y, (float) w, (float) h).reduced(4.0f);
        const float radius = juce::jmin(r.getWidth(), r.getHeight()) * 0.5f;
        const auto c = r.getCentre();
        const float angle = start + pos * (end - start);
        juce::Path track, value;
        track.addCentredArc(c.x, c.y, radius * 0.72f, radius * 0.72f, 0, start, end, true);
        g.setColour(juce::Colour(0xff9a9a9a));
        g.strokePath(track, juce::PathStrokeType(1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        value.addCentredArc(c.x, c.y, radius * 0.94f, radius * 0.94f, 0, start, angle, true);
        g.setColour(s.findColour(juce::Slider::rotarySliderFillColourId));
        g.strokePath(value, juce::PathStrokeType(2.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        juce::Path needle;
        needle.startNewSubPath(c);
        needle.lineTo(c.getPointOnCircumference(radius * 0.62f, angle));
        g.setColour(juce::Colour(0xffe8e8e8));
        g.strokePath(needle, juce::PathStrokeType(2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        juce::Path marker;
        marker.addTriangle(c.x - 3.5f, r.getY() - 3.0f, c.x + 3.5f, r.getY() - 3.0f, c.x, r.getY() + 1.5f);
        g.setColour(s.findColour(juce::Slider::rotarySliderFillColourId));
        g.fillPath(marker);
    }

    // Vertical faders are drawn as the volume triangle that sits beside a meter.
    void drawLinearSlider(juce::Graphics& g, int x, int y, int w, int h, float pos, float minPos,
                          float maxPos, juce::Slider::SliderStyle style, juce::Slider& s) override
    {
        if (style != juce::Slider::LinearVertical)
        {
            LookAndFeel_V4::drawLinearSlider(g, x, y, w, h, pos, minPos, maxPos, style, s);
            return;
        }
        const float size = juce::jmin(11.0f, (float) w);
        juce::Path tri;
        const float right = (float) (x + w);
        tri.addTriangle(right - size, pos - size * 0.5f, right, pos, right - size, pos + size * 0.5f);
        g.setColour(s.isMouseOverOrDragging() ? bright : juce::Colour(0xffbdbdbd));
        g.fillPath(tri);
    }

    int getSliderThumbRadius(juce::Slider& s) override
    {
        return s.getSliderStyle() == juce::Slider::LinearVertical ? 6 : LookAndFeel_V4::getSliderThumbRadius(s);
    }

    void drawScrollbar(juce::Graphics& g, juce::ScrollBar&, int x, int y, int w, int h, bool vertical,
                       int thumbStart, int thumbSize, bool over, bool) override
    {
        auto thumb = vertical ? juce::Rectangle<int>(x + 2, thumbStart, w - 4, thumbSize)
                              : juce::Rectangle<int>(thumbStart, y + 2, thumbSize, h - 4);
        g.setColour(over ? juce::Colour(0xff6a6a6a) : juce::Colour(0xff4a4a4a));
        g.fillRoundedRectangle(thumb.toFloat(), 3.0f);
    }

    void drawDocumentWindowTitleBar(juce::DocumentWindow& window, juce::Graphics& g, int w, int h,
                                    int titleSpaceX, int titleSpaceW, const juce::Image* icon, bool drawTitleTextOnLeft) override
    {
        g.fillAll(bar);
        g.setColour(text);
        g.setFont(font((float) h * 0.6f, true));
        juce::ignoreUnused(icon, drawTitleTextOnLeft, w);
        g.drawText(window.getName(), titleSpaceX + 4, 0, titleSpaceW - 8, h, juce::Justification::centredLeft, true);
    }
};
}
