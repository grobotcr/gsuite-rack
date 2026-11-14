#include "MainComponent.h"
#include "NetworkSettingsPanel.h"
#include "PluginPicker.h"
#if JUCE_WINDOWS
#include <windows.h>
#elif JUCE_MAC
#include <mach/mach.h>
#endif

namespace
{
class PluginSearchPanel final : public juce::Component
{
public:
    PluginSearchPanel(juce::PluginListComponent* pluginList, std::function<void(juce::Component&)> onWaves)
        : list(pluginList)
    {
        addAndMakeVisible(*list);
        addAndMakeVisible(waves);
        waves.onClick = [this, onWaves = std::move(onWaves)] { onWaves(waves); };
        setSize(830, 560);
    }
    void resized() override
    {
        auto area = getLocalBounds().reduced(8);
        waves.setBounds(area.removeFromTop(32).removeFromRight(135));
        list->setBounds(area);
    }
    std::unique_ptr<juce::PluginListComponent> list;
    juce::TextButton waves { "Waves / CLA" };
};

const juce::Colour background(0xff181a1b), panel(0xff2c3030), accent = rackFinish::amber,
    secondary(0xffd2cfbf), danger(0xffee6868), activePlate(0xff64502f);
float overviewSlotHeight(int height)
{
    return juce::jlimit(22.0f, 42.0f, (height - 380.0f) / (float) RackEngine::slotCount);
}
juce::String db(float level)
{
    return level <= 0.00001f ? "-inf" : juce::String(juce::Decibels::gainToDecibels(level), 1);
}
}

MainComponent::PluginWindow::PluginWindow(juce::AudioPluginInstance& plugin, bool generic)
    : DocumentWindow(plugin.getName() + (generic ? juce::String::fromUTF8(" / PARÁMETROS") : " / VST3"), panel, DocumentWindow::closeButton),
      processor(&plugin), genericEditor(generic)
{
    jassert(juce::MessageManager::getInstance()->isThisTheMessageThread());
    setUsingNativeTitleBar(true);
    setSize(640, 480);
    // Match the host's logical scale to avoid applying the desktop DPI twice.
    juce::AudioProcessorEditor* editor = nullptr;
    if (!generic && plugin.hasEditor()) editor = plugin.createEditorIfNeeded();
    if (editor == nullptr)
    {
        editor = new juce::GenericAudioProcessorEditor(plugin);
        genericEditor = true;
    }
    setContentOwned(editor, true);
    setResizable(editor->isResizable(), false);
    if (genericEditor) setResizeLimits(400, 300, 1000, 1000);
    centreWithSize(getWidth(), getHeight());
    if (auto* peer = getPeer())
        peer->setCurrentRenderingEngine(0);
    setVisible(true);
}

void MainComponent::makeButton(juce::Button& b)
{
    addAndMakeVisible(b);
    b.setColour(juce::TextButton::buttonColourId, juce::Colour(0xff393c3c));
    b.setColour(juce::TextButton::textColourOffId, juce::Colours::white);
}

MainComponent::MainComponent()
{
    theme.setColour(juce::ResizableWindow::backgroundColourId, background);
    theme.setColour(juce::Label::textColourId, secondary);
    theme.setColour(juce::ComboBox::backgroundColourId, panel);
    theme.setColour(juce::TextEditor::backgroundColourId, panel);
    theme.setColour(juce::TextEditor::textColourId, juce::Colours::white);
    theme.setColour(juce::ListBox::backgroundColourId, background);
    theme.setColour(juce::Slider::trackColourId, accent);
    setLookAndFeel(&theme);
    for (auto* b : { &audio, &plugins, &save, &open, &live, &stop, &clearClip,
                     &overviewTab, &rackTab, &patchTab, &showTab, &sessionsTab,
                     &settingsTab, &bankA, &bankB, &diagnostics, &tapTempo,
                     &snapshotSave, &snapshotRecall, &importKeys, &exportKeys, &clearKeys }) makeButton(*b);
    addAndMakeVisible(overview); addAndMakeVisible(safeEditors);
    addAndMakeVisible(patchPanel);
    for (auto* label : { &tempoLabel, &settingsAudioLabel, &settingsControlLabel,
                         &settingsSafetyLabel, &showKeysLabel, &showHotLabel, &sessionNotesLabel })
    {
        addAndMakeVisible(*label);
        label->setColour(juce::Label::textColourId, rackFinish::amber);
        label->setFont(rackFinish::lettering(16.0f, true));
    }
    addAndMakeVisible(snapshotSelector);
    addAndMakeVisible(sessionNotes);
    addAndMakeVisible(tempoInput);
    tempoInput.setInputRestrictions(5, "0123456789.");
    tempoInput.setText("120", juce::dontSendNotification);
    tempoInput.onReturnKey = [this]
    {
        const double value = tempoInput.getText().getDoubleValue();
        if (value >= 20.0 && value <= 300.0) engine.playHead.bpm = value;
        tempoInput.setText(juce::String(engine.playHead.bpm.load(), 1), juce::dontSendNotification);
        tempoLabel.setText(juce::String(engine.playHead.bpm.load(), 1) + " BPM", juce::dontSendNotification);
        tempoInput.giveAwayKeyboardFocus();
    };
    importKeys.onClick = [this] { keyAssignments(false); };
    exportKeys.onClick = [this] { keyAssignments(true); };
    clearKeys.onClick = [this]
    {
        for (int i = 0; i < RackEngine::macroCount; ++i) engine.setMacroAction(i, 0);
        updateActionButtons();
    };
    sessionNotes.setMultiLine(true);
    sessionNotes.setReturnKeyStartsNewLine(true);
    sessionNotes.setTextToShowWhenEmpty(juce::String::fromUTF8("Notas de esta sesión"), juce::Colours::grey);
    sessionNotes.onTextChange = [this] { engine.sessionNotes = sessionNotes.getText().substring(0, 16384); };
    settingsAudioLabel.setText("AUDIO Y PLUGINS", juce::dontSendNotification);
    settingsControlLabel.setText("CONTROL Y RED", juce::dontSendNotification);
    settingsSafetyLabel.setText(juce::String::fromUTF8("SEGURIDAD Y DIAGNÓSTICO"), juce::dontSendNotification);
    showKeysLabel.setText("USER KEYS  /  16 ACCIONES ASIGNABLES", juce::dontSendNotification);
    showHotLabel.setText(juce::String::fromUTF8("HOT PLUGINS  /  ACCESO RÁPIDO"), juce::dontSendNotification);
    sessionNotesLabel.setText(juce::String::fromUTF8("NOTAS DE LA SESIÓN"), juce::dontSendNotification);
    for (int slot = 0; slot < 8; ++slot)
        snapshotSelector.addItem("Snapshot " + juce::String(slot + 1), slot + 1);
    snapshotSelector.setSelectedId(1, juce::dontSendNotification);
    snapshotSave.onClick = [this] { saveSnapshot(false); };
    snapshotRecall.onClick = [this] { saveSnapshot(true); };
    for (int i = 0; i < RackEngine::macroCount; ++i)
    {
        auto& button = showMacroButtons[(size_t) i];
        makeButton(button);
        button.onClick = [this, i] { runMacro(i); };
        button.onPopup = [this, i] { showMacroMenu(i); };
        button.setTooltip(juce::String::fromUTF8("Clic para ejecutar; clic derecho para asignar otra acción."));
    }
    for (int i = 0; i < RackEngine::hotPluginCount; ++i)
    {
        auto& button = hotButtons[(size_t) i];
        makeButton(button);
        button.onClick = [this, i] { runHot(i); };
        button.onPopup = [this, i] { showHotPicker(i); };
        button.setTooltip("Clic para cargar el plugin al canal seleccionado; clic derecho para asignar.");
    }
    tapTempo.onClick = [this]
    {
        const auto now = juce::Time::currentTimeMillis();
        if (lastTapMs > 0 && now - lastTapMs >= 180 && now - lastTapMs <= 3000)
        {
            taps[(size_t) (tapCount++ % 4)] = now - lastTapMs;
            const int count = juce::jmin(4, tapCount);
            juce::int64 total = 0;
            for (int i = 0; i < count; ++i) total += taps[(size_t) i];
            engine.playHead.bpm = juce::jlimit(20.0, 300.0, 60000.0 * count / (double) total);
        }
        else tapCount = 0;
        lastTapMs = now;
        tempoInput.setText(juce::String(engine.playHead.bpm.load(), 1), juce::dontSendNotification);
        tempoLabel.setText(juce::String(engine.playHead.bpm.load(), 1) + " BPM",
                           juce::dontSendNotification);
    };
    makeButton(remoteSettings);
    remoteSettings.onClick = [this] { showRemoteSettings(); };
    addAndMakeVisible(cpuLabel);
    addAndMakeVisible(cpuMeter);
    addAndMakeVisible(latencySummary);
    latencySummary.setColour(juce::Label::textColourId, accent);
    latencySummary.setFont(rackFinish::digits(12.0f));
    latencySummary.setText("LAT --", juce::dontSendNotification);
    latencySummary.setTooltip(juce::String::fromUTF8("Estimación de ida y vuelta: latencias declaradas del dispositivo más la cadena de plugins más lenta entre los canales activos. No mide la latencia real de la red o la consola."));
    for (int i = 0; i < RackEngine::macroCount; ++i)
    {
        auto& button = macroButtons[(size_t) i];
        makeButton(button);
        button.onClick = [this, i] { runMacro(i); };
        button.onPopup = [this, i] { showMacroMenu(i); };
        button.setTooltip(juce::String::fromUTF8("Clic para ejecutar; clic derecho para asignar otra acción."));
    }
    for (int i = 0; i < RackEngine::muteGroupCount; ++i)
    {
        auto& button = groupButtons[(size_t) i];
        makeButton(button);
        button.onClick = [this, i]
        {
            engine.setGroupMuted(i, !engine.isGroupMuted(i));
            updateActionButtons(); overview.repaint();
        };
        button.onPopup = [this, i] { showGroupMenu(i); };
        button.setTooltip("Clic para mutear el grupo; clic derecho para asignar canales.");
    }
    updateActionButtons();
    cpuLabel.setColour(juce::Label::textColourId, juce::Colours::white);
   #if JUCE_WINDOWS
    cpuLabel.setText("CPU PC", juce::dontSendNotification);
   #elif JUCE_MAC
    cpuLabel.setText("CPU MAC", juce::dontSendNotification);
   #else
    cpuLabel.setText("CPU AUDIO", juce::dontSendNotification);
   #endif

    for (int col = 0; col < 16; ++col)
    {
        auto& knob = overviewGains[(size_t) col];
        addAndMakeVisible(knob);
        knob.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
        knob.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
        knob.setRange(-60.0, 12.0, 0.1);
        knob.setDoubleClickReturnValue(true, 0.0);
        knob.onValueChange = [this, col]
        {
            if (refreshing || !overviewMode || col >= visibleColumns()) return;
            engine.racks[(size_t) (bank * 16 + col)]->gain =
                juce::Decibels::decibelsToGain((float) overviewGains[(size_t) col].getValue());
            overview.repaint();
        };
    }
    for (auto& row : rows)
    {
        row.up.setButtonText("Subir");
        row.down.setButtonText("Bajar");
        row.up.setTooltip(juce::String::fromUTF8("Mover este plugin una posición arriba en la cadena"));
        row.down.setTooltip(juce::String::fromUTF8("Mover este plugin una posición abajo en la cadena"));
        row.parameters.setTooltip(juce::String::fromUTF8("Abrir controles genéricos del plugin"));
        row.edit.setTooltip(juce::String::fromUTF8("Abrir la interfaz gráfica del fabricante si Editor seguro está desactivado"));
    }
    for (int col = 0; col < 16; ++col)
    {
        auto& inputKnob = overviewInputGains[(size_t) col];
        addAndMakeVisible(inputKnob);
        inputKnob.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
        inputKnob.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
        inputKnob.setRange(-60.0, 12.0, 0.1);
        inputKnob.setDoubleClickReturnValue(true, 0.0);
        inputKnob.onValueChange = [this, col]
        {
            if (refreshing || !overviewMode || col >= visibleColumns()) return;
            engine.racks[(size_t) (bank * 16 + col)]->inputGain =
                juce::Decibels::decibelsToGain((float) overviewInputGains[(size_t) col].getValue());
            overview.repaint();
        };
    }
    addAndMakeVisible(dockBackground);
    addAndMakeVisible(dockTitle);
    addAndMakeVisible(dockClose);
    addAndMakeVisible(dockViewport);
    dockViewport.setScrollBarsShown(true, true);
    dockTitle.setFont(juce::Font(juce::FontOptions(17.0f, juce::Font::bold)));
    dockTitle.setColour(juce::Label::textColourId, juce::Colours::white);
    dockClose.onClick = [this] { closeEditors(); dockOpen = false; setOverview(true); };
    for (int i = 0; i < RackEngine::slotCount; ++i)
    {
        auto& button = dockSlots[(size_t) i];
        makeButton(button);
        button.onClick = [this, i]
        {
            if (engine.racks[(size_t) selected]->slots[(size_t) i].plugin) openDock(i);
            else choosePlugin(i);
        };
    }
    const auto preferences = juce::JSON::parse(engine.dataFolder().getChildFile("ui-settings.json"));
    safeEditors.setToggleState(preferences.isObject() && (bool) preferences["safeEditors"], juce::dontSendNotification);
    safeEditors.onClick = [this]
    {
        saveUiPreferences();
        if (dockOpen && dockSlot >= 0) openDock(dockSlot);
    };
    safeEditors.setTooltip(juce::String::fromUTF8("Evita la ventana del fabricante. PARAM siempre abre los controles genéricos."));
    overviewTab.onClick = [this] { setOverview(true); };
    rackTab.onClick = [this] { setOverview(false); };
    patchTab.onClick = [this] { setPage(Page::patch); };
    showTab.onClick = [this] { setPage(Page::show); };
    sessionsTab.onClick = [this] { setPage(Page::sessions); };
    settingsTab.onClick = [this] { setPage(Page::settings); };
    bankA.onClick = [this] { bank = 0; if (dockOpen) { closeEditors(); selected %= 16; rackList.selectRow(selected); updateDock(); } updateOverviewGains(); overview.repaint(); };
    bankB.onClick = [this] { if (engine.getActiveRackCount() <= 16) return; bank = 1; if (dockOpen) { closeEditors(); selected = juce::jmin(engine.getActiveRackCount() - 1, 16 + selected % 16); rackList.selectRow(selected); updateDock(); } updateOverviewGains(); overview.repaint(); };
    diagnostics.onClick = [] { gsuite::diagnosticsFolder().startAsProcess(); };
    stop.setColour(juce::TextButton::buttonColourId, juce::Colour(0xff843a47));
    live.setColour(juce::TextButton::buttonColourId, juce::Colour(0xff205d51));
    for (auto* label : { &title, &subtitle, &rackTitle, &routingTitle, &inputLabel,
                        &outputLabel, &gainLabel, &status, &meter, &latencyLabel })
        addAndMakeVisible(*label);
    title.setText("G-RACK", juce::dontSendNotification);
    title.setFont(rackFinish::lettering(25.0f, true));
    title.setColour(juce::Label::textColourId, accent);
    #if JUCE_WINDOWS
    subtitle.setText("VST3 LIVE HOST  /  WIN 0.4", juce::dontSendNotification);
   #else
    subtitle.setText("VST3 LIVE HOST  /  MAC 0.4", juce::dontSendNotification);
   #endif
    subtitle.setFont(rackFinish::digits(10.5f));
    addAndMakeVisible(rackCountSelector);
    for (int count : { 8, 16, 24, 32 })
        rackCountSelector.addItem(juce::String(count) + " canales", count);
    rackCountSelector.setSelectedId(engine.getActiveRackCount(), juce::dontSendNotification);
    rackCountSelector.setTooltip(juce::String::fromUTF8("Cantidad de canales activos. Los demás conservan sus ajustes."));
    rackCountSelector.onChange = [this]
    {
        const int count = rackCountSelector.getSelectedId();
        if (!engine.setActiveRackCount(count)) return;
        closeEditors();
        dockOpen = false;
        bank = juce::jmin(bank, (count - 1) / 16);
        selected = juce::jmin(selected, count - 1);
        rackList.updateContent();
        rackList.selectRow(selected);
        updateRackCountControls();
        refresh();
        setOverview(overviewMode);
        notice = "Canales activos: " + juce::String(count) + juce::String::fromUTF8(". Audio silenciado; revisa rutas y reactívalo.");
    };
    rackTitle.setText("32 CANALES", juce::dontSendNotification);
    routingTitle.setText("PATCH / RUTEO", juce::dontSendNotification);
    inputLabel.setText("Entradas L / R", juce::dontSendNotification);
    outputLabel.setText("Salidas L / R", juce::dontSendNotification);
    gainLabel.setText("Ganancia de salida", juce::dontSendNotification);
    addAndMakeVisible(rackList); rackList.setRowHeight(25);
    addAndMakeVisible(rackName);
    rackName.setFont(juce::Font(juce::FontOptions(23.0f, juce::Font::bold)));
    rackName.onTextChange = [this]
    {
        if (!refreshing) { engine.racks[(size_t) selected]->name = rackName.getText(); rackList.repaint(); }
    };
    addAndMakeVisible(mode); mode.addItem("Mono", 1); mode.addItem(juce::String::fromUTF8("Estéreo"), 2);
    mode.onChange = [this]
    {
        if (refreshing) return;
        closeEditors(); message(engine.setChannels(selected, mode.getSelectedId())); refresh();
    };
    for (int c = 0; c < 2; ++c)
    {
        addAndMakeVisible(inputs[(size_t) c]); addAndMakeVisible(outputs[(size_t) c]);
        inputs[(size_t) c].onChange = [this, c]
        {
            if (refreshing) return;
            engine.disarm(); const juce::ScopedLock guard(engine.lock);
            engine.racks[(size_t) selected]->input[(size_t) c] = inputs[(size_t) c].getSelectedId() - 2;
        };
        outputs[(size_t) c].onChange = [this, c]
        {
            if (refreshing) return;
            engine.disarm(); const juce::ScopedLock guard(engine.lock);
            engine.racks[(size_t) selected]->output[(size_t) c] = outputs[(size_t) c].getSelectedId() - 2;
        };
    }
    addAndMakeVisible(rackBypass); addAndMakeVisible(mute);
    rackBypass.onClick = [this] { engine.racks[(size_t) selected]->bypass = rackBypass.getToggleState(); };
    mute.onClick = [this] { engine.racks[(size_t) selected]->mute = mute.getToggleState(); };
    addAndMakeVisible(gain);
    gain.setSliderStyle(juce::Slider::LinearHorizontal);
    gain.setTextBoxStyle(juce::Slider::TextBoxRight, false, 75, 24);
    gain.setRange(-60.0, 12.0, 0.1); gain.setTextValueSuffix(" dB");
    gain.onValueChange = [this]
    {
        if (!refreshing)
            engine.racks[(size_t) selected]->gain = juce::Decibels::decibelsToGain((float) gain.getValue());
    };
    for (int i = 0; i < RackEngine::slotCount; ++i)
    {
        auto& row = rows[(size_t) i];
        makeButton(row.choose); makeButton(row.edit); makeButton(row.remove); addAndMakeVisible(row.bypass);
        makeButton(row.up); makeButton(row.down); makeButton(row.parameters);
        row.parameters.onClick = [this, i] { openEditor(i, true); };
        row.up.setTooltip("Mover plugin un espacio hacia arriba");
        row.down.setTooltip("Mover plugin un espacio hacia abajo");
        row.choose.onClick = [this, i] { choosePlugin(i); };
        row.edit.onClick = [this, i] { openEditor(i); };
        row.remove.onClick = [this, i] { closeEditors(); engine.removePlugin(selected, i); refresh(); };
        row.up.onClick = [this, i] { closeEditors(); engine.movePlugin(selected, i, i - 1); refresh(); };
        row.down.onClick = [this, i] { closeEditors(); engine.movePlugin(selected, i, i + 1); refresh(); };
        row.bypass.onClick = [this, i]
        { engine.racks[(size_t) selected]->slots[(size_t) i].bypass = rows[(size_t) i].bypass.getToggleState(); };
    }
    audio.onClick = [this] { showAudio(); };
    plugins.onClick = [this] { showPlugins(); };
    save.onClick = [this] { session(true); }; open.onClick = [this] { session(false); };
    stop.onClick = [this] { engine.disarm(); notice = "Salidas silenciadas."; };
    clearClip.onClick = [this] { engine.outputClipped = false; };
    live.onClick = [this]
    {
        if (engine.isArmed()) engine.disarm();
        else message(engine.arm());
    };
    setSize(1360, 850);
    if (gsuite::editorMarker().existsAsFile())
    {
        safeEditors.setToggleState(true, juce::dontSendNotification);
        notice = juce::String::fromUTF8("La última ventana VST3 no se cerró normalmente. Se activó el Editor seguro.");
    }
    message(engine.initialise());
    updatePorts(); rackList.selectRow(0); refresh(); setOverview(true);
    lastPluginSlots.fill(-1);
    loadNetworkSettings();
    tempoLabel.setText(juce::String(engine.playHead.bpm.load(), 1) + " BPM", juce::dontSendNotification);
    tempoInput.setText(juce::String(engine.playHead.bpm.load(), 1), juce::dontSendNotification);
    refreshSnapshots();
    startTimerHz(12);
}

MainComponent::~MainComponent()
{
    stopTimer(); networkRemote.stop(); engine.disarm(); wavesScan.reset();
    if (devicePanel) delete devicePanel.getComponent();
    if (pluginPanel) delete pluginPanel.getComponent();
    closeEditors(); setLookAndFeel(nullptr);
}

void MainComponent::message(const juce::String& text)
{
    notice = text;
    if (text.isNotEmpty())
        juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon, "G-RACK", text);
}

void MainComponent::paint(juce::Graphics& g)
{
    g.fillAll(background);
    const float w = (float) getWidth(), h = (float) getHeight();
    rackFinish::metal(g, { 5, 4, w - 10, 53 }, juce::Colour(0xff4f5151), juce::Colour(0xff252727));
    rackFinish::metal(g, { 5, 58, w - 10, 43 }, juce::Colour(0xff383a3b), juce::Colour(0xff242626));
    rackFinish::metal(g, { 5, h - 64, w - 10, 60 }, juce::Colour(0xff353737), juce::Colour(0xff222424));
    // Hairline grain restricted to the badge so the moving meters stay legible.
    for (int y = 8; y < 54; y += 3)
    {
        g.setColour(juce::Colours::white.withAlpha(y % 2 ? 0.027f : 0.045f));
        g.drawHorizontalLine(y, 12.0f, 253.0f);
    }
    g.setColour(accent.withAlpha(0.58f));
    g.fillRect(36, 54, 213, 1);
    rackFinish::screw(g, 22.0f, 19.0f);
    rackFinish::screw(g, w - 23.0f, 50.0f);
    rackFinish::screw(g, 12.0f, h - 13.0f);
    rackFinish::screw(g, w - 12.0f, h - 13.0f);
    if (page == Page::overview)
    {
        constexpr float sidebarWidth = 236.0f;
        const float x = w - sidebarWidth - 12.0f;
        rackFinish::metal(g, { x, 111.0f, sidebarWidth, h - 185.0f },
                          juce::Colour(0xff393c3c), juce::Colour(0xff1c2020));
        g.setColour(accent);
        g.setFont(rackFinish::lettering(14.0f, true));
        g.drawText("USER KEYS", (int) x + 12, 125, 205, 25, juce::Justification::centredLeft);
        g.drawText("GRUPOS DE MUTE", (int) x + 12, 550, 205, 25, juce::Justification::centredLeft);
        g.setColour(juce::Colour(0xff6b6d69));
        g.fillRect((int) x + 12, 539, 212, 1);
    }
    else if (page == Page::rack)
    {
        rackFinish::metal(g, { 199, 111, w - 211, h - 188 },
                          juce::Colour(0xff3b3d3d), juce::Colour(0xff222525));
        rackFinish::metal(g, { w - 304, 115, 288, h - 195 },
                          juce::Colour(0xff303232), juce::Colour(0xff171a1a));
    }
    else if (page == Page::show || page == Page::sessions || page == Page::settings)
    {
        rackFinish::metal(g, { 12, 111, w - 24, h - 238 },
                          juce::Colour(0xff3b3d3d), juce::Colour(0xff202323));
        if (page == Page::show)
        {
            rackFinish::metal(g, { 25, 160, (w - 70) * 0.5f, h - 310 },
                              juce::Colour(0xff363939), juce::Colour(0xff1c2020));
            rackFinish::metal(g, { 45 + (w - 70) * 0.5f, 160, (w - 70) * 0.5f, h - 310 },
                              juce::Colour(0xff363939), juce::Colour(0xff1c2020));
        }
        else if (page == Page::settings)
        {
            for (const auto& area : { juce::Rectangle<float>(28, 140, w - 56, 110),
                                      juce::Rectangle<float>(28, 263, w - 56, 110),
                                      juce::Rectangle<float>(28, 389, w - 56, 166) })
                rackFinish::metal(g, area, juce::Colour(0xff383b3b), juce::Colour(0xff222525));
            g.setColour(secondary); g.setFont(13.0f);
            g.drawText("Abre el selector de la consola y actualiza la lista de VST3.",
                       425, 199, (int) w - 470, 28, juce::Justification::centredLeft);
            g.drawText("Control MIDI y seguimiento del canal desde Mixing Station.",
                       275, 320, (int) w - 320, 28, juce::Justification::centredLeft);
            g.drawText("La interfaz original del fabricante se abre por defecto. Activa el editor seguro si un VST3 falla.",
                       315, 444, (int) w - 350, 30, juce::Justification::centredLeft);
        }
        else if (page == Page::sessions)
        {
            rackFinish::metal(g, { 28, 140, w - 56, 118 },
                              juce::Colour(0xff383b3b), juce::Colour(0xff222525));
            g.setColour(accent); g.setFont(rackFinish::lettering(16.0f, true));
            g.drawText("SESIONES Y SNAPSHOTS", 40, 145, 480, 28, juce::Justification::centredLeft);
            g.setColour(secondary); g.setFont(12.0f);
            g.drawText(juce::String::fromUTF8("Guardar o recuperar un snapshot silencia el audio. Reactívalo al comprobar las rutas."),
                       40, 228, (int) w - 80, 20, juce::Justification::centredLeft);
        }
    }
}

void MainComponent::setOverview(bool enabled)
{
    setPage(enabled ? Page::overview : Page::rack);
}

void MainComponent::setPage(Page next)
{
    page = next;
    const bool enabled = next == Page::overview;
    const bool rackPage = next == Page::rack;
    const bool showPage = next == Page::show;
    const bool sessionPage = next == Page::sessions;
    const bool settingsPage = next == Page::settings;
    overviewMode = enabled; overview.setVisible(enabled);
    for (auto& knob : overviewGains) knob.setVisible(enabled);
    for (auto& knob : overviewInputGains) knob.setVisible(enabled);
    for (auto& button : macroButtons) button.setVisible(enabled);
    for (auto& button : groupButtons) button.setVisible(enabled);
    if (!enabled) { dockOpen = false; closeEditors(); }
    const bool showDock = enabled && dockOpen;
    for (auto* child : { static_cast<juce::Component*>(&dockBackground), static_cast<juce::Component*>(&dockTitle),
                         static_cast<juce::Component*>(&dockClose), static_cast<juce::Component*>(&dockViewport) })
        child->setVisible(showDock);
    for (auto& button : dockSlots) button.setVisible(showDock);
    if (enabled) updateOverviewGains();
    for (juce::Component* child : std::initializer_list<juce::Component*> { static_cast<juce::Component*>(&rackList), &rackName, &mode,
        &rackBypass, &mute, &gain, &rackTitle, &routingTitle, &inputLabel, &outputLabel, &gainLabel,
        &meter, &latencyLabel, &clearClip })
        child->setVisible(rackPage);
    for (auto& input : inputs) input.setVisible(rackPage);
    for (auto& output : outputs) output.setVisible(rackPage);
    for (auto& row : rows)
        for (juce::Component* child : std::initializer_list<juce::Component*> { static_cast<juce::Component*>(&row.choose), &row.edit,
            &row.remove, &row.up, &row.down, &row.bypass, &row.parameters })
            child->setVisible(rackPage);
    patchPanel.setVisible(next == Page::patch);
    if (next == Page::patch) patchPanel.refresh();
    for (auto& button : showMacroButtons) button.setVisible(showPage);
    for (auto& button : hotButtons) button.setVisible(showPage);
    for (juce::Component* widget : std::initializer_list<juce::Component*> {
                          static_cast<juce::Component*>(&tapTempo),
                          static_cast<juce::Component*>(&tempoInput),
                          static_cast<juce::Component*>(&importKeys),
                          static_cast<juce::Component*>(&exportKeys),
                          static_cast<juce::Component*>(&clearKeys), &tempoLabel,
                          &showKeysLabel, &showHotLabel }) widget->setVisible(showPage);
    for (juce::Component* widget : std::initializer_list<juce::Component*> {
                          static_cast<juce::Component*>(&snapshotSave),
                          static_cast<juce::Component*>(&snapshotRecall),
                          static_cast<juce::Component*>(&snapshotSelector),
                          static_cast<juce::Component*>(&sessionNotes), &sessionNotesLabel,
                          static_cast<juce::Component*>(&save), static_cast<juce::Component*>(&open) })
        widget->setVisible(sessionPage);
    for (juce::Component* widget : std::initializer_list<juce::Component*> {
                          static_cast<juce::Component*>(&safeEditors),
                          static_cast<juce::Component*>(&diagnostics),
                          static_cast<juce::Component*>(&remoteSettings),
                          static_cast<juce::Component*>(&audio), static_cast<juce::Component*>(&plugins),
                          &settingsAudioLabel, &settingsControlLabel, &settingsSafetyLabel })
        widget->setVisible(settingsPage);
    for (auto* button : { &overviewTab, &rackTab, &patchTab, &showTab, &sessionsTab, &settingsTab })
        button->setColour(juce::TextButton::buttonColourId, panel);
    auto* active = next == Page::overview ? &overviewTab : next == Page::rack ? &rackTab
        : next == Page::patch ? &patchTab : next == Page::show ? &showTab
        : next == Page::sessions ? &sessionsTab : &settingsTab;
    active->setColour(juce::TextButton::buttonColourId, juce::Colour(0xff64502f));
    bankA.setVisible(enabled); bankB.setVisible(enabled && engine.getActiveRackCount() > 16);
    resized(); repaint();
}

void MainComponent::resized()
{
    const int right = getWidth() - 16, bottom = getHeight() - 61;
    title.setBounds(35, 7, 220, 29); subtitle.setBounds(36, 34, 235, 17);
    rackCountSelector.setBounds(270, 13, 132, 30);
    cpuLabel.setBounds(right - 328, 14, 76, 28);
    cpuMeter.setBounds(right - 250, 18, 112, 21);
    latencySummary.setBounds(right - 128, 14, 128, 28);
    overviewTab.setBounds(16, 65, 108, 28); rackTab.setBounds(130, 65, 74, 28);
    patchTab.setBounds(210, 65, 82, 28); showTab.setBounds(298, 65, 82, 28);
    sessionsTab.setBounds(386, 65, 101, 28); settingsTab.setBounds(493, 65, 99, 28);
    bankA.setBounds(612, 65, 145, 28); bankB.setBounds(763, 65, 145, 28);
    constexpr int sidebarWidth = 236;
    const int sidebarX = getWidth() - sidebarWidth - 12;
    overview.setBounds(12, 111, sidebarX - 20, getHeight() - 185);
    patchPanel.setBounds(12, 111, getWidth() - 24, getHeight() - 238);
    const float stripWidth = (float) overview.getWidth() / (float) visibleColumns();
    for (int col = 0; col < visibleColumns(); ++col)
    {
        const int width = juce::jmin(44, juce::roundToInt(stripWidth) - 10);
        overviewInputGains[(size_t) col].setBounds(overview.getX() + juce::roundToInt((col + 0.5f) * stripWidth) - width / 2,
            overview.getY() + 99, width, 35);
        overviewGains[(size_t) col].setBounds(overview.getX() + juce::roundToInt((col + 0.5f) * stripWidth) - width / 2,
            overview.getY() + overview.getHeight() - 136, width, 43);
    }
    rackTitle.setBounds(16, 110, 175, 24);
    rackList.setBounds(12, 140, 177, getHeight() - 265);
    const int left = 216, side = getWidth() - 288;
    const int chainWidth = side - left - 30;
    rackName.setBounds(left, 125, chainWidth - 135, 34);
    mode.setBounds(side - 155, 127, 120, 30);
    for (int i = 0; i < RackEngine::slotCount; ++i)
    {
        auto& r = rows[(size_t) i];
        const int y = 184 + i * 62;
        r.choose.setBounds(left, y, chainWidth - 6, 29);
        r.up.setBounds(left, y + 32, 65, 25); r.down.setBounds(left + 70, y + 32, 65, 25);
        r.bypass.setBounds(left + 146, y + 32, 92, 25);
        r.parameters.setBounds(left + 248, y + 32, 88, 25);
        r.edit.setBounds(left + 344, y + 32, 94, 25);
        r.remove.setBounds(left + chainWidth - 37, y + 32, 30, 23);
    }
    routingTitle.setBounds(side, 126, 260, 27);
    inputLabel.setBounds(side, 167, 255, 22); outputLabel.setBounds(side, 279, 255, 22);
    for (int ch = 0; ch < 2; ++ch)
    {
        inputs[(size_t) ch].setBounds(side, 195 + ch * 34, 250, 28);
        outputs[(size_t) ch].setBounds(side, 307 + ch * 34, 250, 28);
    }
    rackBypass.setBounds(side, 394, 145, 27); mute.setBounds(side + 151, 394, 90, 27);
    gainLabel.setBounds(side, 442, 250, 25); gain.setBounds(side, 475, 250, 31);
    meter.setBounds(side, 534, 252, 40); latencyLabel.setBounds(side, 590, 254, 69);
    clearClip.setBounds(side, 679, 114, 28);
   #if JUCE_MAC
    const int dockWidth = juce::roundToInt(getWidth() * 0.73f);
    const int dockSidebar = 156;
   #else
    const int dockWidth = 600;
    const int dockSidebar = 197;
   #endif
    const int dockX = getWidth() - dockWidth - 14;
    const int dockY = 111, dockH = getHeight() - 238;
    dockBackground.setBounds(dockX, dockY, dockWidth, dockH);
    dockTitle.setBounds(dockX + 12, dockY + 12, dockWidth - 110, 29);
    dockClose.setBounds(dockX + dockWidth - 82, dockY + 12, 72, 28);
    for (int i = 0; i < RackEngine::slotCount; ++i)
        dockSlots[(size_t) i].setBounds(dockX + 12, dockY + 55 + i * 52, dockSidebar - 12, 46);
    dockViewport.setBounds(dockX + dockSidebar + 10, dockY + 55, dockWidth - dockSidebar - 20, dockH - 67);
    const int half = (getWidth() - 92) / 2;
    showKeysLabel.setBounds(38, 127, half - 30, 25);
    showHotLabel.setBounds(61 + half, 127, half - 30, 25);
    const int keyWidth = (half - 48) / 4, hotWidth = (half - 48) / 3;
    for (int i = 0; i < RackEngine::macroCount; ++i)
        showMacroButtons[(size_t) i].setBounds(42 + (i % 4) * (keyWidth + 10),
            183 + (i / 4) * 83, keyWidth, 65);
    for (int i = 0; i < RackEngine::hotPluginCount; ++i)
        hotButtons[(size_t) i].setBounds(64 + half + (i % 3) * (hotWidth + 10),
            183 + (i / 3) * 83, hotWidth, 65);
    tempoLabel.setBounds(42, juce::jmin(getHeight() - 196, 546), 190, 32);
    tempoInput.setBounds(230, juce::jmin(getHeight() - 196, 546), 78, 33);
    tapTempo.setBounds(315, juce::jmin(getHeight() - 196, 546), 85, 33);
    importKeys.setBounds(42, juce::jmin(getHeight() - 150, 605), 155, 32);
    exportKeys.setBounds(205, juce::jmin(getHeight() - 150, 605), 155, 32);
    clearKeys.setBounds(368, juce::jmin(getHeight() - 150, 605), 175, 32);
    snapshotSelector.setBounds(40, 187, 190, 31);
    snapshotSave.setBounds(244, 187, 185, 31);
    snapshotRecall.setBounds(438, 187, 210, 31);
    sessionNotesLabel.setBounds(40, 270, 420, 28);
    sessionNotes.setBounds(40, 305, getWidth() - 80, juce::jmax(180, getHeight() - 518));
    save.setBounds(getWidth() - 230, 135, 95, 30);
    open.setBounds(getWidth() - 127, 135, 95, 30);
    settingsAudioLabel.setBounds(40, 154, 320, 28);
    audio.setBounds(40, 195, 175, 34);
    plugins.setBounds(225, 195, 175, 34);
    settingsControlLabel.setBounds(40, 276, 340, 28);
    remoteSettings.setBounds(40, 316, 210, 35);
    settingsSafetyLabel.setBounds(40, 402, 420, 28);
    safeEditors.setBounds(40, 443, 260, 34);
    diagnostics.setBounds(40, 494, 180, 35);
    const int sidebarKeyWidth = (sidebarWidth - 36) / 2;
    for (int i = 0; i < RackEngine::macroCount; ++i)
        macroButtons[(size_t) i].setBounds(sidebarX + 12 + (i % 2) * (sidebarKeyWidth + 12),
            163 + (i / 2) * 46, sidebarKeyWidth, 40);
    for (int i = 0; i < RackEngine::muteGroupCount; ++i)
        groupButtons[(size_t) i].setBounds(sidebarX + 12 + (i % 2) * (sidebarKeyWidth + 12),
            590 + (i / 2) * 46, sidebarKeyWidth, 40);
    status.setBounds(16, bottom, getWidth() - 415, 49);
    live.setBounds(right - 370, bottom + 6, 175, 39);
    stop.setBounds(right - 185, bottom + 6, 185, 39);
}

void MainComponent::updateRackCountControls()
{
    const int count = engine.getActiveRackCount();
    if (bank * 16 >= count) bank = 0;
    rackCountSelector.setSelectedId(count, juce::dontSendNotification);
    rackTitle.setText(juce::String(count) + " CANALES", juce::dontSendNotification);
    bankA.setButtonText("CANALES 01-" + juce::String(juce::jmin(16, count)).paddedLeft('0', 2));
    bankB.setButtonText("CANALES 17-" + juce::String(count).paddedLeft('0', 2));
    bankB.setVisible(overviewMode && count > 16);
    rackList.updateContent();
    resized();
    updateOverviewGains();
    overview.repaint();
}

void MainComponent::updateOverviewGains()
{
    const float stripWidth = (float) overview.getWidth() / (float) visibleColumns();
    for (int col = 0; col < visibleColumns(); ++col)
    {
        const int width = juce::jmin(44, juce::roundToInt(stripWidth) - 10);
        overviewInputGains[(size_t) col].setBounds(overview.getX() + juce::roundToInt((col + 0.5f) * stripWidth) - width / 2,
            overview.getY() + 99, width, 35);
        overviewGains[(size_t) col].setBounds(overview.getX() + juce::roundToInt((col + 0.5f) * stripWidth) - width / 2,
            overview.getY() + overview.getHeight() - 136, width, 43);
    }
    bankA.setColour(juce::TextButton::buttonColourId, bank == 0 ? juce::Colour(0xff64502f) : panel);
    bankB.setColour(juce::TextButton::buttonColourId, bank == 1 ? juce::Colour(0xff64502f) : panel);
    const bool previous = refreshing;
    refreshing = true;
    for (int col = 0; col < 16; ++col)
    {
        const bool visible = overviewMode && col < visibleColumns();
        overviewGains[(size_t) col].setVisible(visible);
        overviewInputGains[(size_t) col].setVisible(visible);
        if (!visible) continue;
        const auto& r = *engine.racks[(size_t) (bank * 16 + col)];
        if (!overviewGains[(size_t) col].isMouseOverOrDragging())
            overviewGains[(size_t) col].setValue(juce::Decibels::gainToDecibels(r.gain.load(), -60.0f),
                juce::dontSendNotification);
        overviewGains[(size_t) col].setTooltip("Salida del canal " + juce::String(bank * 16 + col + 1));
        if (!overviewInputGains[(size_t) col].isMouseOverOrDragging())
            overviewInputGains[(size_t) col].setValue(juce::Decibels::gainToDecibels(r.inputGain.load(), -60.0f),
                juce::dontSendNotification);
        overviewInputGains[(size_t) col].setTooltip("Entrada del canal " + juce::String(bank * 16 + col + 1));
    }
    refreshing = previous;
}

void MainComponent::Overview::paint(juce::Graphics& g)
{
    g.fillAll(juce::Colour(0xff101317));
    const float cw = (float) getWidth() / (float) owner.visibleColumns();
    const int height = getHeight();
    const float slotHeight = overviewSlotHeight(height);
    for (int col = 0; col < owner.visibleColumns(); ++col)
    {
        const int index = owner.bank * 16 + col;
        const auto& r = *owner.engine.racks[(size_t) index];
        const float x = col * cw;
        const auto strip = juce::Rectangle<float>(x + 2, 2, cw - 4, (float) height - 4);
        const bool selectedStrip = index == owner.selected;
        rackFinish::metal(g, strip, juce::Colour(selectedStrip ? 0xff51493a : 0xff434646),
                          juce::Colour(selectedStrip ? 0xff2e2920 : 0xff252828));
        g.setColour(selectedStrip ? accent : juce::Colour(0xff666967));
        g.fillRect(x + 7.0f, 5.0f, cw - 14.0f, 2.0f);
        g.setColour(selectedStrip ? accent : juce::Colour(0xffeee9d9));
        g.setFont(rackFinish::digits(15.0f));
        g.drawText(juce::String(index + 1).paddedLeft('0', 2), (int) x + 5, 10, (int) cw - 10, 23, juce::Justification::centred);
        g.setColour(juce::Colours::white); g.setFont(12.0f);
        g.drawText(r.name, (int) x + 4, 37, (int) cw - 8, 23, juce::Justification::centred, true);
        g.setColour(secondary); g.setFont(10.0f);
        auto route = [](int p) { return p < 0 ? juce::String("--") : juce::String(p + 1); };
        g.drawText("IN " + route(r.input[0]) + (r.channels == 2 ? "/" + route(r.input[1]) : ""),
            (int) x + 4, 65, (int) cw - 8, 19, juce::Justification::centred);
        g.setColour(secondary); g.setFont(9.0f);
        g.drawText("ENTRADA", (int) x + 3, 84, (int) cw - 6, 14, juce::Justification::centred);
        for (int slot = 0; slot < RackEngine::slotCount; ++slot)
        {
            const auto& s = r.slots[(size_t) slot];
            const int sy = 144 + juce::roundToInt(slot * slotHeight);
            const bool bypassed = s.plugin && s.bypass.load();
            const auto slotColour = !s.plugin ? juce::Colour(0xff202323)
                : (bypassed ? juce::Colour(0xff554e43) : activePlate);
            rackFinish::metal(g, { x + 6, (float) sy, cw - 12, slotHeight - 5 },
                              slotColour.brighter(0.17f), slotColour.darker(0.22f));
            g.setColour(s.plugin ? juce::Colour(0xfff9e8c8) : juce::Colour(0xffa3a8a3));
            g.setFont(11.0f);
            g.drawFittedText(s.plugin ? s.description.name : "+", (int) x + 7, sy + 3,
                (int) cw - 14, (int) slotHeight - 10, juce::Justification::centred, 2);
        }
        const int meterY = 150 + juce::roundToInt(8 * slotHeight);
        const int meterH = juce::jmax(42, height - meterY - 171);
        auto drawMeter = [&](int dx, float peak, const juce::String& label)
        {
            const float dB = juce::Decibels::gainToDecibels(peak, -60.0f);
            const float level = juce::jlimit(0.0f, 1.0f, (dB + 60.0f) / 60.0f);
            g.setColour(secondary); g.setFont(9.0f);
            g.drawText(label, (int) x + dx - 5, meterY - 15, 24, 14, juce::Justification::centred);
            g.setColour(juce::Colour(0xff101419));
            g.fillRoundedRectangle(x + dx - 1.0f, (float) meterY - 1.0f, 17.0f, (float) meterH + 2.0f, 2.0f);
            const int fill = juce::roundToInt(level * meterH);
            g.setColour(peak >= 1.0f ? danger :
                dB >= -6.0f ? juce::Colour(0xffffbc59) : juce::Colour(0xff70d390));
            for (int lit = 0; lit < fill; lit += 5)
                g.fillRect((int) x + dx + 1, meterY + meterH - lit - juce::jmin(3, fill - lit),
                           13, juce::jmin(3, fill - lit));
            g.setColour(juce::Colours::white); g.setFont(rackFinish::digits(9.0f));
            g.drawFittedText(dB <= -60.0f ? juce::String::fromUTF8("-∞") : juce::String(dB, 0),
                (int) x + dx - 7, meterY + meterH + 2, 30, 14, juce::Justification::centred, 1);
        };
        drawMeter(juce::roundToInt(cw * 0.24f), r.inputPeak.load(), "IN");
        drawMeter(juce::roundToInt(cw * 0.61f), r.outputPeak.load(), "OUT");
        g.setColour(secondary); g.setFont(10.0f);
        g.drawText("SALIDA", (int) x + 3, height - 147, (int) cw - 6, 13, juce::Justification::centred);
        g.drawText("OUT " + route(r.output[0]) + (r.channels == 2 ? "/" + route(r.output[1]) : ""),
            (int) x + 4, height - 72, (int) cw - 8, 19, juce::Justification::centred);
        g.drawText(juce::String(juce::Decibels::gainToDecibels(r.gain.load(), -60.0f), 1) + " dB",
            (int) x + 3, height - 51, (int) cw - 6, 18, juce::Justification::centred);
        const bool muted = owner.engine.isEffectivelyMuted(index);
        rackFinish::metal(g, { x + 7, (float) height - 29, cw - 14, 22 },
                          juce::Colour(muted ? 0xff9d4946 : 0xff3c5848),
                          juce::Colour(muted ? 0xff532629 : 0xff22352a));
        g.setColour(juce::Colours::white);
        g.drawText(muted ? (r.mute.load() ? "MUTE" : "GRUPO") : "ON",
                   (int) x + 7, height - 29, (int) cw - 14, 22, juce::Justification::centred);
    }
}

void MainComponent::Overview::mouseDown(const juce::MouseEvent& e)
{
    const int col = juce::jlimit(0, owner.visibleColumns() - 1, e.x * owner.visibleColumns() / juce::jmax(1, getWidth()));
    const int rack = owner.bank * 16 + col;
    owner.selected = rack;
    owner.rackList.selectRow(rack);
    owner.refresh();
    const auto target = localAreaToGlobal(juce::Rectangle<int>(e.x, e.y, 1, 1));
    if (e.mods.isPopupMenu())
    {
        owner.showOverviewContext(rack, target);
        return;
    }
    if (e.y >= getHeight() - 30)
    {
        auto& r = *owner.engine.racks[(size_t) rack];
        r.mute = !r.mute.load(); repaint(); return;
    }
    if (e.y >= 60 && e.y < 85)
    {
        owner.showOverviewRouting(rack, true, target);
        return;
    }
    if (e.y >= getHeight() - 77 && e.y < getHeight() - 49)
    {
        owner.showOverviewRouting(rack, false, target);
        return;
    }
    const float slotHeight = overviewSlotHeight(getHeight());
    if (e.y >= 144 && e.y < 144 + juce::roundToInt(RackEngine::slotCount * slotHeight))
    {
        const int slot = juce::jlimit(0, RackEngine::slotCount - 1, (int) ((e.y - 144) / slotHeight));
        if (owner.engine.racks[(size_t) rack]->slots[(size_t) slot].plugin)
            owner.openDock(slot);
        else owner.choosePlugin(slot);
        return;
    }
    owner.openDock(-1);
}

void MainComponent::paintListBoxItem(int row, juce::Graphics& g, int width, int height, bool isSelected)
{
    if (isSelected) { g.setColour(juce::Colour(0xff433724)); g.fillRoundedRectangle(2, 1, (float) width - 4, (float) height - 2, 6); }
    g.setColour(isSelected ? accent : secondary); g.setFont(14.0f);
    g.drawText(juce::String(row + 1).paddedLeft('0', 2) + "  " + engine.racks[(size_t) row]->name,
               12, 0, width - 18, height, juce::Justification::centredLeft, true);
}

void MainComponent::selectedRowsChanged(int row)
{
    if (row >= 0 && row < engine.getActiveRackCount()) { selected = row; refresh(); }
}

void MainComponent::updatePorts()
{
    auto* device = engine.deviceManager.getCurrentAudioDevice();
    const auto in = device ? device->getInputChannelNames() : juce::StringArray();
    const auto out = device ? device->getOutputChannelNames() : juce::StringArray();
    auto fill = [](juce::ComboBox& box, const juce::StringArray& names)
    {
        box.clear(juce::dontSendNotification); box.addItem("Sin conectar", 1);
        for (int i = 0; i < names.size(); ++i)
            box.addItem(juce::String(i + 1) + " - " + names[i], i + 2);
    };
    refreshing = true;
    for (int c = 0; c < 2; ++c) { fill(inputs[(size_t) c], in); fill(outputs[(size_t) c], out); }
    refreshing = false;
    patchPanel.refresh();
    refresh();
}

void MainComponent::refresh()
{
    refreshing = true;
    auto& r = *engine.racks[(size_t) selected];
    rackName.setText(r.name, false); mode.setSelectedId(r.channels, juce::dontSendNotification);
    for (int c = 0; c < 2; ++c)
    {
        inputs[(size_t) c].setSelectedId(r.input[(size_t) c] + 2, juce::dontSendNotification);
        outputs[(size_t) c].setSelectedId(r.output[(size_t) c] + 2, juce::dontSendNotification);
        inputs[(size_t) c].setEnabled(c < r.channels); outputs[(size_t) c].setEnabled(c < r.channels);
    }
    rackBypass.setToggleState(r.bypass.load(), juce::dontSendNotification);
    mute.setToggleState(r.mute.load(), juce::dontSendNotification);
    mute.setTooltip(engine.isEffectivelyMuted(selected) && !r.mute.load()
        ? juce::String::fromUTF8("Este canal está silenciado por un grupo. Desactiva el grupo para oírlo.")
        : "Mute individual del canal; no modifica los grupos.");
    gain.setValue(juce::Decibels::gainToDecibels(r.gain.load(), -60.0f), juce::dontSendNotification);
    for (int i = 0; i < RackEngine::slotCount; ++i)
    {
        auto& slot = r.slots[(size_t) i]; auto& row = rows[(size_t) i];
        const bool loaded = slot.plugin != nullptr;
        row.choose.setButtonText(juce::String(i + 1) + "   " + (loaded ? slot.description.name : "+ Cargar VST3"));
        row.parameters.setEnabled(loaded);
        row.edit.setEnabled(loaded); row.remove.setEnabled(loaded); row.bypass.setEnabled(loaded);
        row.up.setEnabled(loaded && i > 0); row.down.setEnabled(loaded && i < RackEngine::slotCount - 1);
        row.bypass.setToggleState(slot.bypass.load(), juce::dontSendNotification);
    }
    rackList.repaint(); overview.repaint(); refreshing = false;
    if (dockOpen && overviewMode) updateDock();
    if (overviewMode) updateOverviewGains();
}

void MainComponent::timerCallback()
{
    if (const int channel = networkRemote.takeSelectedChannel(); channel >= 0)
        followNetworkChannel(channel);
    remoteSettings.setTooltip(networkRemote.statusText());
    auto* d = engine.deviceManager.getCurrentAudioDevice();
    const auto signature = d ? d->getName() + d->getInputChannelNames().joinIntoString("|")
                                + "/" + d->getOutputChannelNames().joinIntoString("|") : "none";
    if (signature != deviceSignature) { engine.disarm(); deviceSignature = signature; updatePorts(); }
    if (wavesScan && !wavesScan->isThreadRunning())
    {
        for (const auto& desc : wavesScan->descriptions)
        {
            engine.knownPlugins.removeFromBlacklist(desc.fileOrIdentifier);
            engine.knownPlugins.addType(desc);
        }
        const auto report = wavesScan->report;
        wavesScan.reset();
        if (auto* dialog = dynamic_cast<juce::DialogWindow*>(pluginPanel.getComponent()))
            if (auto* search = dynamic_cast<PluginSearchPanel*>(dialog->getContentComponent()))
            {
                search->waves.setButtonText("Waves / CLA");
                search->waves.setEnabled(true);
                search->list->setEnabled(true);
            }
        refresh();
        updateActionButtons();
        juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::InfoIcon, "Resultado Waves / WaveShell", report);
    }
    if (const int request = midiRemote.takeSelectedRack(); request >= 0 && request < engine.getActiveRackCount())
    {
        selected = request;
        bank = request / 16;
        rackList.selectRow(request);
        refresh();
        if (dockOpen && overviewMode) openDock(-1);
    }
    overview.repaint();
    if (++cpuTick >= 6)
    {
        cpuTick = 0;
       #if JUCE_WINDOWS
        FILETIME idle {}, kernel {}, user {};
        if (GetSystemTimes(&idle, &kernel, &user))
        {
            auto value = [](const FILETIME& time) -> juce::uint64
            {
                return (static_cast<juce::uint64>(time.dwHighDateTime) << 32)
                       | static_cast<juce::uint64>(time.dwLowDateTime);
            };
            const auto nowIdle = value(idle);
            const auto nowTotal = value(kernel) + value(user);
            if (lastTotalTime != 0 && nowTotal > lastTotalTime && nowIdle >= lastIdleTime)
                cpuMeterValue = juce::jlimit(0.0, 1.0, 1.0 -
                    (double) (nowIdle - lastIdleTime) / (double) (nowTotal - lastTotalTime));
            lastIdleTime = nowIdle;
            lastTotalTime = nowTotal;
        }
       #elif JUCE_MAC
        host_cpu_load_info_data_t sample {};
        mach_msg_type_number_t count = HOST_CPU_LOAD_INFO_COUNT;
        if (host_statistics(mach_host_self(), HOST_CPU_LOAD_INFO,
                            reinterpret_cast<host_info_t>(&sample), &count) == KERN_SUCCESS)
        {
            juce::uint64 totalDelta = 0, idleDelta = 0;
            for (int state = 0; state < 4; ++state)
            {
                const auto now = static_cast<juce::uint32>(sample.cpu_ticks[state]);
                const auto delta = static_cast<juce::uint32>(now - lastMacCpuTicks[(size_t) state]);
                if (hasMacCpuSample)
                {
                    totalDelta += delta;
                    if (state == CPU_STATE_IDLE) idleDelta = delta;
                }
                lastMacCpuTicks[(size_t) state] = now;
            }
            hasMacCpuSample = true;
            if (totalDelta != 0)
                cpuMeterValue = juce::jlimit(0.0, 1.0,
                                            1.0 - (double) idleDelta / (double) totalDelta);
        }
       #else
        cpuMeterValue = juce::jlimit(0.0, 1.0, engine.cpu.load());
       #endif
        cpuMeter.repaint();
        if (d && engine.isArmed())
        {
            int maxPluginSamples = 0;
            for (int i = 0; i < engine.getActiveRackCount(); ++i)
                maxPluginSamples = juce::jmax(maxPluginSamples, engine.latency(i));
            const int samples = juce::jmax(0, engine.inputLatency.load())
                              + juce::jmax(0, engine.outputLatency.load()) + maxPluginSamples;
            latencySummary.setText("LAT ~" + juce::String(samples * 1000.0 / juce::jmax(1.0, engine.sampleRate.load()), 1) + " ms",
                                   juce::dontSendNotification);
        }
        else latencySummary.setText("LAT --", juce::dontSendNotification);
        updateActionButtons();
        if (midiRemote.active())
        {
            if (overviewMode) updateOverviewGains();
            if (!gain.isMouseOverOrDragging())
                gain.setValue(juce::Decibels::gainToDecibels(
                    engine.racks[(size_t) selected]->gain.load(), -60.0f), juce::dontSendNotification);
            mute.setToggleState(engine.racks[(size_t) selected]->mute.load(), juce::dontSendNotification);
            rackBypass.setToggleState(engine.racks[(size_t) selected]->bypass.load(), juce::dontSendNotification);
        }
    }
    const bool active = engine.isArmed();
    live.setButtonText(active ? "AUDIO ACTIVO" : "ACTIVAR AUDIO");
    auto& r = *engine.racks[(size_t) selected];
    const bool clipping = r.outputPeak.load() >= 1.0f;
    meter.setColour(juce::Label::textColourId, clipping ? danger : accent);
    meter.setText("IN " + db(r.inputPeak.load()) + " dBFS   OUT " + db(r.outputPeak.load())
                  + " dBFS" + (clipping ? "  CLIP" : ""), juce::dontSendNotification);
    const double sr = engine.sampleRate.load();
    const auto pluginSamples = engine.latency(selected);
    latencyLabel.setText("Latencia declarada: plugins " + juce::String(pluginSamples) + " muestras | dispositivo "
        + juce::String(1000.0 * (engine.inputLatency.load() + engine.outputLatency.load()) / sr, 2)
        + juce::String::fromUTF8(" ms. Sin compensación entre racks."), juce::dontSendNotification);
    const auto detail = d ? d->getName() + " | " + juce::String(sr / 1000.0, 1) + " kHz / "
        + juce::String(engine.blockSize.load()) + " samples" : "Selecciona una consola en Dispositivo";
    status.setColour(juce::Label::textColourId, engine.outputClipped.load() ? danger : secondary);
    status.setText(juce::String(active ? "LIVE   " : "SILENCIADO   ") + detail
        + "\nCarga callback " + juce::String(engine.cpu.load() * 100.0, 1) + "% | Bloques omitidos "
        + juce::String((int) engine.droppedBlocks.load()) + " | SUMA " + db(engine.outputPeak.load())
        + " dBFS" + (engine.outputClipped.load() ? " CLIP" : ""), juce::dontSendNotification);
    // Configuration operations are deliberately unavailable while a scanner/device panel is open.
    live.setEnabled(pluginPanel == nullptr && devicePanel == nullptr && wavesScan == nullptr);
    plugins.setEnabled(wavesScan == nullptr);
}

void MainComponent::showAudio()
{
    engine.disarm();
    if (juce::RuntimePermissions::isRequired(juce::RuntimePermissions::recordAudio)
        && !juce::RuntimePermissions::isGranted(juce::RuntimePermissions::recordAudio))
    {
        juce::Component::SafePointer<MainComponent> safe(this);
        juce::RuntimePermissions::request(juce::RuntimePermissions::recordAudio, [safe](bool granted)
        {
            if (!safe) return;
            if (granted) safe->showAudio();
            else safe->message(juce::String::fromUTF8("Autoriza el acceso al micrófono en Ajustes del Sistema > Privacidad y seguridad para recibir audio de la consola."));
        });
        return;
    }
    if (devicePanel) { devicePanel->toFront(true); return; }
    auto* selector = new juce::AudioDeviceSelectorComponent(engine.deviceManager, 0, 64, 0, 64,
                                                           false, false, true, false);
    selector->setSize(620, 540);
    juce::DialogWindow::LaunchOptions options;
    #if JUCE_WINDOWS
    options.dialogTitle = juce::String::fromUTF8("Audio / ASIO o WASAPI - activa los puertos que utilizarás");
   #else
    options.dialogTitle = juce::String::fromUTF8("Audio / Core Audio - activa los puertos que utilizarás");
   #endif
    options.dialogBackgroundColour = panel; options.useNativeTitleBar = true;
    options.resizable = false; options.content.setOwned(selector);
    devicePanel = options.launchAsync();
}

void MainComponent::showPlugins()
{
    engine.disarm();
    if (wavesScan) { message(juce::String::fromUTF8("Espera a que termine la búsqueda de Waves.")); return; }
    if (pluginPanel) { pluginPanel->toFront(true); return; }
    auto* list = new juce::PluginListComponent(engine.formats, engine.knownPlugins,
        engine.dataFolder().getChildFile("scan-dead-man.txt"), nullptr, false);
    gsuite::log("SCAN panel opened. Use Common Files/VST3 for WaveShell.");
    // The host thread coordinates one worker process per candidate.
    list->setNumberOfThreadsForScanning(1);
    list->setOptionsButtonText("Opciones / Buscar VST3"); list->setSize(830, 520);
    juce::DialogWindow::LaunchOptions options;
    options.dialogTitle = "Plugins VST3 - escanea con el audio silenciado";
    options.dialogBackgroundColour = panel; options.useNativeTitleBar = true;
    juce::Component::SafePointer<MainComponent> safe(this);
    options.resizable = true;
    options.content.setOwned(new PluginSearchPanel(list, [safe](juce::Component& anchor)
    {
        if (safe) safe->wavesMenu(anchor);
    }));
    pluginPanel = options.launchAsync();
}

void MainComponent::choosePlugin(int slot)
{
    const auto types = engine.knownPlugins.getTypes();
    const int rack = selected;
    juce::Component::SafePointer<MainComponent> safe(this);
    auto picker = std::make_unique<GsuitePluginPicker>(types,
        [safe, rack, slot](const juce::PluginDescription& desc)
        {
            if (!safe || rack >= safe->engine.getActiveRackCount()) return;
            safe->closeEditors();
            const auto error = safe->engine.loadPlugin(rack, slot, desc);
            safe->selected = rack;
            safe->bank = rack / 16;
            safe->rackList.selectRow(rack);
            safe->message(error);
            safe->refresh();
            if (error.isEmpty() && safe->overviewMode) safe->openDock(slot);
        },
        [safe] { if (safe) safe->showPlugins(); },
        [safe](juce::Component& anchor) { if (safe) safe->wavesMenu(anchor); });
    juce::Rectangle<int> anchor;
    if (overviewMode)
    {
        const int col = rack % 16;
        const float slotHeight = overviewSlotHeight(overview.getHeight());
        anchor = overview.localAreaToGlobal(juce::Rectangle<int>(
            juce::roundToInt(col * overview.getWidth() / (float) visibleColumns()),
            144 + juce::roundToInt(slot * slotHeight), juce::jmax(20, overview.getWidth() / visibleColumns()), 35));
    }
    else anchor = rows[(size_t) slot].choose.getScreenBounds();
    auto* pickerPtr = picker.get();
    juce::CallOutBox::launchAsynchronously(std::move(picker), anchor, nullptr);
    pickerPtr->focusSearch();
}

void MainComponent::updateDock()
{
    if (!dockOpen || !overviewMode) return;
    const auto& rack = *engine.racks[(size_t) selected];
    dockTitle.setText("CANAL " + juce::String(selected + 1) + juce::String::fromUTF8("  ·  ") + rack.name,
                      juce::dontSendNotification);
    for (int i = 0; i < RackEngine::slotCount; ++i)
    {
        const auto& slot = rack.slots[(size_t) i];
        auto& button = dockSlots[(size_t) i];
        button.setButtonText(juce::String(i + 1) + "  " +
            (slot.plugin ? slot.description.name : juce::String::fromUTF8("+ Añadir plugin")));
        button.setColour(juce::TextButton::buttonColourId,
            i == dockSlot ? juce::Colour(0xff64502f) : juce::Colour(0xff333636));
    }
}

void MainComponent::openDock(int slot)
{
    jassert(juce::MessageManager::getInstance()->isThisTheMessageThread());
    if (slot >= 0 && slot < RackEngine::slotCount
        && engine.racks[(size_t) selected]->slots[(size_t) slot].plugin)
        lastPluginSlots[(size_t) selected] = slot;
    dockOpen = true;
    closeEditors();
    setOverview(true);
    dockSlot = slot;
    if (slot >= 0 && slot < RackEngine::slotCount)
    {
        if (auto* plugin = engine.racks[(size_t) selected]->slots[(size_t) slot].plugin.get())
        {
            gsuite::log("DOCK begin: " + plugin->getName());
            try
            {
                juce::AudioProcessorEditor* editor = nullptr;
                if (!safeEditors.getToggleState() && plugin->hasEditor())
                {
                    gsuite::editorMarker().replaceWithText(plugin->getName());
                    editor = plugin->createEditorIfNeeded();
                }
                if (!editor)
                {
                    gsuite::editorMarker().deleteFile();
                    editor = new juce::GenericAudioProcessorEditor(*plugin);
                }
                dockViewport.setViewedComponent(editor, true);
                gsuite::log("DOCK opened: " + plugin->getName());
            }
            catch (...)
            {
                gsuite::log("DOCK editor exception: " + plugin->getName());
                safeEditors.setToggleState(true, juce::dontSendNotification);
                saveUiPreferences();
                gsuite::editorMarker().deleteFile();
                dockViewport.setViewedComponent(new juce::GenericAudioProcessorEditor(*plugin), true);
                message(juce::String::fromUTF8("La interfaz del fabricante falló. Se abrieron los controles seguros."));
            }
        }
    }
    updateDock();
}

void MainComponent::showOverviewRouting(int rackIndex, bool input, juce::Rectangle<int> target)
{
    auto* device = engine.deviceManager.getCurrentAudioDevice();
    if (!device)
    {
        message("Selecciona primero el dispositivo de audio.");
        return;
    }
    const auto names = input ? device->getInputChannelNames() : device->getOutputChannelNames();
    const auto& rack = *engine.racks[(size_t) rackIndex];
    juce::PopupMenu menu;
    for (int side = 0; side < rack.channels; ++side)
    {
        juce::PopupMenu ports;
        const int current = input ? rack.input[(size_t) side] : rack.output[(size_t) side];
        ports.addItem(100 + side * 100, "Sin conectar", true, current == -1);
        for (int port = 0; port < names.size() && port < 98; ++port)
            ports.addItem(101 + side * 100 + port,
                juce::String(port + 1) + juce::String::fromUTF8(" · ") + names[port], true, current == port);
        menu.addSubMenu(juce::String(input ? "Entrada " : "Salida ") +
            (side == 0 ? "L" : "R"), ports);
    }
    juce::Component::SafePointer<MainComponent> safe(this);
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetScreenArea(target),
        [safe, rackIndex, input](int chosen)
        {
            if (!safe || chosen < 100 || rackIndex >= safe->engine.getActiveRackCount()) return;
            const int side = (chosen - 100) / 100;
            const int port = (chosen - 100) % 100 - 1;
            auto* currentDevice = safe->engine.deviceManager.getCurrentAudioDevice();
            if (!currentDevice) return;
            const auto actualNames = input ? currentDevice->getInputChannelNames()
                                           : currentDevice->getOutputChannelNames();
            if (port >= actualNames.size()) return;
            if (side < 0 || side >= safe->engine.racks[(size_t) rackIndex]->channels) return;
            safe->engine.disarm();
            {
                const juce::ScopedLock guard(safe->engine.lock);
                auto& route = input ? safe->engine.racks[(size_t) rackIndex]->input
                                    : safe->engine.racks[(size_t) rackIndex]->output;
                route[(size_t) side] = port;
            }
            safe->refresh();
        });
}

void MainComponent::showOverviewContext(int rackIndex, juce::Rectangle<int> target)
{
    juce::PopupMenu menu;
    menu.addItem(1, "Copiar plugins de este canal");
    menu.addItem(2, "Pegar plugins en este canal", hasCopiedChain);
    menu.addSeparator();
    menu.addItem(3, "Editar entradas...");
    menu.addItem(4, "Editar salidas...");
    juce::PopupMenu groups;
    for (int group = 0; group < RackEngine::muteGroupCount; ++group)
        groups.addItem(10 + group, "Grupo " + juce::String(group + 1), true,
                       engine.isGroupMember(rackIndex, group));
    menu.addSubMenu("Asignar a grupo de muteo", groups);
    juce::Component::SafePointer<MainComponent> safe(this);
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetScreenArea(target),
        [safe, rackIndex, target](int action)
        {
            if (!safe || rackIndex >= safe->engine.getActiveRackCount()) return;
            if (action == 1)
            {
                const auto error = safe->engine.copyPluginChain(rackIndex, safe->copiedChain);
                safe->hasCopiedChain = error.isEmpty();
                safe->message(error);
            }
            if (action == 2 && safe->hasCopiedChain)
            {
                safe->closeEditors();
                safe->message(safe->engine.pastePluginChain(rackIndex, safe->copiedChain));
                safe->refresh();
            }
            if (action == 3 || action == 4)
                safe->showOverviewRouting(rackIndex, action == 3, target);
            if (action >= 10 && action < 10 + RackEngine::muteGroupCount)
            {
                const int group = action - 10;
                safe->engine.setGroupMembership(rackIndex, group,
                    !safe->engine.isGroupMember(rackIndex, group));
                safe->overview.repaint();
            }
        });
}

void MainComponent::updateActionButtons()
{
    auto actionName = [](int action) -> juce::String
    {
        if (action == 0) return "Asignar...";
        if (action == 1) return "Mute canal";
        if (action == 2) return "Bypass canal";
        if (action == 3) return "Audio ON/OFF";
        if (action == 4) return "Silenciar todo";
        if (action == 5) return "Borrar CLIP";
        if (action >= 6 && action <= 9) return "Mute grupo " + juce::String(action - 5);
        if (action >= 10 && action <= 17) return "Bypass VST " + juce::String(action - 9);
        return "Canal " + juce::String(action - (int) RackEngine::MacroAction::selectChannel1 + 1);
    };
    for (int i = 0; i < RackEngine::macroCount; ++i)
    {
        const auto caption = juce::String(i + 1) + "  " + actionName(engine.getMacroAction(i));
        showMacroButtons[(size_t) i].setButtonText(caption);
        const auto shortName = actionName(engine.getMacroAction(i))
            .replace("Asignar...", "LIBRE").replace("Mute grupo ", "MUTE G");
        macroButtons[(size_t) i].setButtonText(juce::String(i + 1) + "  " + shortName);
    }
    const auto types = engine.knownPlugins.getTypes();
    for (int i = 0; i < RackEngine::hotPluginCount; ++i)
    {
        juce::String name = "+ ASIGNAR PLUGIN";
        for (const auto& type : types)
            if (type.createIdentifierString() == engine.hotPlugins[(size_t) i])
            { name = type.name; break; }
        hotButtons[(size_t) i].setButtonText(juce::String(i + 1) + "  " + name);
    }
    for (int group = 0; group < RackEngine::muteGroupCount; ++group)
    {
        auto& button = groupButtons[(size_t) group];
        button.setButtonText("MUTE " + juce::String(group + 1)
            + (engine.isGroupMuted(group) ? "  ON" : "  OFF"));
        button.setColour(juce::TextButton::buttonColourId,
            engine.isGroupMuted(group) ? juce::Colour(0xff843a47) : juce::Colour(0xff365045));
    }
}

void MainComponent::showMacroMenu(int button)
{
    juce::PopupMenu menu;
    const juce::StringArray names { "Sin asignar", "Mute del canal seleccionado", "Bypass del canal seleccionado",
        "Activar / desactivar audio", "Silenciar todo", "Borrar CLIP" };
    for (int i = 0; i < names.size(); ++i)
        menu.addItem(i + 1, names[i], true, engine.getMacroAction(button) == i);
    juce::PopupMenu groups, slots, channels;
    for (int i = 0; i < RackEngine::muteGroupCount; ++i)
        groups.addItem(i + 7, "Mute grupo " + juce::String(i + 1), true,
                       engine.getMacroAction(button) == i + 6);
    for (int i = 0; i < RackEngine::slotCount; ++i)
        slots.addItem(i + 11, "Bypass plugin " + juce::String(i + 1) + " del canal seleccionado", true,
                      engine.getMacroAction(button) == i + 10);
    for (int i = 0; i < RackEngine::rackCount; ++i)
        channels.addItem(i + 19, "Seleccionar canal " + juce::String(i + 1), true,
                         engine.getMacroAction(button) == i + 18);
    menu.addSubMenu("Grupos", groups);
    menu.addSubMenu("Plugins", slots);
    menu.addSubMenu("Canales", channels);
    juce::Component::SafePointer<MainComponent> safe(this);
    auto& anchor = page == Page::show ? showMacroButtons[(size_t) button]
                  : macroButtons[(size_t) button];
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(anchor),
        [safe, button](int choice)
        {
            if (safe && choice > 0 && safe->engine.setMacroAction(button, choice - 1))
                safe->updateActionButtons();
        });
}

void MainComponent::showHotPicker(int index)
{
    const auto types = engine.knownPlugins.getTypes();
    juce::Component::SafePointer<MainComponent> safe(this);
    auto picker = std::make_unique<GsuitePluginPicker>(types,
        [safe, index](const juce::PluginDescription& desc)
        {
            if (!safe) return;
            safe->engine.hotPlugins[(size_t) index] = desc.createIdentifierString();
            safe->updateActionButtons();
        },
        [safe] { if (safe) safe->showPlugins(); },
        [safe](juce::Component& anchor) { if (safe) safe->wavesMenu(anchor); });
    auto* ptr = picker.get();
    juce::CallOutBox::launchAsynchronously(std::move(picker), hotButtons[(size_t) index].getScreenBounds(), nullptr);
    ptr->focusSearch();
}

void MainComponent::runHot(int index)
{
    if (engine.hotPlugins[(size_t) index].isEmpty()) { showHotPicker(index); return; }
    for (const auto& desc : engine.knownPlugins.getTypes())
        if (desc.createIdentifierString() == engine.hotPlugins[(size_t) index])
        {
            auto& rack = *engine.racks[(size_t) selected];
            for (int slot = 0; slot < RackEngine::slotCount; ++slot)
                if (!rack.slots[(size_t) slot].plugin)
                {
                    const auto error = engine.loadPlugin(selected, slot, desc);
                    message(error);
                    refresh();
                    if (error.isEmpty()) { setOverview(true); openDock(slot); }
                    return;
                }
            message("El canal no tiene espacios libres para otro plugin.");
            return;
        }
    message(juce::String::fromUTF8("El plugin favorito ya no aparece en la lista. Escanéalo de nuevo o reasigna este botón."));
}

void MainComponent::saveUiPreferences()
{
    auto* data = new juce::DynamicObject();
    data->setProperty("safeEditors", safeEditors.getToggleState());
    if (!engine.dataFolder().getChildFile("ui-settings.json")
            .replaceWithText(juce::JSON::toString(juce::var(data))))
        message("No se pudo guardar la preferencia del Editor seguro.");
}

void MainComponent::keyAssignments(bool exporting)
{
    chooser = std::make_unique<juce::FileChooser>(
        exporting ? "Exportar teclas de usuario" : "Importar teclas de usuario",
        juce::File::getSpecialLocation(juce::File::userDocumentsDirectory)
            .getChildFile("G-RACK-Teclas.grkeys"), "*.grkeys");
    const int flags = (exporting ? juce::FileBrowserComponent::saveMode
                                 : juce::FileBrowserComponent::openMode)
                    | juce::FileBrowserComponent::canSelectFiles;
    juce::Component::SafePointer<MainComponent> safe(this);
    chooser->launchAsync(flags, [safe, exporting](const juce::FileChooser& fc)
    {
        if (!safe || fc.getResult() == juce::File()) return;
        auto file = fc.getResult();
        if (exporting)
        {
            if (file.getFileExtension().isEmpty()) file = file.withFileExtension("grkeys");
            auto* data = new juce::DynamicObject();
            data->setProperty("version", 1);
            juce::Array<juce::var> actions;
            for (int i = 0; i < RackEngine::macroCount; ++i)
                actions.add(safe->engine.getMacroAction(i));
            data->setProperty("actions", actions);
            if (!file.replaceWithText(juce::JSON::toString(juce::var(data))))
                safe->message(juce::String::fromUTF8("No se pudo exportar la asignación de teclas."));
            return;
        }
        if (!file.existsAsFile() || file.getSize() > 32768)
        { safe->message(juce::String::fromUTF8("Archivo de teclas no válido.")); return; }
        const auto data = juce::JSON::parse(file);
        if (!data.isObject())
        { safe->message(juce::String::fromUTF8("Archivo de teclas no válido.")); return; }
        const auto* actions = data["actions"].getArray();
        if ((int) data["version"] != 1 || !actions || actions->size() != RackEngine::macroCount)
        { safe->message(juce::String::fromUTF8("Archivo de teclas no válido.")); return; }
        std::array<int, RackEngine::macroCount> staged {};
        for (int i = 0; i < RackEngine::macroCount; ++i)
        {
            const auto& action = (*actions)[i];
            if (!action.isInt() || (int) action < 0 ||
                (int) action > (int) RackEngine::MacroAction::selectChannel1 + RackEngine::rackCount - 1)
            { safe->message(juce::String::fromUTF8("Acción de tecla fuera de rango.")); return; }
            staged[(size_t) i] = (int) action;
        }
        for (int i = 0; i < RackEngine::macroCount; ++i)
            safe->engine.setMacroAction(i, staged[(size_t) i]);
        safe->updateActionButtons();
    });
}

void MainComponent::refreshSnapshots()
{
    const int selectedSlot = juce::jmax(1, snapshotSelector.getSelectedId());
    snapshotSelector.clear(juce::dontSendNotification);
    auto folder = engine.dataFolder().getChildFile("Snapshots").getChildFile(engine.sessionId);
    for (int i = 1; i <= 8; ++i)
    {
        auto file = folder.getChildFile("snapshot-" + juce::String(i) + ".gsrack");
        snapshotSelector.addItem("Snapshot " + juce::String(i) +
            (file.existsAsFile() ? juce::String("  /  guardado") : juce::String::fromUTF8("  /  vacío")), i);
    }
    snapshotSelector.setSelectedId(selectedSlot, juce::dontSendNotification);
}

void MainComponent::saveSnapshot(bool recall)
{
    const int slot = snapshotSelector.getSelectedId();
    if (slot < 1 || slot > 8) return;
    auto folder = engine.dataFolder().getChildFile("Snapshots").getChildFile(engine.sessionId);
    folder.createDirectory();
    auto file = folder.getChildFile("snapshot-" + juce::String(slot) + ".gsrack");
    if (recall && !file.existsAsFile())
    {
        message(juce::String::fromUTF8("Este snapshot todavía está vacío."));
        return;
    }
    closeEditors();
    const auto result = recall ? engine.loadSession(file) : engine.saveSession(file);
    if (result.isNotEmpty()) { message(result); return; }
    if (recall)
    {
        bank = 0; selected = 0;
        updateRackCountControls(); rackList.selectRow(0);
        sessionNotes.setText(engine.sessionNotes, juce::dontSendNotification);
        tempoLabel.setText(juce::String(engine.playHead.bpm.load(), 1) + " BPM", juce::dontSendNotification);
        tempoInput.setText(juce::String(engine.playHead.bpm.load(), 1), juce::dontSendNotification);
        updateActionButtons(); refresh();
    }
    refreshSnapshots();
    notice = (recall ? "Snapshot recuperado" : "Snapshot guardado") +
        juce::String(" en el espacio ") + juce::String(slot) + juce::String::fromUTF8(". Audio silenciado; reactívalo cuando estés listo.");
}

void MainComponent::runMacro(int button)
{
    const int action = engine.getMacroAction(button);
    if (action == 0) { showMacroMenu(button); return; }
    if (action == 1) engine.racks[(size_t) selected]->mute = !engine.racks[(size_t) selected]->mute.load();
    else if (action == 2) engine.racks[(size_t) selected]->bypass = !engine.racks[(size_t) selected]->bypass.load();
    else if (action == 3) { if (engine.isArmed()) engine.disarm(); else message(engine.arm()); }
    else if (action == 4) engine.disarm();
    else if (action == 5) engine.outputClipped = false;
    else if (action >= 6 && action <= 9)
        engine.setGroupMuted(action - 6, !engine.isGroupMuted(action - 6));
    else if (action >= 10 && action <= 17)
    {
        auto& slot = engine.racks[(size_t) selected]->slots[(size_t) (action - 10)];
        if (slot.plugin) slot.bypass = !slot.bypass.load();
    }
    else if (action >= 18 && action < 18 + RackEngine::rackCount)
    {
        const int channel = action - 18;
        if (channel >= engine.getActiveRackCount()) return;
        selected = channel; bank = channel / 16;
        rackList.selectRow(channel);
        updateOverviewGains();
    }
    refresh(); updateActionButtons(); overview.repaint();
}

void MainComponent::showGroupMenu(int group)
{
    juce::PopupMenu menu;
    menu.addItem(1, "Mutear / desmutear grupo", true, engine.isGroupMuted(group));
    menu.addSeparator();
    menu.addSectionHeader("Canales del grupo (clic para cambiar)");
    for (int channel = 0; channel < engine.getActiveRackCount(); ++channel)
        menu.addItem(100 + channel,
            juce::String(channel + 1).paddedLeft('0', 2) + "  " + engine.racks[(size_t) channel]->name,
            true, engine.isGroupMember(channel, group));
    juce::Component::SafePointer<MainComponent> safe(this);
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(groupButtons[(size_t) group]),
        [safe, group](int choice)
        {
            if (!safe || choice == 0) return;
            if (choice == 1) safe->engine.setGroupMuted(group, !safe->engine.isGroupMuted(group));
            if (choice >= 100 && choice - 100 < safe->engine.getActiveRackCount())
            {
                const int channel = choice - 100;
                safe->engine.setGroupMembership(channel, group,
                    !safe->engine.isGroupMember(channel, group));
            }
            safe->updateActionButtons(); safe->overview.repaint();
        });
}

void MainComponent::loadNetworkSettings()
{
    const auto file = engine.dataFolder().getChildFile("mixing-station-network.json");
    if (!file.existsAsFile()) return;
    const auto data = juce::JSON::parse(file);
    if (!data.isObject()) return;
    MixingStationRemote::Settings settings;
    if (data["address"].isString()) settings.address = data["address"].toString();
    settings.enabled = data["enabled"].isBool() && (bool) data["enabled"];
    settings.openPlugin = !data.hasProperty("openPlugin") || (bool) data["openPlugin"];
    if (const auto* mappings = data["racks"].getArray())
        for (int i = 0; i < juce::jmin(mappings->size(), MixingStationRemote::channelCount); ++i)
            if ((*mappings)[i].isInt())
                settings.racks[(size_t) i] = juce::jlimit(-1, RackEngine::rackCount - 1, (int) (*mappings)[i]);
    const auto error = networkRemote.configure(settings);
    if (error.isNotEmpty()) gsuite::log("NETWORK settings: " + error);
}

juce::String MainComponent::applyNetworkSettings(MixingStationRemote::Settings settings)
{
    if (const auto error = networkRemote.configure(settings); error.isNotEmpty()) return error;
    const auto& saved = networkRemote.getSettings();
    auto* data = new juce::DynamicObject();
    data->setProperty("address", saved.address); data->setProperty("enabled", saved.enabled);
    data->setProperty("openPlugin", saved.openPlugin);
    juce::Array<juce::var> mappings;
    for (const int rack : saved.racks) mappings.add(rack);
    data->setProperty("racks", mappings);
    if (!engine.dataFolder().getChildFile("mixing-station-network.json").replaceWithText(juce::JSON::toString(juce::var(data))))
        return juce::String::fromUTF8("La conexión se aplicó, pero no se pudieron guardar los ajustes.");
    return {};
}

void MainComponent::showNetworkSettings()
{
    juce::Component::SafePointer<MainComponent> safe(this);
    juce::DialogWindow::LaunchOptions options;
    options.dialogTitle = "Mixing Station / Red";
    options.dialogBackgroundColour = juce::Colour(0xff1b222a);
    options.escapeKeyTriggersCloseButton = true;
    options.useNativeTitleBar = true;
    options.resizable = false;
    options.content.setOwned(new NetworkSettingsPanel(networkRemote.getSettings(), engine.getActiveRackCount(),
        [safe](MixingStationRemote::Settings settings)
        { return safe ? safe->applyNetworkSettings(settings) : juce::String("G-RACK se ha cerrado."); },
        [safe] { return safe ? safe->networkRemote.statusText() : juce::String("G-RACK se ha cerrado."); }));
    options.launchAsync();
}

void MainComponent::followNetworkChannel(int channel)
{
    if (channel < 0 || channel >= MixingStationRemote::channelCount) return;
    const auto& settings = networkRemote.getSettings();
    if (!settings.enabled) return;
    const int target = settings.racks[(size_t) channel];
    if (target < 0 || target >= engine.getActiveRackCount()) return;
    const bool changed = selected != target;
    if (changed) closeEditors();
    selected = target; bank = target / 16;
    rackList.selectRow(target, false, false);
    refresh(); resized();
    if (settings.openPlugin)
    {
        int slot = lastPluginSlots[(size_t) target];
        if (slot < 0 || slot >= RackEngine::slotCount || !engine.racks[(size_t) target]->slots[(size_t) slot].plugin)
        {
            slot = -1;
            for (int i = 0; i < RackEngine::slotCount; ++i)
                if (engine.racks[(size_t) target]->slots[(size_t) i].plugin) { slot = i; break; }
        }
        if (overviewMode) openDock(slot);
        else if (slot >= 0) openEditor(slot);
    }
    else if (dockOpen && overviewMode) updateDock();
}

void MainComponent::showRemoteSettings()
{
    juce::PopupMenu menu;
    menu.addItem(4, "Mixing Station / Red...");
    menu.addItem(5, "Red: " + networkRemote.statusText(), false);
    menu.addSeparator();
    const auto available = juce::MidiInput::getAvailableDevices();
    menu.addItem(1, "Desactivar control MIDI", midiRemote.active());
    menu.addSeparator();
    for (int i = 0; i < available.size(); ++i)
        menu.addItem(i + 10, available[i].name, true,
                     midiRemote.active() && available[i].name == midiRemote.getName());
    if (available.isEmpty())
        menu.addItem(2, "No hay entradas MIDI disponibles", false);
    menu.addSeparator();
    menu.addItem(3, juce::String::fromUTF8("Ver guía de Mixing Station"));
    juce::Component::SafePointer<MainComponent> safe(this);
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(remoteSettings),
        [safe, available](int choice)
        {
            if (!safe) return;
            if (choice == 1)
            {
                safe->midiRemote.stop();
                safe->remoteSettings.setButtonText("Ajustes / Red");
            }
            else if (choice >= 10 && choice - 10 < available.size())
            {
                const auto error = safe->midiRemote.start(available[choice - 10].identifier);
                safe->message(error);
                safe->remoteSettings.setButtonText("Ajustes / Red");
            }
            else if (choice == 4) safe->showNetworkSettings();
            else if (choice == 3)
                juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::InfoIcon,
                    "Control MIDI desde Mixing Station",
                    juce::String::fromUTF8(
                    "Selecciona una entrada MIDI conectada a Mixing Station. En Mixing Station, "
                    "asigna acciones MIDI > Send/Receive a controles de una vista personalizada.\n\n"
                    "CC 0-31 identifican los canales 1-32 de GSUITE. Canal MIDI 1: volumen de entrada. "
                    "Canal MIDI 2: volumen de salida. Canal MIDI 3: mute (valor 64-127 = activo). "
                    "Canal MIDI 4: bypass del rack (valor 64-127 = activo). "
                    "Canal MIDI 5, CC 0: seleccionar canal (valor 0-31).\n\n"
                    "Los faders usan valores 0-127 para -60 a +12 dB. "
                    "La entrada MIDI debe llegar al PC que ejecuta G-RACK. "
                    "La consola permanece conectada a Mixing Station por su método habitual."));
        });
}

void MainComponent::openEditor(int slot, bool forceGeneric)
{
    jassert(juce::MessageManager::getInstance()->isThisTheMessageThread());
    auto* p = engine.racks[(size_t) selected]->slots[(size_t) slot].plugin.get();
    if (!p) return;
    lastPluginSlots[(size_t) selected] = slot;
    const bool generic = forceGeneric || safeEditors.getToggleState();
    for (auto& editor : editors)
        if (editor->processor == p && editor->genericEditor == generic)
        { editor->setVisible(true); editor->toFront(true); return; }
    closeEditors();
    gsuite::log("EDITOR begin: " + p->getName() + (generic ? " generic" : " native"));
    if (!generic) gsuite::editorMarker().replaceWithText(p->getName());
    try
    {
        editors.push_back(std::make_unique<PluginWindow>(*p, generic));
        gsuite::log("EDITOR opened: " + p->getName());
    }
    catch (const std::exception& error)
    {
        gsuite::log("EDITOR exception: " + juce::String(error.what()));
        message("No se pudo abrir el editor. Activa Editor seguro y vuelve a intentarlo.");
    }
    catch (...)
    {
        gsuite::log("EDITOR exception unknown");
        message("No se pudo abrir el editor. Activa Editor seguro.");
    }
}

void MainComponent::explainWaves()
{
    juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::InfoIcon, "Waves / CLA - VST3",
   #if JUCE_MAC
        juce::String::fromUTF8(
            "Instala y activa Waves con Waves Central. Escanea WaveShell en "
            "/Library/Audio/Plug-Ins/VST3 o ~/Library/Audio/Plug-Ins/VST3. "
            "Elige la variante Mono o Stereo según tu rack. "
            "Si el editor del fabricante no abre, prueba Editor seguro.")
   #else
        juce::String::fromUTF8(
        "Busca los archivos WaveShell...VST3...x64.vst3 en:\n"
        "C:\\Program Files\\Common Files\\VST3\n\n"
        "La carpeta C:\\Program Files (x86)\\Waves\\Plug-Ins V15 contiene los componentes internos. "
        "No se cargan directamente como VST3. Si WaveShell pide localizar los plugins, indica esa carpeta.\n\n"
        "En Escanear VST3 > Opciones, vuelve a buscar VST3 y reintenta los archivos excluidos si una búsqueda anterior falló. "
        "Elige la variante Mono o Stereo que coincida con el rack. Comprueba la activación en Waves Central.\n\n"
        "Editor seguro abre los parámetros sin la interfaz del fabricante. Desactívalo para probar la ventana original. "
        "Diagnóstico abre la carpeta del registro diagnostico.log.")
   #endif
    );
}

void MainComponent::session(bool saving)
{
    engine.disarm(); closeEditors();
    chooser = std::make_unique<juce::FileChooser>(saving ? juce::String::fromUTF8("Guardar sesión GSUITE") : juce::String::fromUTF8("Abrir sesión GSUITE"),
        juce::File::getSpecialLocation(juce::File::userDocumentsDirectory).getChildFile(juce::String::fromUTF8("Mi sesión.gsrack")), "*.gsrack;*.gasrack");
    const int flags = saving ? juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles
                            | juce::FileBrowserComponent::warnAboutOverwriting
                            : juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles;
    juce::Component::SafePointer<MainComponent> safe(this);
    chooser->launchAsync(flags, [safe, saving](const juce::FileChooser& fc)
    {
        if (!safe || fc.getResult() == juce::File()) return;
        const auto f = saving && fc.getResult().getFileExtension().isEmpty()
            ? fc.getResult().withFileExtension("gsrack") : fc.getResult();
        const auto result = saving ? safe->engine.saveSession(f) : safe->engine.loadSession(f);
        safe->message(result);
        if (!saving && result.isEmpty())
        {
            safe->bank = juce::jmin(safe->bank, (safe->engine.getActiveRackCount() - 1) / 16);
            safe->selected = juce::jmin(safe->selected, safe->engine.getActiveRackCount() - 1);
            safe->updateRackCountControls();
            safe->rackList.selectRow(safe->selected);
            safe->sessionNotes.setText(safe->engine.sessionNotes, juce::dontSendNotification);
            safe->tempoLabel.setText(juce::String(safe->engine.playHead.bpm.load(), 1) + " BPM",
                                     juce::dontSendNotification);
            safe->tempoInput.setText(juce::String(safe->engine.playHead.bpm.load(), 1),
                                     juce::dontSendNotification);
            safe->updateActionButtons();
            safe->patchPanel.refresh();
            safe->refreshSnapshots();
        }
        safe->refresh();
    });
}

int MainComponent::runUiTest(const juce::File& pluginFile, const juce::File& screenshot)
{
    // Check that localized UI strings survive the compiler and JUCE's text conversion.
    if (open.getButtonText() != juce::String::fromUTF8("Abrir sesión")
        || diagnostics.getButtonText() != juce::String::fromUTF8("Diagnóstico")
        || mode.getItemText(1) != juce::String::fromUTF8("Estéreo")
        || showHotLabel.getText() != juce::String::fromUTF8("HOT PLUGINS  /  ACCESO RÁPIDO")
        || settingsSafetyLabel.getText() != juce::String::fromUTF8("SEGURIDAD Y DIAGNÓSTICO")) return 33;
    setOverview(true);
    if (!macroButtons[15].isVisible() || !groupButtons[3].isVisible()
        || macroButtons[15].getX() <= overview.getRight()
        || groupButtons[3].getX() <= overview.getRight()
        || !groupButtons[0].getButtonText().startsWith("MUTE 1")) return 60;
    setPage(Page::show);
    if (!showMacroButtons[15].isVisible() || !hotButtons[11].isVisible()
        || macroButtons[0].isVisible() || groupButtons[0].isVisible()) return 50;
    setPage(Page::patch);
    if (!patchPanel.isVisible()) return 51;
    setPage(Page::settings);
    if (!diagnostics.isVisible() || !safeEditors.isVisible()) return 52;
    setOverview(true);
    engine.setGroupMembership(0, 0, true);
    engine.setGroupMuted(0, true);
    if (!engine.isEffectivelyMuted(0) || engine.isEffectivelyMuted(1)) return 44;
    engine.racks[0]->mute = true;
    engine.setGroupMuted(0, false);
    if (!engine.isEffectivelyMuted(0)) return 45; // manual mute survives group release
    engine.racks[0]->mute = false;
    engine.setGroupMuted(0, true);
    if (!engine.setMacroAction(0, 6) || engine.setMacroAction(0, 999)) return 46;
    engine.setMacroAction(15, 18);
    engine.playHead.bpm = 95.0;
    tempoInput.setText("95.0", juce::dontSendNotification);
    tempoLabel.setText("95.0 BPM", juce::dontSendNotification);
    const auto expectedNotes = juce::String::fromUTF8("Prueba de sesión");
    engine.sessionNotes = expectedNotes;
    sessionNotes.setText(expectedNotes, juce::dontSendNotification);
    // This runs on the message thread and exercises a real VST3 wrapper, not a mock.
    juce::VST3PluginFormat format;
    juce::OwnedArray<juce::PluginDescription> descriptions;
    format.findAllTypesForFile(descriptions, pluginFile.getFullPathName());
    if (descriptions.isEmpty()) return 21;
    juce::StringArray workerArgs;
    const auto request = juce::File::createTempFile(".test.xml");
    const auto result = request.getSiblingFile(request.getFileName() + ".result");
    juce::XmlElement xml("GSUITE_SCAN"); xml.setAttribute("path", pluginFile.getFullPathName()); xml.writeTo(request);
    workerArgs.add(juce::File::getSpecialLocation(juce::File::currentExecutableFile).getFullPathName());
    workerArgs.add("--gsuite-scan"); workerArgs.add(request.getFullPathName()); workerArgs.add(result.getFullPathName());
    juce::ChildProcess worker;
    if (!worker.start(workerArgs, 0) || !worker.waitForProcessToFinish(20000) || worker.getExitCode() != 0) return 22;
    auto scanned = juce::XmlDocument::parse(result);
    request.deleteFile(); result.deleteFile();
    if (!scanned || scanned->getNumChildElements() < 1) return 23;
    juce::StringArray candidatePaths;
    candidatePaths.add(pluginFile.getFullPathName());
    WaveShellScan shellScan(candidatePaths);
    shellScan.startThread();
    if (!shellScan.waitForThreadToExit(20000) || shellScan.descriptions.empty()) return 32;
    if (engine.loadPlugin(0, 0, *descriptions[0]).isNotEmpty()) return 24;
    auto* p = engine.racks[0]->slots[0].plugin.get();
    // Supply actual transport data to time-dependent plugins even with no device attached.
    if (!p->getPlayHead() || !p->getPlayHead()->getPosition()) return 25;
    for (bool generic : { false, true })
        for (int repeat = 0; repeat < 12; ++repeat)
        {
            PluginWindow window(*p, generic);
            if (window.getContentComponent() == nullptr) return 26;
            window.setVisible(false); window.setVisible(true);
        }
    // Process a block through the instantiated VST3, then save and restore the session.
    juce::AudioBuffer<float> buffer(1, 256); buffer.clear(); buffer.setSample(0, 0, 0.8f);
    juce::MidiBuffer midi;
    p->processBlock(buffer, midi);
    if (std::abs(buffer.getSample(0, 0) - 0.4f) > 0.001f) return 27;
    const auto sessionFile = juce::File::createTempFile(".gsrack");
    if (engine.saveSession(sessionFile).isNotEmpty()) return 28;
    if (engine.loadSession(sessionFile).isNotEmpty()) return 29;
    sessionFile.deleteFile();
    if (!engine.isGroupMember(0, 0) || !engine.isGroupMuted(0)
        || !engine.isEffectivelyMuted(0) || engine.isEffectivelyMuted(1)
        || engine.getMacroAction(0) != 6) return 47;
    gsuite::log("UI TEST session: key16=" + juce::String(engine.getMacroAction(15))
        + " BPM=" + juce::String(engine.playHead.bpm.load(), 2)
        + " notes=" + engine.sessionNotes);
    if (engine.getMacroAction(15) != 18) return 53;
    if (std::abs(engine.playHead.bpm.load() - 95.0) > 0.01) return 58;
    if (engine.sessionNotes != expectedNotes)
    {
        gsuite::log("UI TEST notes mismatch: expected=" + juce::String(expectedNotes.length())
            + " actual=" + juce::String(engine.sessionNotes.length())
            + " expectedUTF8=" + juce::String::toHexString(expectedNotes.toRawUTF8(), expectedNotes.getNumBytesAsUTF8())
            + " actualUTF8=" + juce::String::toHexString(engine.sessionNotes.toRawUTF8(), engine.sessionNotes.getNumBytesAsUTF8()));
        return 59;
    }
    runMacro(0);
    if (engine.isGroupMuted(0) || engine.isEffectivelyMuted(0)) return 48;
    selected = 0; refresh(); setOverview(true);
    bank = 1; updateOverviewGains();
    overviewGains[0].setValue(-6.0, juce::sendNotificationSync);
    if (std::abs(engine.racks[16]->gain.load() - juce::Decibels::decibelsToGain(-6.0f)) > 0.001f
        || std::abs(engine.racks[0]->gain.load() - 1.0f) > 0.001f) return 31;
    bank = 0; updateOverviewGains();
    // Follow-select must preserve Overview, change banks, and restore the last plugin.
    const auto previousNetwork = networkRemote.getSettings();
    MixingStationRemote::Settings networkTest;
    networkTest.enabled = true; networkTest.address = "http://127.0.0.1:9";
    networkTest.racks[0] = 16; networkTest.racks[1] = -1;
    if (networkRemote.configure(networkTest).isNotEmpty()) return 34;
    if (engine.loadPlugin(16, 0, *descriptions[0]).isNotEmpty()
        || engine.loadPlugin(16, 2, *descriptions[0]).isNotEmpty()) return 35;
   #if JUCE_MAC
    safeEditors.setToggleState(false, juce::dontSendNotification);
   #endif
    selected = 16; openDock(2); selected = 0;
    followNetworkChannel(0);
    if (selected != 16 || bank != 1 || !overviewMode) return 36;
    if (!dockOpen || dockSlot != 2 || dockViewport.getViewedComponent() == nullptr) return 36;
   #if JUCE_MAC
    auto* embedded = dockViewport.getViewedComponent();
    if (!editors.empty() || embedded->getPeer() != getPeer()) return 39;
    const auto savedSize = getLocalBounds();
    if (embedded->getWidth() < 1000 || embedded->getHeight() < 700) return 43;
    setSize(1120, 820);
    if (!dockViewport.getLocalBounds().contains(embedded->getBoundsInParent())) return 40;
    setSize(1600, 980);
    if (!dockViewport.getLocalBounds().contains(embedded->getBoundsInParent())) return 41;
    dockClose.onClick();
    if (dockOpen || !overviewMode || dockViewport.getViewedComponent() != nullptr) return 42;
    setSize(savedSize.getWidth(), savedSize.getHeight());
   #endif
    followNetworkChannel(1); // explicitly unassigned
    if (selected != 16) return 37;
    engine.setActiveRackCount(8);
    selected = 0; followNetworkChannel(0); // mapped rack is currently inactive
    if (selected != 0) return 38;
    engine.setActiveRackCount(32);
    closeEditors(); dockOpen = false;
    networkRemote.configure(previousNetwork);
    selected = 0; bank = 0; refresh(); setOverview(true); resized();
    auto capture = [this](const juce::File& file)
    {
        auto image = createComponentSnapshot(getLocalBounds());
        juce::FileOutputStream output(file);
        return output.openedOk() && juce::PNGImageFormat().writeImageToStream(image, output);
    };
    if (!capture(screenshot)) return 30;
    setPage(Page::show);
    if (!capture(screenshot.getSiblingFile("G-RACK-Show.png"))) return 54;
    setPage(Page::patch);
    if (!capture(screenshot.getSiblingFile("G-RACK-Patch.png"))) return 55;
    setPage(Page::settings);
    if (!capture(screenshot.getSiblingFile("G-RACK-Ajustes.png"))) return 56;
    setPage(Page::sessions);
    if (!capture(screenshot.getSiblingFile("G-RACK-Sesiones.png"))) return 57;
    setOverview(true);
    gsuite::log("UI TEST passed: scan/load/native+generic editors/process/session/network follow-select/last plugin/banks/snapshot");
    return 0;
}

void MainComponent::startWavesScan(const juce::StringArray& paths)
{
    if (wavesScan) return;
    PluginSearchPanel* search = nullptr;
    if (auto* dialog = dynamic_cast<juce::DialogWindow*>(pluginPanel.getComponent()))
        search = dynamic_cast<PluginSearchPanel*>(dialog->getContentComponent());
    if (search != nullptr && search->list->isScanning())
    {
        message("Espera a que termine el escaneo VST3.");
        return;
    }
    engine.disarm();
    wavesScan = std::make_unique<WaveShellScan>(paths);
    if (search != nullptr)
    {
        search->waves.setButtonText("Buscando...");
        search->waves.setEnabled(false);
        search->list->setEnabled(false);
    }
    live.setEnabled(false); plugins.setEnabled(false);
    wavesScan->startThread();
}

void MainComponent::wavesMenu(juce::Component& anchor)
{
    juce::PopupMenu menu;
    menu.addItem(1, "Buscar todos los WaveShell instalados", !wavesScan);
    menu.addItem(2, "Seleccionar un WaveShell VST3...", !wavesScan);
    menu.addItem(3, "Instrucciones Waves / CLA");
    juce::Component::SafePointer<MainComponent> safe(this);
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&anchor), [safe](int choice)
    {
        if (!safe) return;
        if (choice == 1) safe->startWavesScan();
        if (choice == 3) safe->explainWaves();
        if (choice == 2)
        {
            const auto root =
               #if JUCE_MAC
                juce::File("/Library/Audio/Plug-Ins/VST3");
               #else
                juce::File::getSpecialLocation(juce::File::globalApplicationsDirectory).getChildFile("Common Files/VST3");
               #endif
            safe->chooser = std::make_unique<juce::FileChooser>("Selecciona un WaveShell VST3", root, "*.vst3");
            safe->chooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles
                | juce::FileBrowserComponent::canSelectDirectories, [safe](const juce::FileChooser& fc)
            {
                if (!safe || fc.getResult() == juce::File()) return;
                const auto file = fc.getResult();
                if (!file.hasFileExtension(".vst3") || !file.getFileName().startsWithIgnoreCase("WaveShell"))
                { safe->message(juce::String::fromUTF8("Selecciona el archivo o paquete WaveShell con extensión .vst3.")); return; }
                juce::StringArray paths; paths.add(file.getFullPathName()); safe->startWavesScan(paths);
            });
        }
    });
}
