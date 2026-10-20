#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
namespace gsuite {
inline juce::File diagnosticsFolder()
{
    auto f = juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory).getChildFile("GSUITE RACK");
    f.createDirectory(); return f;
}
inline void log(const juce::String& event)
{
    diagnosticsFolder().getChildFile("diagnostico.log").appendText(
        juce::Time::getCurrentTime().toISO8601(true) + " " + event + "\n");
}
inline juce::File editorMarker() { return diagnosticsFolder().getChildFile("editor-pendiente.txt"); }
}
