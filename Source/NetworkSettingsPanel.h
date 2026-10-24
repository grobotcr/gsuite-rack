#pragma once
#include "MixingStationRemote.h"
#include <juce_gui_basics/juce_gui_basics.h>

class NetworkSettingsPanel final : public juce::Component, private juce::Timer
{
public:
    using Settings = MixingStationRemote::Settings;
    NetworkSettingsPanel(const Settings& initial, int rackCount,
                         std::function<juce::String(Settings)> onApply,
                         std::function<juce::String()> getStatus)
        : apply(std::move(onApply)), readStatus(std::move(getStatus))
    {
        addAndMakeVisible(help);
        help.setText(juce::String::fromUTF8(
            "En Mixing Station de escritorio: Ajustes globales > HTTP REST. Conecta la consola y activa "
            "el seguimiento de selección (o de Solo/PAFL, según el modelo). "
            "Si ambas apps están en este equipo, conserva 127.0.0.1. Usa el puerto REST configurado. "
            "Esta conexión no utiliza ProLink."), juce::dontSendNotification);
        help.setJustificationType(juce::Justification::topLeft);
        addAndMakeVisible(enabled); enabled.setButtonText("Seguir canal por red");
        enabled.setToggleState(initial.enabled, juce::dontSendNotification);
        addAndMakeVisible(openPlugin);
        openPlugin.setButtonText(juce::String::fromUTF8("Abrir último plugin del rack"));
        openPlugin.setToggleState(initial.openPlugin, juce::dontSendNotification);
        addAndMakeVisible(addressLabel); addressLabel.setText(juce::String::fromUTF8("Dirección de Mixing Station:"), juce::dontSendNotification);
        addAndMakeVisible(address); address.setText(initial.address, false);
        addAndMakeVisible(status); status.setJustificationType(juce::Justification::centredLeft);
        addAndMakeVisible(mappingTitle);
        mappingTitle.setText(juce::String::fromUTF8("Canal de entrada de la consola → Rack de G-RACK"), juce::dontSendNotification);
        addAndMakeVisible(viewport); viewport.setViewedComponent(&mapping, false);
        for (int i = 0; i < MixingStationRemote::channelCount; ++i)
        {
            auto& label = labels[(size_t) i]; auto& box = racks[(size_t) i];
            mapping.addAndMakeVisible(label); mapping.addAndMakeVisible(box);
            label.setText("Canal " + juce::String(i + 1), juce::dontSendNotification);
            box.addItem("No seguir", 1);
            for (int rack = 0; rack < 32; ++rack)
            {
                box.addItem("Rack " + juce::String(rack + 1) + (rack >= rackCount ? " (inactivo)" : ""), rack + 2);
                box.setItemEnabled(rack + 2, rack < rackCount);
            }
            box.setSelectedId(initial.racks[(size_t) i] + 2, juce::dontSendNotification);
        }
        addAndMakeVisible(identity); identity.setButtonText("Asignar 1 a 1");
        identity.onClick = [this, rackCount]
        { for (int i = 0; i < MixingStationRemote::channelCount; ++i) racks[(size_t) i].setSelectedId(i < rackCount ? i + 2 : 1); };
        addAndMakeVisible(save); save.setButtonText("Aplicar");
        save.onClick = [this]
        {
            Settings next;
            next.address = address.getText(); next.enabled = enabled.getToggleState();
            next.openPlugin = openPlugin.getToggleState();
            for (int i = 0; i < MixingStationRemote::channelCount; ++i)
                next.racks[(size_t) i] = racks[(size_t) i].getSelectedId() - 2;
            error = apply(next); updateStatus();
        };
        addAndMakeVisible(close); close.setButtonText("Cerrar");
        close.onClick = [this] { if (auto* dialog = findParentComponentOfClass<juce::DialogWindow>()) dialog->exitModalState(0); };
        setSize(660, 640); startTimerHz(2); updateStatus();
    }
    ~NetworkSettingsPanel() override { viewport.setViewedComponent(nullptr, false); }
    void resized() override
    {
        auto area = getLocalBounds().reduced(16);
        help.setBounds(area.removeFromTop(105));
        enabled.setBounds(area.removeFromTop(30)); openPlugin.setBounds(area.removeFromTop(30));
        addressLabel.setBounds(area.removeFromTop(24)); address.setBounds(area.removeFromTop(30));
        status.setBounds(area.removeFromTop(38)); mappingTitle.setBounds(area.removeFromTop(27));
        auto buttons = area.removeFromBottom(36);
        close.setBounds(buttons.removeFromRight(100)); buttons.removeFromRight(8);
        save.setBounds(buttons.removeFromRight(100)); identity.setBounds(buttons.removeFromLeft(150));
        area.removeFromBottom(10); viewport.setBounds(area);
        mapping.setSize(juce::jmax(100, viewport.getWidth() - 20), MixingStationRemote::channelCount / 2 * 34);
        const int columnWidth = mapping.getWidth() / 2;
        for (int i = 0; i < MixingStationRemote::channelCount; ++i)
        {
            const int x = i / 32 * columnWidth, y = i % 32 * 34;
            labels[(size_t) i].setBounds(x, y, 85, 28);
            racks[(size_t) i].setBounds(x + 85, y, columnWidth - 95, 28);
        }
    }
private:
    void timerCallback() override { updateStatus(); }
    void updateStatus()
    {
        status.setText(error.isNotEmpty() ? error : readStatus(), juce::dontSendNotification);
        status.setColour(juce::Label::textColourId, error.isNotEmpty() ? juce::Colours::orange : juce::Colours::lightgreen);
    }
    std::function<juce::String(Settings)> apply;
    std::function<juce::String()> readStatus;
    juce::String error;
    juce::Label help, addressLabel, mappingTitle, status;
    juce::TextEditor address;
    juce::ToggleButton enabled, openPlugin;
    juce::TextButton save, close, identity;
    juce::Component mapping;
    juce::Viewport viewport;
    std::array<juce::Label, MixingStationRemote::channelCount> labels;
    std::array<juce::ComboBox, MixingStationRemote::channelCount> racks;
};
