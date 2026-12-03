#pragma once
#include "Engine.h"
#include "WaveShellScan.h"
#include "Theme.h"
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
    int pluginCount() const { return engine.knownPlugins.getNumTypes(); }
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

    // Mixer view: 16 channel strips plus the output sum, painted in one component.
    class Overview final : public juce::Component
    {
    public:
        explicit Overview(MainComponent& o) : owner(o) {}
        void paint(juce::Graphics&) override;
        void mouseDown(const juce::MouseEvent&) override;
        static constexpr int masterWidth = 96;
        struct Strip { juce::Rectangle<float> column, tab, slots, input, output, gain, peak, meter, fader, on, select; };
        Strip strip(int column) const;
        juce::Rectangle<float> clipArea() const;
    private:
        MainComponent& owner;
    };

    // Plugin chain of the selected rack, shown under the mixer.
    class ChainPanel final : public juce::Component
    {
    public:
        explicit ChainPanel(MainComponent&);
        void paint(juce::Graphics&) override;
        void resized() override;
        void mouseUp(const juce::MouseEvent&) override;
        void update();
        juce::Rectangle<int> addArea, vuArea;
    private:
        struct Card { juce::TextButton power, left { "<" }, right { ">" }, remove { "x" },
                      parameters { "PARAM" }, open { "ABRIR" }; juce::Rectangle<int> bounds; };
        MainComponent& owner;
        std::array<Card, RackEngine::slotCount> cards;
        std::vector<int> visible;
    };

    // Clickable slot of the compact chain in the Rack view.
    class SlotCell final : public juce::Button
    {
    public:
        SlotCell() : Button("slot") {}
        void paintButton(juce::Graphics&, bool highlighted, bool down) override;
        int slot = 0; bool loaded = false, bypassed = false, selected = false;
        juce::String name; juce::Colour colour;
    };

    // Holds the plugin interface (or generic controls) inside the Rack view.
    class EditorHost final : public juce::Component, private juce::ComponentListener
    {
    public:
        ~EditorHost() override { clear(); }
        void setEditor(std::unique_ptr<juce::AudioProcessorEditor>, bool generic);
        void clear();
        juce::AudioProcessorEditor* get() const { return editor.get(); }
        bool isGeneric() const { return generic; }
        bool fits() const;
        void resized() override { layout(); }
        void layout();
        void paint(juce::Graphics&) override;
        juce::String emptyText;
    private:
        void componentMovedOrResized(juce::Component&, bool, bool wasResized) override { if (wasResized) layout(); }
        std::unique_ptr<juce::AudioProcessorEditor> editor;
        bool generic = true;
    };

    class PluginListModel final : public juce::ListBoxModel
    {
    public:
        explicit PluginListModel(MainComponent& o) : owner(o) {}
        int getNumRows() override { return owner.engine.knownPlugins.getNumTypes(); }
        void paintListBoxItem(int, juce::Graphics&, int, int, bool) override;
        void listBoxItemDoubleClicked(int, const juce::MouseEvent&) override;
    private:
        MainComponent& owner;
    };

    ui::Look theme;
    RackEngine engine;
    Overview overview { *this };
    ChainPanel chain { *this };
    std::array<juce::Slider, 16> overviewGains;
    void updateOverviewGains();
    juce::TextButton overviewTab { "Mezcla" }, rackTab { "Rack" },
        bankA { "Canales 01-16" }, bankB { "Canales 17-32" }, diagnostics { "Diagnostico" },
        wavesHelp { "Waves / CLA" };
    juce::ToggleButton safeEditors { "Editor seguro" };
    std::unique_ptr<WaveShellScan> wavesScan;
    bool overviewMode = true;
    int bank = 0;
    juce::ListBox rackList { "Racks", this };
    PluginListModel pluginModel { *this };
    juce::ListBox pluginList { "Plugins", &pluginModel };
    juce::TextButton audio { "Dispositivo" }, plugins { "Escanear VST3" },
        save { "Guardar" }, open { "Abrir sesion" }, live { "ACTIVAR AUDIO" },
        stop { "SILENCIAR TODO" }, clearClip { "Borrar CLIP" };
    juce::TextEditor rackName;
    juce::TextButton monoButton { "Mono" }, stereoButton { "Estereo" };
    std::array<juce::ComboBox, 2> inputs, outputs;
    juce::TextButton rackBypass { "Bypass rack" }, mute { "Activo" };
    juce::Slider gain;
    std::array<SlotCell, RackEngine::slotCount> cells;
    juce::TextButton originalView { "Interfaz original" }, genericView { "Controles genericos" },
        slotBypass { "Bypass" }, popOut { "Abrir en ventana" }, slotRemove { "x" },
        slotLeft { "<" }, slotRight { ">" }, loadHere { "+ Cargar VST3" };
    EditorHost editorHost;
    std::vector<std::unique_ptr<PluginWindow>> editors;
    std::unique_ptr<juce::FileChooser> chooser;
    juce::Component::SafePointer<juce::Component> devicePanel, pluginPanel;
    juce::TooltipWindow tooltips { this, 600 };
    int selected = 0, selectedSlot = 0;
    bool refreshing = false;
    float vuLevel = 0.0f;
    juce::String deviceSignature, notice;
    juce::Rectangle<int> topBar, sideBar, statusBar, readouts, rackHeader, chainStrip, editorArea,
        editorBar, editorFoot, rightPanel, vuArea, rackInfoArea, sideTitle, sideTitle2;

    int getNumRows() override { return RackEngine::rackCount; }
    void paintListBoxItem(int, juce::Graphics&, int, int, bool) override;
    void selectedRowsChanged(int) override;
    void timerCallback() override;
    void refresh();
    void updatePorts();
    void showAudio();
    void showPlugins();
    void choosePlugin(int slot);
    void loadIntoRack(const juce::PluginDescription&, int slot);
    int firstFreeSlot() const;
    void selectRack(int rack);
    void selectSlot(int slot);
    void openEditor(int slot, bool forceGeneric = false);
    void showEmbeddedEditor(bool forceGeneric = false);
    void popOutEmbedded();
    void setOverview(bool);
    void explainWaves();
    void wavesMenu();
    void startWavesScan(const juce::StringArray& paths = {});
    void session(bool saving);
    void message(const juce::String&);
    void closeEditors() { editorHost.clear(); editors.clear(); gsuite::editorMarker().deleteFile(); }
    void makeButton(juce::Button&);
    void paintStatus(juce::Graphics&);
    void paintRackView(juce::Graphics&);
    void paintVu(juce::Graphics&, juce::Rectangle<int>, float level);
    void setWindowTitle(const juce::String& sessionName);
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MainComponent)
};
