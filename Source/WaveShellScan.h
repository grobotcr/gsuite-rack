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
        if (paths.isEmpty())
        {
            const auto roots = format.getDefaultLocationsToSearch();
            for (int i = 0; i < roots.getNumPaths(); ++i)
                for (const auto& file : roots[i].findChildFiles(
                    juce::File::findFiles | juce::File::findDirectories, true, "WaveShell*.vst3"))
                    paths.addIfNotAlreadyThere(file.getFullPathName());
        }
        report = "WaveShell encontrados: " + juce::String(paths.size()) + "\n";
        if (paths.isEmpty())
            report += "No se encontraron WaveShell VST3 en las carpetas estandar. "
                      "Comprueba C:\\Program Files\\Common Files\\VST3 y la instalacion VST3 de Waves Central. "
                      "Tambien puedes seleccionar un WaveShell instalado en otra ubicacion.\n";
        int cla = 0;
        for (const auto& path : paths)
        {
            if (threadShouldExit()) return;
            juce::OwnedArray<juce::PluginDescription> found;
            const bool ok = scanner.findPluginTypesFor(format, found, path);
            report += juce::File(path).getFileName() + ": "
                + (ok ? juce::String(found.size()) + " plugins" : "FALLO / revisa diagnostico.log") + "\n";
            for (const auto* desc : found)
            {
                descriptions.push_back(*desc);
                if (desc->name.containsIgnoreCase("CLA")) ++cla;
            }
        }
        report += "\nTotal detectados: " + juce::String((int) descriptions.size())
            + " | Nombres CLA: " + juce::String(cla)
            + "\nLos resultados dependen de los WaveShell instalados y las licencias activadas.";
        gsuite::diagnosticsFolder().getChildFile("waves-ultimo-escaneo.txt").replaceWithText(report);
        gsuite::log(report.replace("\n", " | "));
    }
};
