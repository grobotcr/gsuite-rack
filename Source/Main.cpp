#include "MainComponent.h"
#include "PluginScanner.h"
#include "CrashDiagnostics.h"
#include "Splash.h"

class GSuiteApplication final : public juce::JUCEApplication
{
public:
    const juce::String getApplicationName() override { return "GSUITE RACK"; }
    const juce::String getApplicationVersion() override { return "0.4.0"; }
    bool moreThanOneInstanceAllowed() override
    {
        return getCommandLineParameterArray().contains(IsolatedPluginScanner::argument)
            || getCommandLineParameterArray().contains("--gsuite-probe-waves");
    }
    void initialise(const juce::String&) override
    {
        gsuite::installCrashDiagnostics();
        const auto args = getCommandLineParameterArray();
        if (!args.isEmpty() && args[0] == IsolatedPluginScanner::argument)
        {
            setApplicationReturnValue(IsolatedPluginScanner::runWorker(args));
            quit();
            return;
        }
        if (args.size() == 3 && args[0] == "--gsuite-probe-waves")
        {
            const auto shell = juce::File(args[1]);
            const auto candidates = WaveShellScan::descriptionsFromReaper(shell);
            const auto item = std::find_if(candidates.begin(), candidates.end(),
                [&](const auto& desc) { return desc.name.equalsIgnoreCase(args[2]); });
            if (item == candidates.end()) { gsuite::log("PROBE missing class: " + args[2]); setApplicationReturnValue(40); quit(); return; }
            RackEngine probe;
            const auto error = probe.initialise();
            if (error.isNotEmpty()) { gsuite::log("PROBE audio error: " + error); setApplicationReturnValue(41); quit(); return; }
            const auto load = probe.loadPlugin(0, 0, *item);
            gsuite::log("PROBE " + item->name + (load.isEmpty() ? " loaded" : " failed: " + load));
            setApplicationReturnValue(load.isEmpty() ? 0 : 42);
            quit();
            return;
        }
        gsuite::log("START GSUITE RACK 0.4");
        if (args.size() == 3 && args[0] == "--gsuite-ui-test")
        {
            window = std::make_unique<Window>();
            auto* main = dynamic_cast<MainComponent*>(window->getContentComponent());
            setApplicationReturnValue(main ? main->runUiTest(juce::File(args[1]), juce::File(args[2])) : 20);
            quit();
            return;
        }
        // Start-up screen: the main window is built behind it, then shown.
        splash = std::make_unique<SplashWindow>();
        splash->setStatus(juce::String::fromUTF8("Iniciando el motor de audio…"), 0.15);
        startedAt = juce::Time::getMillisecondCounter();
        juce::Timer::callAfterDelay(120, [this]
        {
            if (splash == nullptr) return;
            splash->setStatus(juce::String::fromUTF8("Cargando la lista de plugins VST3…"), 0.45);
            content = std::make_unique<MainComponent>();
            const int count = content->pluginCount();
            splash->setStatus(juce::String(count) + juce::String::fromUTF8(" plugins VST3 disponibles · preparando 32 racks…"), 0.85);
            const auto elapsed = (int) (juce::Time::getMillisecondCounter() - startedAt);
            juce::Timer::callAfterDelay(juce::jmax(300, 1800 - elapsed), [this]
            {
                if (splash != nullptr) splash->setStatus("Listo", 1.0);
                juce::Timer::callAfterDelay(180, [this]
                {
                    if (content != nullptr) { window = std::make_unique<Window>(content.release()); window->toFront(true); }
                    splash.reset();
                });
            });
        });
    }
    void shutdown() override { splash.reset(); window.reset(); content.reset(); }
    void systemRequestedQuit() override { quit(); }
private:
    class Window final : public juce::DocumentWindow
    {
    public:
        explicit Window(MainComponent* content = new MainComponent())
            : DocumentWindow("GSUITE RACK", juce::Colour(0xff1b1b1b), allButtons)
        {
            setUsingNativeTitleBar(true); setContentOwned(content, true);
            setResizable(true, false); setResizeLimits(1120, 820, 2600, 1600);
            centreWithSize(getWidth(), getHeight()); setVisible(true);
        }
        void closeButtonPressed() override { juce::JUCEApplication::getInstance()->systemRequestedQuit(); }
    };
    std::unique_ptr<Window> window;
    std::unique_ptr<SplashWindow> splash;
    std::unique_ptr<MainComponent> content;
    juce::uint32 startedAt = 0;
};
START_JUCE_APPLICATION(GSuiteApplication)
