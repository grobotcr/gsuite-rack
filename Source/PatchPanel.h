#pragma once
#include "Engine.h"
#include "RackFinish.h"

// One scrollable view of every physical route. Selecting a port disarms audio,
// just as the per-channel routing controls do.
class PatchPanel final : public juce::Component
{
public:
    explicit PatchPanel(RackEngine& target) : engine(target)
    {
        addAndMakeVisible(viewport);
        viewport.setViewedComponent(&grid, false);
        grid.owner = this;
        for (int row = 0; row < RackEngine::rackCount; ++row)
            for (int col = 0; col < 4; ++col)
            {
                auto& box = ports[(size_t) row][(size_t) col];
                grid.addAndMakeVisible(box);
                box.onChange = [this, row, col]
                {
                    if (refreshing || row >= engine.getActiveRackCount()) return;
                    engine.disarm();
                    const juce::ScopedLock guard(engine.lock);
                    auto& rack = *engine.racks[(size_t) row];
                    (col < 2 ? rack.input : rack.output)[(size_t) (col % 2)] =
                        ports[(size_t) row][(size_t) col].getSelectedId() - 2;
                };
            }
        refresh();
    }
    ~PatchPanel() override { viewport.setViewedComponent(nullptr); }

    void refresh()
    {
        refreshing = true;
        auto* device = engine.deviceManager.getCurrentAudioDevice();
        const auto ins = device ? device->getInputChannelNames() : juce::StringArray();
        const auto outs = device ? device->getOutputChannelNames() : juce::StringArray();
        for (int row = 0; row < RackEngine::rackCount; ++row)
        {
            const auto& rack = *engine.racks[(size_t) row];
            for (int col = 0; col < 4; ++col)
            {
                auto& box = ports[(size_t) row][(size_t) col];
                box.clear(juce::dontSendNotification);
                box.addItem("Sin conectar", 1);
                const auto& names = col < 2 ? ins : outs;
                for (int port = 0; port < names.size() && port < 1023; ++port)
                    box.addItem(juce::String(port + 1) + "  " + names[port], port + 2);
                box.setSelectedId((col < 2 ? rack.input : rack.output)[(size_t) (col % 2)] + 2,
                                  juce::dontSendNotification);
                box.setEnabled(row < engine.getActiveRackCount() && col % 2 < rack.channels);
            }
        }
        grid.setSize(juce::jmax(880, viewport.getWidth() - 12),
                     46 + 43 * engine.getActiveRackCount());
        grid.resized();
        refreshing = false;
        repaint();
    }

    void resized() override
    {
        viewport.setBounds(getLocalBounds().reduced(16).withTrimmedTop(52));
        grid.setSize(juce::jmax(880, viewport.getWidth() - 12),
                     46 + 43 * engine.getActiveRackCount());
        grid.resized();
    }

    void paint(juce::Graphics& g) override
    {
        rackFinish::metal(g, getLocalBounds().toFloat(), juce::Colour(0xff393c3c), juce::Colour(0xff202323));
        g.setColour(rackFinish::amber); g.setFont(rackFinish::lettering(19.0f, true));
        g.drawText("PATCH  /  ENTRADAS Y SALIDAS", 24, 12, getWidth() - 48, 27,
                   juce::Justification::centredLeft);
        g.setColour(juce::Colour(0xffd2cfbf)); g.setFont(11.0f);
        g.drawText("Al cambiar una ruta, el audio se silencia. Revisa los puertos antes de activarlo.",
                   25, 37, getWidth() - 50, 15, juce::Justification::centredLeft);
    }

private:
    struct Grid final : juce::Component
    {
        PatchPanel* owner = nullptr;
        void paint(juce::Graphics& g) override
        {
            if (!owner) return;
            g.fillAll(juce::Colour(0xff191c1c));
            const int labelsX = 184, width = (getWidth() - labelsX - 16) / 4;
            g.setColour(rackFinish::amber); g.setFont(rackFinish::lettering(12.0f, true));
            for (int col = 0; col < 4; ++col)
                g.drawText((col < 2 ? "ENTRADA " : "SALIDA ") + juce::String(col % 2 ? "R" : "L"),
                           labelsX + col * width, 8, width - 10, 28, juce::Justification::centred);
            for (int row = 0; row < owner->engine.getActiveRackCount(); ++row)
            {
                const int y = 44 + row * 43;
                if (row % 2 == 0) { g.setColour(juce::Colour(0xff2c3030)); g.fillRect(0, y, getWidth(), 42); }
                g.setColour(juce::Colour(0xffdedbcf)); g.setFont(12.0f);
                g.drawFittedText(juce::String(row + 1).paddedLeft('0', 2) + "  "
                    + owner->engine.racks[(size_t) row]->name, 12, y + 4, 167, 32,
                    juce::Justification::centredLeft, 1);
            }
        }
        void resized() override
        {
            if (!owner) return;
            const int left = 184, width = (getWidth() - left - 16) / 4;
            for (int row = 0; row < RackEngine::rackCount; ++row)
                for (int col = 0; col < 4; ++col)
                {
                    auto& box = owner->ports[(size_t) row][(size_t) col];
                    box.setVisible(row < owner->engine.getActiveRackCount());
                    box.setBounds(left + col * width + 3, 48 + row * 43, width - 10, 30);
                }
        }
    };
    RackEngine& engine;
    juce::Viewport viewport;
    Grid grid;
    std::array<std::array<juce::ComboBox, 4>, RackEngine::rackCount> ports;
    bool refreshing = false;
};
