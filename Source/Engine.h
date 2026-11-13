#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include <array>
#include <atomic>
#include "Routing.h"
#include "Diagnostics.h"

class RackEngine final : public juce::AudioIODeviceCallback, private juce::ChangeListener
{
public:
    static constexpr int rackCount = 32, slotCount = 8;
    struct Slot
    {
        std::unique_ptr<juce::AudioPluginInstance> plugin;
        juce::PluginDescription description;
        std::atomic<bool> bypass { false };
    };
    struct Rack
    {
        juce::String name;
        int channels = 1;
        std::array<int, 2> input { -1, -1 }, output { -1, -1 };
        std::atomic<float> gain { 1.0f }, inputGain { 1.0f }, inputPeak { 0 }, outputPeak { 0 };
        std::atomic<int> latencySamples { 0 };
        std::atomic<bool> bypass { false }, mute { false };
        juce::SmoothedValue<float> smoothedGain, smoothedInputGain;
        std::array<Slot, slotCount> slots;
        juce::AudioBuffer<float> buffer;
    };

    class HostPlayHead final : public juce::AudioPlayHead
    {
    public:
        juce::Optional<PositionInfo> getPosition() const override
        {
            PositionInfo p;
            p.setBpm(120.0); p.setTimeSignature(TimeSignature { 4, 4 });
            p.setTimeInSamples(samples.load()); p.setTimeInSeconds(samples.load() / rate.load());
            p.setPpqPosition(samples.load() / rate.load() * 2.0);
            p.setIsPlaying(playing.load()); p.setIsRecording(false); return p;
        }
        std::atomic<juce::int64> samples { 0 };
        std::atomic<double> rate { 48000.0 };
        std::atomic<bool> playing { false };
    };
    RackEngine();
    ~RackEngine() override;
    juce::String initialise();
    void disarm() { armed.store(false); playHead.playing = false; }
    juce::String arm();
    bool isArmed() const { return armed.load(); }
    int getActiveRackCount() const { return activeRackCount.load(); }
    bool setActiveRackCount(int count);
    juce::String loadPlugin(int rack, int slot, const juce::PluginDescription&);
    void removePlugin(int rack, int slot);
    void movePlugin(int rack, int from, int to);
    struct ChainSlot
    {
        juce::PluginDescription description;
        juce::MemoryBlock state;
        bool bypass = false;
        bool present = false;
    };
    struct ChainSnapshot
    {
        std::array<ChainSlot, slotCount> slots;
    };
    juce::String copyPluginChain(int rack, ChainSnapshot&);
    juce::String pastePluginChain(int rack, const ChainSnapshot&);
    juce::String setChannels(int rack, int channels);
    juce::String saveSession(const juce::File&);
    juce::String loadSession(const juce::File&);
    int latency(int rack) const;
    juce::File dataFolder() const;

    HostPlayHead playHead;
    juce::AudioDeviceManager deviceManager;
    juce::AudioPluginFormatManager formats;
    juce::KnownPluginList knownPlugins;
    std::array<std::unique_ptr<Rack>, rackCount> racks;
    std::atomic<double> sampleRate { 48000.0 }, cpu { 0.0 };
    std::atomic<int> blockSize { 256 }, inputLatency { 0 }, outputLatency { 0 };
    std::atomic<unsigned> droppedBlocks { 0 };
    std::atomic<float> outputPeak { 0.0f };
    std::atomic<bool> outputClipped { false };
    mutable juce::CriticalSection lock;

private:
    juce::String configure(juce::AudioPluginInstance&, int channels);
    void prepare(Rack&);
    void audioDeviceAboutToStart(juce::AudioIODevice*) override;
    void audioDeviceStopped() override;
    void changeListenerCallback(juce::ChangeBroadcaster*) override;
    void audioDeviceIOCallbackWithContext(const float* const*, int,
        float* const*, int, int, const juce::AudioIODeviceCallbackContext&) override;
    std::atomic<bool> armed { false };
    std::atomic<int> activeRackCount { rackCount };
    juce::MidiBuffer midi;
    gsuite::PortMap inputPortMap {}, outputPortMap {};
    int capacity = 256;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(RackEngine)
};