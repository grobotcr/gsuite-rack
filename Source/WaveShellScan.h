#pragma once
#include "PluginScanner.h"
#include "Diagnostics.h"

class WaveShellScan final : public juce::Thread
{
public:
    explicit WaveShellScan(juce::StringArray specific = {}) : juce::Thread("GSUITE WaveShell"), paths(std::move(specific)) {}
    ~WaveShellScan() override { signalThreadShouldExit(); waitForThreadToExit(-1); }
    std::vector<juce::PluginDescription> descriptions;
    juce::String report;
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
            juce::OwnedArray<juce::PluginDescription> found;
            const bool ok = scanner.findPluginTypesFor(format, found, path);
            report += path + ": "
                + (ok ? juce::String(found.size()) + " plugins" : "FALLO / revisa diagnostico.log") + "\n";
            if (ok && found.isEmpty())
                report += "  El WaveShell fue abierto, pero no devolvio plugins VST3. Compara el formato y la ruta en REAPER.\n";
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
