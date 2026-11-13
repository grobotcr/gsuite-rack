#pragma once
#include "Engine.h"
#include "WaveShellScan.h"
#include "MidiRemote.h"
#include "MixingStationRemote.h"
#include "OverviewPluginHost.h"
#include "RackFinish.h"
#include "PatchPanel.h"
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
        juce::TextButton up { juce::String::fromUTF8("↑") }, down { juce::String::fromUTF8("↓") };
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
    class ActionButton final : public juce::TextButton
    {
    public:
        std::function<void()> onPopup;
        void mouseDown(const juce::MouseEvent& event) override
        {
            if (event.mods.isPopupMenu()) { if (onPopup) onPopup(); }
            else juce::TextButton::mouseDown(event);
        }
    };
    RackEngine engine;
    GsuiteMidiRemote midiRemote { engine };
    MixingStationRemote networkRemote;
    std::array<int, RackEngine::rackCount> lastPluginSlots {};
    void showNetworkSettings();
    void loadNetworkSettings();
    juce::String applyNetworkSettings(MixingStationRemote::Settings);
    void followNetworkChannel(int channel);
    Overview overview { *this };
    enum class Page { overview, rack, patch, show, sessions, settings };
    Page page = Page::overview;
    PatchPanel patchPanel { engine };
    std::array<juce::Slider, 16> overviewGains, overviewInputGains;
    class DockBackground final : public juce::Component
    {
        void paint(juce::Graphics& g) override
        {
            rackFinish::metal(g, getLocalBounds().toFloat(),
                              juce::Colour(0xff424447), juce::Colour(0xff222426));
        }
    };
    DockBackground dockBackground;
    juce::Label dockTitle;
    juce::TextButton dockClose { "Cerrar" };
    std::array<juce::TextButton, RackEngine::slotCount> dockSlots;
    OverviewPluginHost dockViewport { "Editor del plugin" };
    bool dockOpen = false;
    int dockSlot = -1;
    RackEngine::ChainSnapshot copiedChain;
    bool hasCopiedChain = false;
    void updateOverviewGains();
    juce::ComboBox rackCountSelector;
    juce::TextButton overviewTab { "OVERVIEW" }, rackTab { "RACK" },
        patchTab { "PATCH" }, showTab { "SHOW" }, sessionsTab { "SESIONES" },
        settingsTab { "AJUSTES" },
        bankA { "CANALES 01-16" }, bankB { "CANALES 17-32" }, diagnostics { juce::String::fromUTF8("Diagnóstico") },
        remoteSettings { "Ajustes / Red" };
    juce::ToggleButton safeEditors { "Editor seguro" };
    std::unique_ptr<WaveShellScan> wavesScan;
    bool overviewMode = true;
    int bank = 0;
    rackFinish::Theme theme;
    juce::ListBox rackList { "Racks", this };
    juce::TextButton audio { "Dispositivo" }, plugins { "Escanear VST3" },
        save { "Guardar" }, open { juce::String::fromUTF8("Abrir sesión") }, live { "ACTIVAR AUDIO" },
        stop { "SILENCIAR TODO" }, clearClip { "Borrar CLIP" };
    double cpuMeterValue = 0.0;
    juce::ProgressBar cpuMeter { cpuMeterValue };
    juce::Label cpuLabel;
    juce::Label latencySummary;
    std::array<ActionButton, RackEngine::macroCount> macroButtons;
    std::array<ActionButton, RackEngine::macroCount> showMacroButtons;
    std::array<ActionButton, RackEngine::hotPluginCount> hotButtons;
    std::array<ActionButton, RackEngine::muteGroupCount> groupButtons;
    juce::TextButton tapTempo { "TAP" }, snapshotSave { "GUARDAR SNAPSHOT" },
        snapshotRecall { "RECUPERAR SNAPSHOT" }, importKeys { "IMPORTAR TECLAS" },
        exportKeys { "EXPORTAR TECLAS" }, clearKeys { "BORRAR ASIGNACIONES" };
    juce::TextEditor tempoInput;
    juce::ComboBox snapshotSelector;
    juce::Label tempoLabel, settingsAudioLabel, settingsControlLabel, settingsSafetyLabel,
        showKeysLabel, showHotLabel, sessionNotesLabel;
    juce::TextEditor sessionNotes;
    juce::int64 lastTapMs = 0;
    std::array<juce::int64, 4> taps {};
    int tapCount = 0;
   #if JUCE_WINDOWS
    juce::uint64 lastIdleTime = 0, lastTotalTime = 0;
   #elif JUCE_MAC
    std::array<juce::uint32, 4> lastMacCpuTicks {};
    bool hasMacCpuSample = false;
   #endif
    int cpuTick = 0;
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

    int getNumRows() override { return engine.getActiveRackCount(); }
    int visibleColumns() const { return juce::jmin(16, engine.getActiveRackCount() - bank * 16); }
    void updateRackCountControls();
    void paintListBoxItem(int, juce::Graphics&, int, int, bool) override;
    void selectedRowsChanged(int) override;
    void timerCallback() override;
    void refresh();
    void updatePorts();
    void showAudio();
    void showPlugins();
    void choosePlugin(int slot);
    void openDock(int slot);
    void updateDock();
    void showOverviewRouting(int rack, bool input, juce::Rectangle<int> target);
    void showOverviewContext(int rack, juce::Rectangle<int> target);
    void showMacroMenu(int button);
    void runMacro(int button);
    void showGroupMenu(int group);
    void updateActionButtons();
    void setPage(Page);
    void showHotPicker(int);
    void runHot(int);
    void saveSnapshot(bool recall);
    void refreshSnapshots();
    void saveUiPreferences();
    void keyAssignments(bool exporting);
    void showRemoteSettings();
    void openEditor(int slot, bool forceGeneric = false);
    void setOverview(bool);
    void explainWaves();
    void wavesMenu(juce::Component& anchor);
    void startWavesScan(const juce::StringArray& paths = {});
    void session(bool saving);
    void message(const juce::String&);
    void closeEditors()
    {
        dockViewport.setViewedComponent(nullptr);
        dockSlot = -1;
        editors.clear();
        gsuite::editorMarker().deleteFile();
    }
    void makeButton(juce::Button&);
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MainComponent)
};
