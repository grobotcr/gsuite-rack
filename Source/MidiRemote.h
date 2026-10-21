#pragma once
#include "Engine.h"

// Receives MIDI CC from a custom Mixing Station layout routed through a MIDI input.
// MIDI channels: 1=input trim, 2=output trim, 3=mute, 4=rack bypass.
// Controllers 0..31 address GSUITE channels 1..32.
class GsuiteMidiRemote final : private juce::MidiInputCallback
{
public:
    explicit GsuiteMidiRemote(RackEngine& target) : engine(target) {}
    ~GsuiteMidiRemote() override { stop(); }
    juce::String start(const juce::String& identifier)
    {
        stop();
        auto opened = juce::MidiInput::openDevice(identifier, this);
        if (!opened) return "No se pudo abrir el puerto MIDI seleccionado.";
        name = opened->getName();
        input = std::move(opened);
        input->start();
        return {};
    }
    void stop()
    {
        if (input) input->stop();
        input.reset();
        name.clear();
    }
    bool active() const { return input != nullptr; }
    juce::String getName() const { return name; }
    int takeSelectedRack() { return requestedRack.exchange(-1); }
private:
    void handleIncomingMidiMessage(juce::MidiInput*, const juce::MidiMessage& msg) override
    {
        if (!msg.isController()) return;
        const int index = msg.getControllerNumber();
        const int channel = msg.getChannel();
        if (channel == 5 && index == 0)
        {
            if (msg.getControllerValue() < engine.getActiveRackCount())
                requestedRack = msg.getControllerValue();
            return;
        }
        if (index < 0 || index >= engine.getActiveRackCount()) return;
        if (channel < 1 || channel > 4) return;
        auto& rack = *engine.racks[(size_t) index];
        const int value = msg.getControllerValue();
        if (channel == 1 || channel == 2)
        {
            const float dB = -60.0f + 72.0f * (float) value / 127.0f;
            const float level = juce::Decibels::decibelsToGain(dB);
            if (channel == 1) rack.inputGain = level;
            else rack.gain = level;
        }
        if (channel == 3) rack.mute = value >= 64;
        if (channel == 4) rack.bypass = value >= 64;
    }
    RackEngine& engine;
    std::unique_ptr<juce::MidiInput> input;
    juce::String name;
    std::atomic<int> requestedRack { -1 };
};