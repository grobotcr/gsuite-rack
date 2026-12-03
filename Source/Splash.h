#pragma once
#include "Theme.h"

// Start-up window shown while the audio engine and the plugin list load.
class SplashWindow final : public juce::Component
{
public:
    SplashWindow()
    {
        icon = juce::ImageCache::getFromMemory(BinaryData::GSuiteRack_png, BinaryData::GSuiteRack_pngSize);
        setOpaque(true);
        setSize(720, 440);
        addToDesktop(juce::ComponentPeer::windowHasDropShadow);
        centreWithSize(getWidth(), getHeight());
        setVisible(true);
        toFront(false);
    }

    void setStatus(const juce::String& text, double fraction)
    {
        status = text;
        progress = juce::jlimit(0.0, 1.0, fraction);
        repaint();
    }

    void paint(juce::Graphics& g) override
    {
        auto r = getLocalBounds();
        g.fillAll(juce::Colour(0xff1e1e1e));
        g.setColour(juce::Colour(0xff3a3a3a));
        g.drawRect(r, 1);
        auto stripe = r.removeFromTop(6);
        const juce::Colour colours[] { juce::Colour(0xff2bd9c3), juce::Colour(0xffb6f23a), ui::yellow, ui::accent };
        const int w = stripe.getWidth() / 4;
        for (int i = 0; i < 4; ++i)
        {
            g.setColour(colours[i]);
            g.fillRect(i == 3 ? stripe : stripe.removeFromLeft(w));
        }
        auto bottom = r.removeFromBottom(96).reduced(40, 0);
        auto top = r.reduced(40, 0);
        auto iconArea = top.removeFromLeft(220).withSizeKeepingCentre(220, 220);
        if (icon.isValid())
            g.drawImage(icon, iconArea.toFloat(), juce::RectanglePlacement::centred);
        top.removeFromLeft(36);
        auto text = top.withSizeKeepingCentre(top.getWidth(), 150);
        g.setColour(juce::Colours::white);
        g.setFont(ui::font(56.0f, true));
        g.drawText("GSUITE RACK", text.removeFromTop(60), juce::Justification::centredLeft, true);
        g.setColour(juce::Colour(0xffbdbdbd));
        g.setFont(ui::font(22.0f));
        g.drawText("Host VST3 para audio en vivo", text.removeFromTop(30), juce::Justification::centredLeft, true);
        text.removeFromTop(18);
        auto pills = text.removeFromTop(26);
        const juce::String labels[] { ui::t("Versión ") + juce::JUCEApplication::getInstance()->getApplicationVersion(),
                                      juce::SystemStats::getOperatingSystemName().upToFirstOccurrenceOf(" ", false, false) };
        for (const auto& label : labels)
        {
            const int width = (int) juce::GlyphArrangement::getStringWidth(ui::font(15.0f), label) + 28;
            ui::drawPill(g, pills.removeFromLeft(width).toFloat(), label, ui::text, 15.0f);
            pills.removeFromLeft(8);
        }
        auto statusRow = bottom.removeFromTop(24);
        g.setColour(ui::text);
        g.setFont(ui::font(15.0f));
        g.drawText(status, statusRow, juce::Justification::centredLeft, true);
        bottom.removeFromTop(6);
        auto barArea = bottom.removeFromTop(4).toFloat();
        g.setColour(juce::Colour(0xff333333));
        g.fillRoundedRectangle(barArea, 2.0f);
        g.setColour(ui::accent);
        g.fillRoundedRectangle(barArea.withWidth(barArea.getWidth() * (float) progress), 2.0f);
        bottom.removeFromTop(14);
        g.setColour(juce::Colour(0xff6e6e6e));
        g.setFont(ui::font(14.0f));
        g.drawText(ui::t("© 2026 GROBOT · Hecho en Costa Rica"), bottom.removeFromTop(20), juce::Justification::centredLeft);
    }

private:
    juce::Image icon;
    juce::String status { "Iniciando..." };
    double progress = 0.05;
};
