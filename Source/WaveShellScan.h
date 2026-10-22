#pragma once
#include "PluginScanner.h"
#include "Diagnostics.h"
#include <cstdint>

class WaveShellScan final : public juce::Thread
{
public:
    explicit WaveShellScan(juce::StringArray specific = {}) : juce::Thread("GSUITE WaveShell"), paths(std::move(specific)) {}
    ~WaveShellScan() override { signalThreadShouldExit(); waitForThreadToExit(-1); }
    std::vector<juce::PluginDescription> descriptions;
    juce::String report;
    static std::vector<juce::PluginDescription> descriptionsFromReaper([[maybe_unused]] const juce::File& shell)
    {
        std::vector<juce::PluginDescription> result;
       #if JUCE_WINDOWS
        if (!shell.existsAsFile() || !shell.getFileName().startsWithIgnoreCase("WaveShell")
            || !shell.hasFileExtension(".vst3")) return result;
        const auto cache = juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
            .getChildFile("REAPER").getChildFile("reaper-vstplugins64.ini");
        if (!cache.existsAsFile() || cache.getSize() > 16 * 1024 * 1024) return result;
        const auto prefix = shell.getFileName().replaceCharacter(' ', '_').replaceCharacter('-', '_') + "<";
        for (const auto& line : juce::StringArray::fromLines(cache.loadFileAsString()))
        {
            if (!line.startsWithIgnoreCase(prefix) || line.contains("!!!VSTi")) continue;
            const auto brace = line.indexOfChar('{');
            if (brace < 0 || brace + 33 >= line.length() || line[brace + 33] != ',') continue;
            const auto cid = line.substring(brace + 1, brace + 33);
            if (cid.length() != 32 || !cid.containsOnly("0123456789abcdefABCDEF")) continue;
            auto name = line.substring(brace + 34).upToFirstOccurrenceOf(" (Waves)", false, false).trim();
            if (name.isEmpty() || name.length() > 128) continue;
            // JUCE hashes the four normalised VST3 class ID words with multiplier 31.
            // This was cross-checked against all 24 scanned V15.9 IDs on the target PC.
            std::uint32_t uid = 0;
            for (int word = 0; word < 4; ++word)
                uid = uid * 31u + static_cast<std::uint32_t>(cid.substring(word * 8, word * 8 + 8).getHexValue32());
            juce::PluginDescription desc;
            desc.name = name; desc.descriptiveName = name;
            desc.fileOrIdentifier = shell.getFullPathName();
            desc.pluginFormatName = "VST3"; desc.manufacturerName = "Waves";
            desc.version = shell.getFileName().fromFirstOccurrenceOf(" ", false, false)
                .upToFirstOccurrenceOf("_", false, false);
            desc.category = "Fx";
            desc.uniqueId = static_cast<int>(uid);
            desc.numInputChannels = name.containsIgnoreCase("Mono") && !name.containsIgnoreCase("Stereo") ? 1 : 2;
            desc.numOutputChannels = name.containsIgnoreCase("Mono") && !name.containsIgnoreCase("Stereo") ? 1 : 2;
            desc.lastFileModTime = shell.getLastModificationTime();
            desc.lastInfoUpdateTime = juce::Time::getCurrentTime();
            result.push_back(std::move(desc));
        }
       #endif
        return result;
    }
private:
    juce::StringArray paths;
    void run() override
    {
        juce::VST3PluginFormat format;
        IsolatedPluginScanner scanner;
        juce::StringArray searchedRoots;
        if (paths.isEmpty())
        {
            juce::FileSearchPath roots = format.getDefaultLocationsToSearch();
           #if JUCE_WINDOWS
            for (const auto& variable : { "CommonProgramFiles", "CommonProgramW6432", "CommonProgramFiles(x86)" })
            {
                const auto directory = juce::SystemStats::getEnvironmentVariable(variable, {});
                if (directory.isNotEmpty())
                    roots.add(juce::File(directory).getChildFile("VST3").getFullPathName());
            }
            // REAPER can use custom VST3 paths. Use the same folders when available.
            const auto reaper = juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
                .getChildFile("REAPER");
            const auto settings = reaper.getChildFile("reaper.ini");
            for (auto line : juce::StringArray::fromLines(settings.loadFileAsString()))
                if (line.trimStart().startsWithIgnoreCase("vstpath64="))
                {
                    juce::StringArray custom;
                    custom.addTokens(line.fromFirstOccurrenceOf("=", false, false), ";", "\"");
                    for (const auto& folder : custom)
                        if (folder.trim().isNotEmpty()) roots.add(folder.trim().unquoted());
                }
            // REAPER's cache contains concrete WaveShell paths even if a custom root is omitted.
            for (auto line : juce::StringArray::fromLines(reaper.getChildFile("reaper-vstplugins64.ini").loadFileAsString()))
            {
                const auto candidate = line.upToFirstOccurrenceOf("=", false, false).trim().unquoted();
                if (juce::File::isAbsolutePath(candidate)
                    && juce::File(candidate).getFileName().startsWithIgnoreCase("WaveShell")
                    && juce::File(candidate).hasFileExtension(".vst3")
                    && juce::File(candidate).exists())
                    paths.addIfNotAlreadyThere(candidate);
            }
           #endif
            for (int i = 0; i < roots.getNumPaths(); ++i)
            {
                const auto root = roots[i];
                if (!root.isDirectory()) continue;
                searchedRoots.addIfNotAlreadyThere(root.getFullPathName());
                for (const auto& file : root.findChildFiles(
                    juce::File::findFiles | juce::File::findDirectories, true, "WaveShell*.vst3"))
                    paths.addIfNotAlreadyThere(file.getFullPathName());
            }
        }
        report = "WaveShell VST3 encontrados: " + juce::String(paths.size()) + "\n";
        for (const auto& root : searchedRoots)
            report += "Carpeta revisada: " + root + "\n";
        if (paths.isEmpty())
            report += "No hay archivos WaveShell VST3 detectables. Compara el tipo VST3 y la ruta "
                      "del plugin en REAPER. La carpeta Plug-Ins V15 contiene componentes, "
                      "pero el host necesita el WaveShell x64.vst3.\n";
        int cla = 0;
        for (const auto& path : paths)
        {
            if (threadShouldExit()) return;
            // Large Waves V15 shells can take longer than five minutes when JUCE
            // instantiates every class just to inspect its bus layout.
            // REAPER already verified the class IDs; actual loading is still done
            // by JUCE against the live WaveShell factory.
            const auto cached = descriptionsFromReaper(juce::File(path));
            if (cached.size() >= 50)
            {
                report += path + ": " + juce::String((int) cached.size())
                    + juce::String::fromUTF8(" plugins de la caché VST3 de REAPER (se verifican al abrir)\n");
                for (const auto& desc : cached)
                {
                    descriptions.push_back(desc);
                    if (desc.name.containsIgnoreCase("CLA")) ++cla;
                }
                continue;
            }
            juce::OwnedArray<juce::PluginDescription> found;
            const bool ok = scanner.findPluginTypesFor(format, found, path);
            report += path + ": "
                + (ok ? juce::String(found.size()) + " plugins" : "FALLO / revisa diagnostico.log") + "\n";
            if (ok && found.isEmpty())
                report += juce::String::fromUTF8("  El WaveShell fue abierto, pero no devolvió plugins VST3. Compara el formato y la ruta en REAPER.\n");
            for (const auto* desc : found)
            {
                descriptions.push_back(*desc);
                if (desc->name.containsIgnoreCase("CLA"))
                {
                    ++cla;
                    report += "  CLA detectado: " + desc->name + "\n";
                }
            }
        }
        report += "\nTotal detectados: " + juce::String((int) descriptions.size())
            + " | Nombres CLA: " + juce::String(cla)
            + "\nLos resultados dependen de los WaveShell instalados y las licencias activadas.";
        gsuite::diagnosticsFolder().getChildFile("waves-ultimo-escaneo.txt").replaceWithText(report);
        gsuite::log(report.replace("\n", " | "));
    }
};