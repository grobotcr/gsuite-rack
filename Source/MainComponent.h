#pragma once
#include "Engine.h"
#include "WaveShellScan.h"
#include <juce_gui_extra/juce_gui_extra.h>

class MainComponent final : public juce::Component, private juce::Timer,
                            private juce::ListBoxModel
{
public:
    MainComponent();
    ~MainComponent() override;
    void paint(juce::Graphics&) override;
    void resized() override;
    int runUiTest(const juce::File& plugin, const juce::File& image);
private:
    class PluginWindow final : public juce::DocumentWindow
    {
    public:
        PluginWindow(juce::AudioPluginInstance&, bool generic);
        ~PluginWindow() override { clearContentComponent(); }
        float getDesktopScaleFactor() const override { return 1.0f; }
        juce::AudioPluginInstance* processor = nullptr;
        bool genericEditor = true;
        void closeButtonPressed() override { setVisible(false); }
    };
    struct SlotRow
    {
        juce::TextButton choose { "+ Cargar VST3" }, edit { "Abrir" }, remove { "X" };
        juce::TextButton up { "↑" }, down { "↓" };
        juce::TextButton parameters { "PARAM" };
        juce::ToggleButton bypass { "Bypass" };
    };
    class Overview final : public juce::Component
    {
    public:
        explicit Overview(MainComponent& o) : owner(o) {}
        void paint(juce::Graphics&) override;
        void mouseDown(const juce::MouseEvent&) override;
    private:
        MainComponent& owner;
    };
    RackEngine engine;
    Overview overview { *this };
    std::array<juce::Slider, 16> overviewGains;
    void updateOverviewGains();
    juce::TextButton overviewTab { "OVERVIEW" }, rackTab { "RACK" },
        bankA { "CANALES 01-16" }, bankB { "CANALES 17-32" }, diagnostics { "Diagnostico" },
        wavesHelp { "Waves / CLA" };
    juce::ToggleButton safeEditors { "Editor seguro" };
    std::unique_ptr<WaveShellScan> wavesScan;
    bool overviewMode = true;
    int bank = 0;
    juce::LookAndFeel_V4 theme;
    juce::ListBox rackList { "Racks", this };
    juce::TextButton audio { "Dispositivo" }, plugins { "Escanear VST3" },
        save { "Guardar" }, open { "Abrir sesion" }, live { "ACTIVAR AUDIO" },
        stop { "SILENCIAR TODO" }, clearClip { "Borrar CLIP" };
    juce::Label title, subtitle, rackTitle, routingTitle, inputLabel, outputLabel,
        gainLabel, status, meter, latencyLabel;
    juce::TextEditor rackName;
    juce::ComboBox mode;
    std::array<juce::ComboBox, 2> inputs, outputs;
    juce::ToggleButton rackBypass { "Bypass rack" }, mute { "Mute" };
    juce::Slider gain;
    std::array<SlotRow, RackEngine::slotCount> rows;
    std::vector<std::unique_ptr<PluginWindow>> editors;
    std::unique_ptr<juce::FileChooser> chooser;
    juce::Component::SafePointer<juce::Component> devicePanel, pluginPanel;
    int selected = 0;
    bool refreshing = false;
    juce::String deviceSignature, notice;

    int getNumRows() override { return RackEngine::rackCount; }
    void paintListBoxItem(int, juce::Graphics&, int, int, bool) override;
    void selectedRowsChanged(int) override;
    void timerCallback() override;
    void refresh();
    void updatePorts();
    void showAudio();
    void showPlugins();
    void choosePlugin(int slot);
    void openEditor(int slot, bool forceGeneric = false);
    void setOverview(bool);
    void explainWaves();
    void wavesMenu();
    void startWavesScan(const juce::StringArray& paths = {});
    void session(bool saving);
    void message(const juce::String&);
    void closeEditors() { editors.clear(); gsuite::editorMarker().deleteFile(); }
    void makeButton(juce::Button&);
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MainComponent)
};
