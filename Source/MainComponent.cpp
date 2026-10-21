#include "MainComponent.h"

namespace
{
const juce::Colour background(0xff16191e), panel(0xff252a31), accent(0xff68b8e8),
    secondary(0xffb0b7c1), danger(0xffee6868);
juce::String db(float level)
{
    return level <= 0.00001f ? "-inf" : juce::String(juce::Decibels::gainToDecibels(level), 1);
}
}

MainComponent::PluginWindow::PluginWindow(juce::AudioPluginInstance& plugin, bool generic)
    : DocumentWindow(plugin.getName() + (generic ? " / PARAMETROS" : " / VST3"), panel, DocumentWindow::closeButton),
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
    b.setColour(juce::TextButton::buttonColourId, juce::Colour(0xff353b44));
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
                     &overviewTab, &rackTab, &bankA, &bankB, &diagnostics, &wavesHelp }) makeButton(*b);
    addAndMakeVisible(overview); addAndMakeVisible(safeEditors);
    open.setButtonText(juce::String::fromUTF8("Abrir sesi\xc3\xb3n"));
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
            if (refreshing || !overviewMode) return;
            engine.racks[(size_t) (bank * 16 + col)]->gain =
                juce::Decibels::decibelsToGain((float) overviewGains[(size_t) col].getValue());
            overview.repaint();
        };
    }
    for (auto& row : rows)
    {
        row.up.setButtonText("Subir");
        row.down.setButtonText("Bajar");
        row.up.setTooltip("Mover este plugin una posición arriba en la cadena");
        row.down.setTooltip("Mover este plugin una posición abajo en la cadena");
        row.parameters.setTooltip("Abrir controles genéricos del plugin");
        row.edit.setTooltip("Abrir la interfaz gráfica del fabricante si Editor seguro está desactivado");
    }
    safeEditors.setToggleState(true, juce::dontSendNotification);
    safeEditors.setTooltip("Evita la ventana del fabricante. PARAM siempre abre los controles genericos.");
    overviewTab.onClick = [this] { setOverview(true); };
    rackTab.onClick = [this] { setOverview(false); };
    bankA.onClick = [this] { bank = 0; updateOverviewGains(); overview.repaint(); };
    bankB.onClick = [this] { bank = 1; updateOverviewGains(); overview.repaint(); };
    diagnostics.onClick = [] { gsuite::diagnosticsFolder().startAsProcess(); };
    wavesHelp.onClick = [this] { wavesMenu(); };
    stop.setColour(juce::TextButton::buttonColourId, juce::Colour(0xff843a47));
    live.setColour(juce::TextButton::buttonColourId, juce::Colour(0xff205d51));
    for (auto* label : { &title, &subtitle, &rackTitle, &routingTitle, &inputLabel,
                        &outputLabel, &gainLabel, &status, &meter, &latencyLabel })
        addAndMakeVisible(*label);
    title.setText("GSUITE RACK", juce::dontSendNotification);
    title.setFont(juce::Font(juce::FontOptions(22.0f, juce::Font::bold)));
    title.setColour(juce::Label::textColourId, juce::Colours::white);
    #if JUCE_WINDOWS
    subtitle.setText("VST3 LIVE HOST  /  WINDOWS x64  /  ALPHA 0.4", juce::dontSendNotification);
   #else
    subtitle.setText("VST3 LIVE HOST  /  MAC EDITION  /  ALPHA 0.4", juce::dontSendNotification);
   #endif
    subtitle.setFont(juce::Font(juce::FontOptions(12.0f)));
    rackTitle.setText("32 RACKS", juce::dontSendNotification);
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
    addAndMakeVisible(mode); mode.addItem("Mono", 1); mode.addItem("Estereo", 2);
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
        notice = "La ultima ventana VST3 no se cerro normalmente. Editor seguro activado.";
    message(engine.initialise());
    updatePorts(); rackList.selectRow(0); refresh(); setOverview(true); startTimerHz(12);
}

MainComponent::~MainComponent()
{
    stopTimer(); engine.disarm(); wavesScan.reset();
    if (devicePanel) delete devicePanel.getComponent();
    if (pluginPanel) delete pluginPanel.getComponent();
    closeEditors(); setLookAndFeel(nullptr);
}

void MainComponent::message(const juce::String& text)
{
    notice = text;
    if (text.isNotEmpty())
        juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon, "GSUITE RACK", text);
}

void MainComponent::paint(juce::Graphics& g)
{
    g.fillAll(background);
    g.setColour(panel); g.fillRect(0, 0, getWidth(), 57);
    g.setColour(juce::Colour(0xff30363f)); g.fillRect(0, 58, getWidth(), 42);
    g.setColour(accent); g.fillRect(0, 0, getWidth(), 2);
    if (!overviewMode)
    {
        g.setColour(panel);
        g.fillRect(199, 111, getWidth() - 211, getHeight() - 188);
        g.setColour(juce::Colour(0xff1c2026));
        g.fillRect(getWidth() - 304, 115, 288, getHeight() - 195);
    }
}

void MainComponent::setOverview(bool enabled)
{
    overviewMode = enabled; overview.setVisible(enabled);
    for (auto& knob : overviewGains) knob.setVisible(enabled);
    if (enabled) updateOverviewGains();
    for (juce::Component* child : std::initializer_list<juce::Component*> { static_cast<juce::Component*>(&rackList), &rackName, &mode,
        &rackBypass, &mute, &gain, &rackTitle, &routingTitle, &inputLabel, &outputLabel, &gainLabel,
        &meter, &latencyLabel, &clearClip })
        child->setVisible(!enabled);
    for (auto& input : inputs) input.setVisible(!enabled);
    for (auto& output : outputs) output.setVisible(!enabled);
    for (auto& row : rows)
        for (juce::Component* child : std::initializer_list<juce::Component*> { static_cast<juce::Component*>(&row.choose), &row.edit,
            &row.remove, &row.up, &row.down, &row.bypass, &row.parameters })
            child->setVisible(!enabled);
    overviewTab.setColour(juce::TextButton::buttonColourId, enabled ? juce::Colour(0xff386486) : panel);
    rackTab.setColour(juce::TextButton::buttonColourId, !enabled ? juce::Colour(0xff386486) : panel);
    bankA.setVisible(enabled); bankB.setVisible(enabled);
    resized(); repaint();
}

void MainComponent::resized()
{
    const int right = getWidth() - 16, bottom = getHeight() - 61;
    title.setBounds(16, 9, 220, 29); subtitle.setBounds(17, 34, 420, 17);
    audio.setBounds(right - 548, 13, 108, 30); plugins.setBounds(right - 432, 13, 135, 30);
    wavesHelp.setBounds(right - 289, 13, 100, 30);
    open.setBounds(right - 181, 13, 90, 30); save.setBounds(right - 83, 13, 83, 30);
    overviewTab.setBounds(16, 65, 130, 28); rackTab.setBounds(152, 65, 96, 28);
    bankA.setBounds(270, 65, 145, 28); bankB.setBounds(421, 65, 145, 28);
    safeEditors.setBounds(right - 290, 65, 165, 28); diagnostics.setBounds(right - 118, 65, 118, 28);
    overview.setBounds(12, 111, getWidth() - 24, getHeight() - 190);
    const float stripWidth = (float) overview.getWidth() / 16.0f;
    for (int col = 0; col < 16; ++col)
    {
        const int width = juce::jmin(44, juce::roundToInt(stripWidth) - 10);
        overviewGains[(size_t) col].setBounds(overview.getX() + juce::roundToInt((col + 0.5f) * stripWidth) - width / 2,
            overview.getY() + overview.getHeight() - 136, width, 43);
    }
    rackTitle.setBounds(16, 110, 175, 24);
    rackList.setBounds(12, 140, 177, getHeight() - 217);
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
    status.setBounds(16, bottom, getWidth() - 415, 49);
    live.setBounds(right - 370, bottom + 6, 175, 39);
    stop.setBounds(right - 185, bottom + 6, 185, 39);
}

void MainComponent::updateOverviewGains()
{
    bankA.setColour(juce::TextButton::buttonColourId, bank == 0 ? juce::Colour(0xff386486) : panel);
    bankB.setColour(juce::TextButton::buttonColourId, bank == 1 ? juce::Colour(0xff386486) : panel);
    const bool previous = refreshing;
    refreshing = true;
    for (int col = 0; col < 16; ++col)
    {
        const auto& r = *engine.racks[(size_t) (bank * 16 + col)];
        overviewGains[(size_t) col].setValue(juce::Decibels::gainToDecibels(r.gain.load(), -60.0f),
            juce::dontSendNotification);
        overviewGains[(size_t) col].setTooltip("Volumen de canal " + juce::String(bank * 16 + col + 1));
    }
    refreshing = previous;
}

void MainComponent::Overview::paint(juce::Graphics& g)
{
    g.fillAll(juce::Colour(0xff101317));
    const float cw = (float) getWidth() / 16.0f;
    const int height = getHeight();
    const float slotHeight = juce::jlimit(28.0f, 48.0f, (height - 230.0f) / 8.0f);
    for (int col = 0; col < 16; ++col)
    {
        const int index = owner.bank * 16 + col;
        const auto& r = *owner.engine.racks[(size_t) index];
        const float x = col * cw;
        const auto strip = juce::Rectangle<float>(x + 2, 2, cw - 4, (float) height - 4);
        g.setColour(juce::Colour(index == owner.selected ? 0xff303c49 : 0xff262b32));
        g.fillRect(strip);
        g.setColour(index == owner.selected ? accent : juce::Colour(0xff788591));
        g.fillRect(x + 2.0f, 2.0f, cw - 4.0f, 4.0f);
        g.setFont(juce::Font(juce::FontOptions(15.0f, juce::Font::bold)));
        g.drawText(juce::String(index + 1).paddedLeft('0', 2), (int) x + 5, 10, (int) cw - 10, 23, juce::Justification::centred);
        g.setColour(juce::Colours::white); g.setFont(12.0f);
        g.drawText(r.name, (int) x + 4, 37, (int) cw - 8, 23, juce::Justification::centred, true);
        g.setColour(secondary); g.setFont(10.0f);
        auto route = [](int p) { return p < 0 ? juce::String("--") : juce::String(p + 1); };
        g.drawText("IN " + route(r.input[0]) + (r.channels == 2 ? "/" + route(r.input[1]) : ""),
            (int) x + 4, 65, (int) cw - 8, 19, juce::Justification::centred);
        for (int slot = 0; slot < RackEngine::slotCount; ++slot)
        {
            const auto& s = r.slots[(size_t) slot];
            const int sy = 96 + juce::roundToInt(slot * slotHeight);
            g.setColour(juce::Colour(s.plugin ? (s.bypass.load() ? 0xff514739 : 0xff249bc6) : 0xff1a1e24));
            g.fillRect(x + 6, (float) sy, cw - 12, slotHeight - 5);
            g.setColour(s.plugin ? juce::Colour(0xff071c26) : juce::Colour(0xff66717f));
            g.setFont(11.0f);
            g.drawFittedText(s.plugin ? s.description.name : "+", (int) x + 7, sy + 3,
                (int) cw - 14, (int) slotHeight - 10, juce::Justification::centred, 2);
        }
        const int meterY = 106 + juce::roundToInt(8 * slotHeight);
        const int meterH = juce::jmax(28, height - meterY - 148);
        auto meterBar = [&](int dx, float peak)
        {
            const float value = juce::jlimit(0.0f, 1.0f,
                (juce::Decibels::gainToDecibels(peak, -60.0f) + 60.0f) / 60.0f);
            g.setColour(juce::Colour(0xff111519));
            g.fillRect((int) x + dx, meterY, 9, meterH);
            g.setColour(peak >= 1 ? danger : juce::Colour(0xff75cc83));
            const int fill = juce::roundToInt(value * meterH);
            g.fillRect((int) x + dx, meterY + meterH - fill, 9, fill);
        };
        meterBar(juce::roundToInt(cw * 0.33f), r.inputPeak.load());
        meterBar(juce::roundToInt(cw * 0.62f), r.outputPeak.load());
        g.setColour(secondary); g.setFont(10.0f);
        g.drawText("VOLUMEN", (int) x + 3, height - 147, (int) cw - 6, 13, juce::Justification::centred);
        g.drawText("OUT " + route(r.output[0]) + (r.channels == 2 ? "/" + route(r.output[1]) : ""),
            (int) x + 4, height - 72, (int) cw - 8, 19, juce::Justification::centred);
        g.drawText(juce::String(juce::Decibels::gainToDecibels(r.gain.load(), -60.0f), 1) + " dB",
            (int) x + 3, height - 51, (int) cw - 6, 18, juce::Justification::centred);
        g.setColour(r.mute.load() ? danger : juce::Colour(0xff255f41));
        g.fillRect(x + 7.0f, (float) height - 29.0f, cw - 14.0f, 22.0f);
        g.setColour(juce::Colours::white);
        g.drawText(r.mute.load() ? "MUTE" : "ON", (int) x + 7, height - 29, (int) cw - 14, 22, juce::Justification::centred);
    }
}

void MainComponent::Overview::mouseDown(const juce::MouseEvent& e)
{
    const int col = juce::jlimit(0, 15, e.x * 16 / juce::jmax(1, getWidth()));
    owner.selected = owner.bank * 16 + col;
    owner.rackList.selectRow(owner.selected);
    owner.refresh();
    if (e.y >= getHeight() - 30)
    {
        auto& r = *owner.engine.racks[(size_t) owner.selected];
        r.mute = !r.mute.load(); repaint(); return;
    }
    owner.setOverview(false);
    if (e.y >= 96)
    {
        const float sh = juce::jlimit(28.0f, 48.0f, (getHeight() - 230.0f) / 8.0f);
        const int slot = (int) ((e.y - 96) / sh);
        if (slot >= 0 && slot < RackEngine::slotCount)
        {
            if (owner.engine.racks[(size_t) owner.selected]->slots[(size_t) slot].plugin)
                owner.openEditor(slot);
            else owner.choosePlugin(slot);
        }
    }
}

void MainComponent::paintListBoxItem(int row, juce::Graphics& g, int width, int height, bool isSelected)
{
    if (isSelected) { g.setColour(juce::Colour(0xff253e45)); g.fillRoundedRectangle(2, 1, (float) width - 4, (float) height - 2, 6); }
    g.setColour(isSelected ? accent : secondary); g.setFont(14.0f);
    g.drawText(juce::String(row + 1).paddedLeft('0', 2) + "  " + engine.racks[(size_t) row]->name,
               12, 0, width - 18, height, juce::Justification::centredLeft, true);
}

void MainComponent::selectedRowsChanged(int row)
{
    if (row >= 0 && row < RackEngine::rackCount) { selected = row; refresh(); }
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
    if (overviewMode) updateOverviewGains();
}

void MainComponent::timerCallback()
{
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
        wavesScan.reset(); wavesHelp.setButtonText("Waves / CLA"); refresh();
        juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::InfoIcon, "Resultado Waves / WaveShell", report);
    }
    overview.repaint();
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
        + " ms. Sin compensación entre racks.", juce::dontSendNotification);
    const auto detail = d ? d->getName() + " | " + juce::String(sr / 1000.0, 1) + " kHz / "
        + juce::String(engine.blockSize.load()) + " samples" : "Selecciona una consola en Dispositivo";
    status.setColour(juce::Label::textColourId, engine.outputClipped.load() ? danger : secondary);
    status.setText(juce::String(active ? "LIVE   " : "SILENCIADO   ") + detail
        + "\nCarga callback " + juce::String(engine.cpu.load() * 100.0, 1) + "% | Bloques omitidos "
        + juce::String((int) engine.droppedBlocks.load()) + " | SUMA " + db(engine.outputPeak.load())
        + " dBFS" + (engine.outputClipped.load() ? " CLIP" : ""), juce::dontSendNotification);
    // Configuration operations are deliberately unavailable while a scanner/device panel is open.
    live.setEnabled(pluginPanel == nullptr && devicePanel == nullptr && wavesScan == nullptr);
    plugins.setEnabled(wavesScan == nullptr); wavesHelp.setEnabled(wavesScan == nullptr);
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
            else safe->message("Autoriza el acceso al micrófono en Ajustes del Sistema > Privacidad y seguridad para recibir audio de la consola.");
        });
        return;
    }
    if (devicePanel) { devicePanel->toFront(true); return; }
    auto* selector = new juce::AudioDeviceSelectorComponent(engine.deviceManager, 0, 64, 0, 64,
                                                           false, false, true, false);
    selector->setSize(620, 540);
    juce::DialogWindow::LaunchOptions options;
    #if JUCE_WINDOWS
    options.dialogTitle = "Audio / ASIO o WASAPI - activa los puertos que utilizarás";
   #else
    options.dialogTitle = "Audio / Core Audio - activa los puertos que utilizarás";
   #endif
    options.dialogBackgroundColour = panel; options.useNativeTitleBar = true;
    options.resizable = false; options.content.setOwned(selector);
    devicePanel = options.launchAsync();
}

void MainComponent::showPlugins()
{
    engine.disarm();
    if (wavesScan) { message("Espera a que termine la busqueda de Waves."); return; }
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
    options.resizable = true; options.content.setOwned(list);
    pluginPanel = options.launchAsync();
}

void MainComponent::choosePlugin(int slot)
{
    const auto list = engine.knownPlugins.getTypes();
    if (list.isEmpty()) { showPlugins(); return; }
    juce::PopupMenu menu;
    for (int i = 0; i < list.size(); ++i)
        menu.addItem(i + 1, list[i].manufacturerName + " / " + list[i].name);
    juce::Component::SafePointer<MainComponent> safe(this);
    const int rack = selected;
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(rows[(size_t) slot].choose),
        [safe, list, rack, slot](int choice)
        {
            if (!safe || choice <= 0 || choice > list.size()) return;
            safe->closeEditors(); safe->message(safe->engine.loadPlugin(rack, slot, list[choice - 1]));
            safe->refresh();
        });
}

void MainComponent::openEditor(int slot, bool forceGeneric)
{
    jassert(juce::MessageManager::getInstance()->isThisTheMessageThread());
    auto* p = engine.racks[(size_t) selected]->slots[(size_t) slot].plugin.get();
    if (!p) return;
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
        "Busca los archivos WaveShell...VST3...x64.vst3 en:\n"
        "C:\\Program Files\\Common Files\\VST3\n\n"
        "La carpeta C:\\Program Files (x86)\\Waves\\Plug-Ins V15 contiene los componentes internos. "
        "No se cargan directamente como VST3. Si WaveShell pide localizar los plugins, indica esa carpeta.\n\n"
        "En Escanear VST3 > Opciones, vuelve a buscar VST3 y reintenta los archivos excluidos si una busqueda anterior fallo. "
        "Elige la variante Mono o Stereo que coincida con el rack. Comprueba la activacion en Waves Central.\n\n"
        "Editor seguro abre los parametros sin la interfaz del fabricante. Desactivalo para probar la ventana original. "
        "Diagnostico abre la carpeta del registro diagnostico.log.");
}

void MainComponent::session(bool saving)
{
    engine.disarm(); closeEditors();
    chooser = std::make_unique<juce::FileChooser>(saving ? "Guardar sesión GSUITE" : "Abrir sesión GSUITE",
        juce::File::getSpecialLocation(juce::File::userDocumentsDirectory).getChildFile("Mi sesión.gsrack"), "*.gsrack;*.gasrack");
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
        safe->message(result); safe->refresh();
    });
}

int MainComponent::runUiTest(const juce::File& pluginFile, const juce::File& screenshot)
{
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
    selected = 0; refresh(); setOverview(true);
    bank = 1; updateOverviewGains();
    overviewGains[0].setValue(-6.0, juce::sendNotificationSync);
    if (std::abs(engine.racks[16]->gain.load() - juce::Decibels::decibelsToGain(-6.0f)) > 0.001f
        || std::abs(engine.racks[0]->gain.load() - 1.0f) > 0.001f) return 31;
    bank = 0; updateOverviewGains();
    auto snapshot = createComponentSnapshot(getLocalBounds());
    juce::FileOutputStream output(screenshot);
    if (!output.openedOk() || !juce::PNGImageFormat().writeImageToStream(snapshot, output)) return 30;
    gsuite::log("UI TEST passed: scan/load/native+generic editors 24 cycles/process/session/snapshot");
    return 0;
}

void MainComponent::startWavesScan(const juce::StringArray& paths)
{
    if (wavesScan) return;
    if (pluginPanel) { message("Cierra primero la ventana Escanear VST3."); return; }
    engine.disarm();
    wavesScan = std::make_unique<WaveShellScan>(paths);
    wavesHelp.setButtonText("Buscando...");
    live.setEnabled(false); plugins.setEnabled(false); wavesHelp.setEnabled(false);
    wavesScan->startThread();
}

void MainComponent::wavesMenu()
{
    juce::PopupMenu menu;
    menu.addItem(1, "Buscar todos los WaveShell instalados");
    menu.addItem(2, "Seleccionar un WaveShell VST3...");
    menu.addItem(3, "Instrucciones Waves / CLA");
    juce::Component::SafePointer<MainComponent> safe(this);
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(wavesHelp), [safe](int choice)
    {
        if (!safe) return;
        if (choice == 1) safe->startWavesScan();
        if (choice == 3) safe->explainWaves();
        if (choice == 2)
        {
            safe->chooser = std::make_unique<juce::FileChooser>("Selecciona WaveShell...VST3...x64.vst3",
                juce::File::getSpecialLocation(juce::File::globalApplicationsDirectory).getChildFile("Common Files/VST3"), "*.vst3");
            safe->chooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles
                | juce::FileBrowserComponent::canSelectDirectories, [safe](const juce::FileChooser& fc)
            {
                if (!safe || fc.getResult() == juce::File()) return;
                const auto file = fc.getResult();
                if (!file.hasFileExtension(".vst3") || !file.getFileName().startsWithIgnoreCase("WaveShell"))
                { safe->message("Selecciona el archivo WaveShell...VST3...x64.vst3, no la carpeta Plug-Ins V15 ni un .bundle."); return; }
                juce::StringArray paths; paths.add(file.getFullPathName()); safe->startWavesScan(paths);
            });
        }
    });
}
