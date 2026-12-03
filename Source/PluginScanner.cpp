#include "PluginScanner.h"
#include "Diagnostics.h"
#include "WaveShellScan.h"

namespace
{
struct ScanFiles
{
    juce::File request { juce::File::createTempFile(".gsuite-scan.xml") };
    juce::File response { request.getSiblingFile(request.getFileName() + ".result") };
    ~ScanFiles() { request.deleteFile(); response.deleteFile(); }
};
}

bool IsolatedPluginScanner::findPluginTypesFor(juce::AudioPluginFormat& format,
    juce::OwnedArray<juce::PluginDescription>& results, const juce::String& path)
{
    if (format.getName() != "VST3" || shouldExit()) return false;
    gsuite::log("SCAN begin: " + path);
    // A large Waves shell makes JUCE instantiate every class, which can take many
    // minutes. When REAPER has already verified the shell, use its class list.
    if (juce::File(path).getFileName().startsWithIgnoreCase("WaveShell"))
    {
        const auto cached = WaveShellScan::descriptionsFromReaper(juce::File(path));
        if (cached.size() >= 50)
        {
            for (const auto& desc : cached) results.add(new juce::PluginDescription(desc));
            gsuite::log("SCAN found " + juce::String((int) cached.size()) + " from REAPER cache: " + path);
            return true;
        }
    }
    ScanFiles files;
    juce::XmlElement request("GSUITE_SCAN");
    request.setAttribute("path", path);
    if (!request.writeTo(files.request)) return false;
    juce::StringArray args;
    args.add(juce::File::getSpecialLocation(juce::File::currentExecutableFile).getFullPathName());
    args.add(argument); args.add(files.request.getFullPathName()); args.add(files.response.getFullPathName());
    juce::ChildProcess worker;
    if (!worker.start(args, 0)) return false;
    const double deadline = juce::Time::getMillisecondCounterHiRes() + 300000.0;
    while (worker.isRunning())
    {
        const auto* current = juce::Thread::getCurrentThread();
        if (shouldExit() || (current && current->threadShouldExit()) || juce::Time::getMillisecondCounterHiRes() > deadline)
        {
            gsuite::log("SCAN cancelled/timeout: " + path);
            worker.kill(); worker.waitForProcessToFinish(1000);
            return false;
        }
        juce::Thread::sleep(20);
    }
    if (worker.getExitCode() != 0 || files.response.getSize() > 16 * 1024 * 1024)
    { gsuite::log("SCAN failed exit " + juce::String((int) worker.getExitCode()) + ": " + path); return false; }
    auto response = juce::XmlDocument::parse(files.response);
    if (!response || !response->hasTagName("GSUITE_SCAN_RESULT")) return false;
    juce::OwnedArray<juce::PluginDescription> staged;
    for (auto* item : response->getChildIterator())
    {
        auto description = std::make_unique<juce::PluginDescription>();
        if (!description->loadFromXml(*item) || description->pluginFormatName != "VST3") return false;
        staged.add(description.release());
    }
    gsuite::log("SCAN found " + juce::String(staged.size()) + ": " + path);
    while (!staged.isEmpty()) results.add(staged.removeAndReturn(0));
    return true;
}

int IsolatedPluginScanner::runWorker(const juce::StringArray& args)
{
    if (args.size() != 3) return 2;
    const juce::File input(args[1]), output(args[2]);
    if (input.getSize() <= 0 || input.getSize() > 1024 * 1024) return 3;
    auto request = juce::XmlDocument::parse(input);
    if (!request || !request->hasTagName("GSUITE_SCAN")) return 4;
    const auto path = request->getStringAttribute("path");
    if (path.isEmpty()) return 5;
    juce::VST3PluginFormat format;
    juce::OwnedArray<juce::PluginDescription> descriptions;
    format.findAllTypesForFile(descriptions, path);
    juce::XmlElement result("GSUITE_SCAN_RESULT");
    for (const auto* description : descriptions)
        result.addChildElement(description->createXml().release());
    return result.writeTo(output) ? 0 : 6;
}
