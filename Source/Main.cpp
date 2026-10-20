#include "MainComponent.h"
#include "PluginScanner.h"
#include "CrashDiagnostics.h"

class GSuiteApplication final : public juce::JUCEApplication
{
public:
    const juce::String getApplicationName() override { return "GSUITE RACK"; }
    const juce::String getApplicationVersion() override { return "0.4.0"; }
    bool moreThanOneInstanceAllowed() override
    {
        return getCommandLineParameterArray().contains(IsolatedPluginScanner::argument);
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
        gsuite::log("START GSUITE RACK 0.4");
        window = std::make_unique<Window>();
        if (args.size() == 3 && args[0] == "--gsuite-ui-test")
        {
            auto* main = dynamic_cast<MainComponent*>(window->getContentComponent());
            setApplicationReturnValue(main ? main->runUiTest(juce::File(args[1]), juce::File(args[2])) : 20);
            quit();
        }
    }
    void shutdown() override { window.reset(); }
    void systemRequestedQuit() override { quit(); }
private:
    class Window final : public juce::DocumentWindow
    {
    public:
        Window() : DocumentWindow("GSUITE RACK - Alpha", juce::Colour(0xff0d111b), allButtons)
        {
            setUsingNativeTitleBar(true); setContentOwned(new MainComponent(), true);
            setResizable(true, false); setResizeLimits(1120, 820, 2200, 1400);
            centreWithSize(getWidth(), getHeight()); setVisible(true);
        }
        void closeButtonPressed() override { juce::JUCEApplication::getInstance()->systemRequestedQuit(); }
    };
    std::unique_ptr<Window> window;
};
START_JUCE_APPLICATION(GSuiteApplication)
