#pragma once
#include <juce_audio_utils/juce_audio_utils.h>

// Each candidate is inspected by a short-lived copy of the application.
// Scanning failures cannot corrupt the host's plugin-instance list.
class IsolatedPluginScanner final : public juce::KnownPluginList::CustomScanner
{
public:
    bool findPluginTypesFor(juce::AudioPluginFormat&,
        juce::OwnedArray<juce::PluginDescription>&, const juce::String&) override;
    static constexpr const char* argument = "--gsuite-scan";
    static int runWorker(const juce::StringArray&);
};
