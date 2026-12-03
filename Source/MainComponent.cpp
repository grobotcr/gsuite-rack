#include "MainComponent.h"

using ui::t;

namespace
{
juce::String route(int port) { return port < 0 ? juce::String("--") : juce::String(port + 1); }

struct RightLayout
{
    juce::Rectangle<int> title, inputLabel, outputLabel, buttons, knob, gainLabel, gainPill, vu, latency, clip;
    std::array<juce::Rectangle<int>, 2> in, out;
};

RightLayout rightLayout(juce::Rectangle<int> panel, int channels)
{
    RightLayout l;
    auto r = panel.reduced(14);
    l.title = r.removeFromTop(18); r.removeFromTop(10);
    l.inputLabel = r.removeFromTop(18); r.removeFromTop(4);
    for (int c = 0; c < 2; ++c) { l.in[(size_t) c] = r.removeFromTop(c < channels ? 28 : 0); if (c < channels) r.removeFromTop(4); }
    r.removeFromTop(8);
    l.outputLabel = r.removeFromTop(18); r.removeFromTop(4);
    for (int c = 0; c < 2; ++c) { l.out[(size_t) c] = r.removeFromTop(c < channels ? 28 : 0); if (c < channels) r.removeFromTop(4); }
    r.removeFromTop(12);
    l.buttons = r.removeFromTop(30); r.removeFromTop(14);
    auto gainRow = r.removeFromTop(70);
    l.knob = gainRow.removeFromLeft(70);
    gainRow.removeFromLeft(10);
    l.gainLabel = gainRow.removeFromTop(35).withTrimmedTop(10);
    l.gainPill = gainRow.removeFromTop(24).withWidth(96);
    r.removeFromTop(14);
    l.vu = r.removeFromTop(150);
    l.clip = r.removeFromBottom(28).withWidth(110);
    r.removeFromBottom(8);
    l.latency = r.removeFromBottom(54);
    return l;
}
}

//==============================================================================
MainComponent::PluginWindow::PluginWindow(juce::AudioPluginInstance& plugin, bool generic)
    : DocumentWindow(plugin.getName() + (generic ? t(" · Controles genéricos") : juce::String(" · VST3")),
                     ui::panel, DocumentWindow::closeButton),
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

//==============================================================================
void MainComponent::EditorHost::setEditor(std::unique_ptr<juce::AudioProcessorEditor> e, bool isGeneric)
{
    clear();
    editor = std::move(e);
    generic = isGeneric;
    if (editor == nullptr) return;
    addAndMakeVisible(*editor);
    editor->addComponentListener(this);
    layout();
    repaint();
}

void MainComponent::EditorHost::clear()
{
    if (editor == nullptr) return;
    editor->removeComponentListener(this);
    removeChildComponent(editor.get());
    editor.reset();
    repaint();
}

bool MainComponent::EditorHost::fits() const
{
    return editor != nullptr && editor->getWidth() <= getWidth() && editor->getHeight() <= getHeight();
}

void MainComponent::EditorHost::layout()
{
    if (editor == nullptr || getWidth() <= 0) return;
    auto b = getLocalBounds();
    if (generic)
    {
        editor->setBounds(b.withSizeKeepingCentre(juce::jmin(b.getWidth() - 24, 620), b.getHeight() - 24));
        return;
    }
    editor->setTopLeftPosition(juce::jmax(0, (b.getWidth() - editor->getWidth()) / 2),
                               juce::jmax(0, (b.getHeight() - editor->getHeight()) / 2));
}

void MainComponent::EditorHost::paint(juce::Graphics& g)
{
    g.fillAll(juce::Colour(0xff1a1a1a));
    g.setColour(juce::Colour(0xff2a2a2a));
    for (int y = 8; y < getHeight(); y += 16)
        for (int x = 8; x < getWidth(); x += 16)
            g.fillRect((float) x, (float) y, 1.5f, 1.5f);
    if (editor == nullptr && emptyText.isNotEmpty())
    {
        g.setColour(ui::dim);
        g.setFont(ui::font(17.0f));
        g.drawFittedText(emptyText, getLocalBounds().withSizeKeepingCentre(460, 90).translated(0, -40),
                         juce::Justification::centred, 3);
    }
}

//==============================================================================
void MainComponent::SlotCell::paintButton(juce::Graphics& g, bool highlighted, bool)
{
    auto r = getLocalBounds().toFloat().reduced(2.0f);
    if (loaded)
    {
        auto c = bypassed ? juce::Colour(0xff4a4a4a) : colour;
        if (highlighted) c = c.brighter(0.08f);
        g.setColour(c);
        g.fillRoundedRectangle(r, 2.0f);
        g.setColour(juce::Colours::black.withAlpha(0.12f));
        g.fillRect(r.withLeft(r.getRight() - r.getWidth() * 0.18f));
        ui::drawPlayBox(g, { r.getX() + 7, r.getY() + 7, 14, 14 }, !bypassed);
        const auto ink = bypassed ? ui::text : juce::Colour(0xff111111);
        g.setColour(ink);
        g.setFont(ui::font(16.0f, true));
        g.drawText(name, r.withTrimmedLeft(28).withTrimmedRight(8).withHeight(28), juce::Justification::centredLeft, true);
        g.setColour(ink.withAlpha(0.7f));
        g.setFont(ui::font(13.0f));
        g.drawText(juce::String(slot + 1) + t(" · ") + (bypassed ? "bypass" : "activo"),
                   r.withTrimmedLeft(8).withTrimmedBottom(5).removeFromBottom(16), juce::Justification::centredLeft, true);
    }
    else
    {
        ui::dashedRect(g, r, highlighted ? juce::Colour(0xff6a6a6a) : juce::Colour(0xff4a4a4a));
        g.setColour(ui::dim);
        g.setFont(ui::font(14.0f));
        g.drawText(juce::String(slot + 1) + t(" · + Cargar"), r, juce::Justification::centred, true);
    }
    if (selected)
    {
        g.setColour(juce::Colours::white);
        g.drawRoundedRectangle(getLocalBounds().toFloat().reduced(0.5f), 3.0f, 2.0f);
    }
}

//==============================================================================
void MainComponent::PluginListModel::paintListBoxItem(int row, juce::Graphics& g, int w, int h, bool isSelected)
{
    const auto types = owner.engine.knownPlugins.getTypes();
    if (row < 0 || row >= types.size()) return;
    if (isSelected) g.fillAll(ui::button);
    g.setFont(ui::font(14.0f));
    g.setColour(isSelected ? ui::bright : ui::text);
    g.drawText(types[row].name, 12, 0, w - 80, h, juce::Justification::centredLeft, true);
    g.setColour(ui::faint);
    g.setFont(ui::font(12.0f));
    g.drawText(types[row].manufacturerName, w - 76, 0, 68, h, juce::Justification::centredRight, true);
}

void MainComponent::PluginListModel::listBoxItemDoubleClicked(int row, const juce::MouseEvent&)
{
    const auto types = owner.engine.knownPlugins.getTypes();
    if (row < 0 || row >= types.size()) return;
    const int slot = owner.firstFreeSlot();
    if (slot < 0) { owner.message(t("Este rack ya tiene los 8 espacios ocupados.")); return; }
    owner.loadIntoRack(types[row], slot);
}

//==============================================================================
MainComponent::ChainPanel::ChainPanel(MainComponent& o) : owner(o)
{
    for (int i = 0; i < RackEngine::slotCount; ++i)
    {
        auto& c = cards[(size_t) i];
        for (auto* b : { &c.power, &c.left, &c.right, &c.remove, &c.parameters, &c.open })
            addChildComponent(*b);
        for (auto* b : { &c.left, &c.right, &c.remove })
        {
            b->setColour(juce::TextButton::buttonColourId, ui::deviceHead.brighter(0.12f));
            b->setColour(juce::TextButton::textColourOffId, juce::Colour(0xffbdbdbd));
        }
        c.parameters.setColour(juce::TextButton::buttonColourId, juce::Colour(0xff45474a));
        c.open.setColour(juce::TextButton::buttonColourId, ui::accent);
        c.open.setColour(juce::TextButton::textColourOffId, juce::Colour(0xff111111));
        c.power.setTooltip("Bypass del efecto");
        c.left.setTooltip("Mover antes en la cadena");
        c.right.setTooltip(t("Mover después en la cadena"));
        c.remove.setTooltip("Quitar efecto");
        c.parameters.setTooltip(t("Abrir los controles genéricos en una ventana"));
        c.open.setTooltip("Abrir la interfaz del plugin en una ventana");
        c.power.onClick = [this, i]
        {
            auto& s = owner.engine.racks[(size_t) owner.selected]->slots[(size_t) i];
            s.bypass = !s.bypass.load(); owner.refresh();
        };
        c.left.onClick = [this, i] { owner.closeEditors(); owner.engine.movePlugin(owner.selected, i, i - 1); owner.refresh(); };
        c.right.onClick = [this, i] { owner.closeEditors(); owner.engine.movePlugin(owner.selected, i, i + 1); owner.refresh(); };
        c.remove.onClick = [this, i] { owner.closeEditors(); owner.engine.removePlugin(owner.selected, i); owner.refresh(); };
        c.parameters.onClick = [this, i] { owner.openEditor(i, true); };
        c.open.onClick = [this, i] { owner.openEditor(i); };
    }
}

void MainComponent::ChainPanel::update()
{
    visible.clear();
    const auto& r = *owner.engine.racks[(size_t) owner.selected];
    for (int i = 0; i < RackEngine::slotCount; ++i)
        if (r.slots[(size_t) i].plugin) visible.push_back(i);
    for (int i = 0; i < RackEngine::slotCount; ++i)
    {
        auto& c = cards[(size_t) i];
        const bool shown = std::find(visible.begin(), visible.end(), i) != visible.end();
        for (auto* b : { &c.power, &c.left, &c.right, &c.remove, &c.parameters, &c.open })
            b->setVisible(shown);
        c.power.setColour(juce::TextButton::buttonColourId,
            r.slots[(size_t) i].bypass.load() ? juce::Colour(0xff4a4a48) : ui::yellow);
        c.left.setEnabled(i > 0);
        c.right.setEnabled(i < RackEngine::slotCount - 1);
    }
    resized();
    repaint();
}

void MainComponent::ChainPanel::resized()
{
    auto area = getLocalBounds().withTrimmedTop(24).reduced(10, 8);
    vuArea = area.removeFromRight(180);
    area.removeFromRight(8);
    const int cardWidth = juce::jlimit(150, 212, (area.getWidth() - 150) / juce::jmax(1, (int) visible.size()) - 6);
    for (auto& c : cards) c.bounds = {};
    for (auto slot : visible)
    {
        auto& c = cards[(size_t) slot];
        c.bounds = area.removeFromLeft(cardWidth);
        area.removeFromLeft(6);
        auto head = c.bounds.withHeight(24).reduced(5, 4);
        c.power.setBounds(head.removeFromLeft(16).withSizeKeepingCentre(14, 14));
        c.remove.setBounds(head.removeFromRight(20));
        head.removeFromRight(2);
        c.right.setBounds(head.removeFromRight(20));
        head.removeFromRight(2);
        c.left.setBounds(head.removeFromRight(20));
        auto foot = c.bounds.reduced(10).removeFromBottom(24);
        c.parameters.setBounds(foot.removeFromLeft(foot.getWidth() / 2 - 2));
        foot.removeFromLeft(4);
        c.open.setBounds(foot);
    }
    addArea = visible.size() < (size_t) RackEngine::slotCount ? area.removeFromLeft(juce::jmin(150, area.getWidth())) : juce::Rectangle<int>();
}

void MainComponent::ChainPanel::paint(juce::Graphics& g)
{
    g.fillAll(juce::Colour(0xff1e1e1e));
    g.setColour(ui::buttonLine);
    g.fillRect(0, 0, getWidth(), 2);
    const auto& r = *owner.engine.racks[(size_t) owner.selected];
    auto head = getLocalBounds().removeFromTop(24).withTrimmedTop(2);
    g.setColour(juce::Colour(0xff262626));
    g.fillRect(head);
    g.setColour(ui::rackColour(owner.selected));
    g.fillRect(head.getX() + 10, head.getCentreY() - 5, 10, 10);
    g.setColour(ui::bright);
    g.setFont(ui::font(15.0f, true));
    const auto title = juce::String(owner.selected + 1).paddedLeft('0', 2) + t(" · ") + r.name;
    g.drawText(title, head.withTrimmedLeft(28), juce::Justification::centredLeft, true);
    g.setColour(ui::dim);
    g.setFont(ui::font(13.0f));
    g.drawText(t("Cadena de efectos · ") + (r.channels == 2 ? t("Estéreo") : juce::String("Mono"))
               + t(" · latencia ") + juce::String(owner.engine.latency(owner.selected)) + " smp",
               head.withTrimmedLeft(200), juce::Justification::centredLeft, true);

    for (auto slot : visible)
    {
        const auto& s = r.slots[(size_t) slot];
        const auto& c = cards[(size_t) slot];
        auto b = c.bounds.toFloat();
        g.setColour(ui::device);
        g.fillRoundedRectangle(b, 3.0f);
        g.setColour(juce::Colour(0xff151515));
        g.drawRoundedRectangle(b.reduced(0.5f), 3.0f, 1.0f);
        g.setColour(ui::deviceHead);
        g.fillRect(b.withHeight(24).reduced(1.0f, 1.0f));
        g.setColour(ui::bright);
        g.setFont(ui::font(14.0f, true));
        g.drawText(s.description.name, c.bounds.withHeight(24).withTrimmedLeft(26).withTrimmedRight(70),
                   juce::Justification::centredLeft, true);
        auto body = c.bounds.withTrimmedTop(24).reduced(10);
        auto lcd = body.removeFromTop(42).toFloat();
        g.setColour(juce::Colour(0xff151617));
        g.fillRoundedRectangle(lcd, 2.0f);
        g.setColour(s.bypass.load() ? juce::Colour(0xff5e6a61) : juce::Colour(0xff57e37a));
        g.setFont(ui::mono(12.0f));
        const auto category = s.description.category.isNotEmpty() ? s.description.category : juce::String("Efecto");
        const int lat = s.plugin ? s.plugin->getLatencySamples() : 0;
        g.drawText(s.bypass.load() ? juce::String("EN BYPASS") : ("VST3 " + category).toUpperCase(),
                   lcd.reduced(8, 4).removeFromTop(16), juce::Justification::centredLeft, true);
        g.drawText("LAT " + juce::String(lat) + " smp", lcd.reduced(8, 4).removeFromBottom(16),
                   juce::Justification::centredLeft, true);
        body.removeFromTop(6);
        g.setColour(ui::dim);
        g.setFont(ui::font(13.0f));
        g.drawText(s.description.manufacturerName, body.removeFromTop(18), juce::Justification::centredLeft, true);
    }
    if (! addArea.isEmpty())
    {
        ui::dashedRect(g, addArea.toFloat(), juce::Colour(0xff4a4a4a));
        g.setColour(ui::text);
        g.setFont(ui::font(22.0f));
        g.drawText("+", addArea.withTrimmedBottom(40), juce::Justification::centred);
        g.setFont(ui::font(14.0f));
        g.drawText("Cargar VST3", addArea.withTrimmedTop(10), juce::Justification::centred);
        g.setColour(ui::faint);
        g.setFont(ui::font(12.0f));
        g.drawText(juce::String(RackEngine::slotCount - (int) visible.size()) + " espacios libres",
                   addArea.withTrimmedTop(46), juce::Justification::centred);
    }
    g.setColour(ui::device);
    g.fillRoundedRectangle(vuArea.toFloat(), 3.0f);
    g.setColour(ui::dim);
    g.setFont(ui::font(13.0f, true));
    g.drawText("SALIDA DEL RACK", vuArea.reduced(10, 6).removeFromTop(16), juce::Justification::centredLeft);
    owner.paintVu(g, vuArea.reduced(10).withTrimmedTop(18).withTrimmedBottom(22), owner.vuLevel);
    g.setColour(ui::lcd);
    g.setFont(ui::mono(12.0f));
    g.drawText("OUT " + ui::db(r.outputPeak.load()) + " dBFS", vuArea.reduced(10, 6).removeFromBottom(16),
               juce::Justification::centred);
}

void MainComponent::ChainPanel::mouseUp(const juce::MouseEvent& e)
{
    if (addArea.contains(e.getPosition()) && ! e.mouseWasDraggedSinceMouseDown())
    {
        const int slot = owner.firstFreeSlot();
        if (slot >= 0) owner.choosePlugin(slot);
    }
}

//==============================================================================
void MainComponent::makeButton(juce::Button& b)
{
    addAndMakeVisible(b);
}

MainComponent::MainComponent()
{
    juce::LookAndFeel::setDefaultLookAndFeel(&theme);
    setLookAndFeel(&theme);
    for (auto* b : { &audio, &plugins, &save, &open, &live, &stop, &clearClip,
                     &overviewTab, &rackTab, &bankA, &bankB, &diagnostics, &wavesHelp }) makeButton(*b);
    addAndMakeVisible(overview);
    addAndMakeVisible(chain);
    addAndMakeVisible(safeEditors);
    open.setButtonText(t("Abrir sesión"));
    diagnostics.setButtonText(t("Diagnóstico"));
    stereoButton.setButtonText(t("Estéreo"));
    genericView.setButtonText(t("Controles genéricos"));
    for (int col = 0; col < 16; ++col)
    {
        auto& fader = overviewGains[(size_t) col];
        addAndMakeVisible(fader);
        fader.setSliderStyle(juce::Slider::LinearVertical);
        fader.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
        fader.setRange(-60.0, 12.0, 0.1);
        fader.setDoubleClickReturnValue(true, 0.0);
        fader.onValueChange = [this, col]
        {
            if (refreshing || !overviewMode) return;
            engine.racks[(size_t) (bank * 16 + col)]->gain =
                juce::Decibels::decibelsToGain((float) overviewGains[(size_t) col].getValue());
            overview.repaint();
        };
    }
    safeEditors.setToggleState(true, juce::dontSendNotification);
    safeEditors.setTooltip(t("Muestra los controles genéricos en lugar de la interfaz del fabricante. Más estable."));
    safeEditors.onClick = [this] { if (!overviewMode) showEmbeddedEditor(); };
    overviewTab.onClick = [this] { setOverview(true); };
    rackTab.onClick = [this] { setOverview(false); };
    bankA.onClick = [this] { bank = 0; updateOverviewGains(); overview.repaint(); };
    bankB.onClick = [this] { bank = 1; updateOverviewGains(); overview.repaint(); };
    diagnostics.onClick = [] { gsuite::diagnosticsFolder().startAsProcess(); };
    wavesHelp.onClick = [this] { wavesMenu(); };
    stop.setColour(juce::TextButton::buttonColourId, ui::button);
    addAndMakeVisible(rackList);
    rackList.setRowHeight(24);
    rackList.setColour(juce::ListBox::backgroundColourId, ui::side);
    addAndMakeVisible(pluginList);
    pluginList.setRowHeight(22);
    pluginList.setTooltip(t("Doble clic para cargar el plugin en el primer espacio libre del canal seleccionado."));
    addAndMakeVisible(rackName);
    rackName.setFont(ui::font(19.0f, true));
    rackName.setIndents(12, 4);
    rackName.onTextChange = [this]
    {
        if (!refreshing) { engine.racks[(size_t) selected]->name = rackName.getText(); rackList.repaint(); overview.repaint(); chain.repaint(); }
    };
    for (auto* b : { &monoButton, &stereoButton }) addAndMakeVisible(*b);
    monoButton.onClick = [this] { closeEditors(); message(engine.setChannels(selected, 1)); refresh(); showEmbeddedEditor(); };
    stereoButton.onClick = [this] { closeEditors(); message(engine.setChannels(selected, 2)); refresh(); showEmbeddedEditor(); };
    for (int c = 0; c < 2; ++c)
    {
        addAndMakeVisible(inputs[(size_t) c]); addAndMakeVisible(outputs[(size_t) c]);
        inputs[(size_t) c].onChange = [this, c]
        {
            if (refreshing) return;
            engine.disarm(); const juce::ScopedLock guard(engine.lock);
            engine.racks[(size_t) selected]->input[(size_t) c] = inputs[(size_t) c].getSelectedId() - 2;
            overview.repaint();
        };
        outputs[(size_t) c].onChange = [this, c]
        {
            if (refreshing) return;
            engine.disarm(); const juce::ScopedLock guard(engine.lock);
            engine.racks[(size_t) selected]->output[(size_t) c] = outputs[(size_t) c].getSelectedId() - 2;
            overview.repaint();
        };
    }
    addAndMakeVisible(rackBypass); addAndMakeVisible(mute);
    rackBypass.onClick = [this] { auto& r = *engine.racks[(size_t) selected]; r.bypass = !r.bypass.load(); refresh(); };
    mute.onClick = [this] { auto& r = *engine.racks[(size_t) selected]; r.mute = !r.mute.load(); refresh(); };
    addAndMakeVisible(gain);
    gain.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
    gain.setRotaryParameters(juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
    gain.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
    gain.setRange(-60.0, 12.0, 0.1);
    gain.setDoubleClickReturnValue(true, 0.0);
    gain.onValueChange = [this]
    {
        if (!refreshing)
        {
            engine.racks[(size_t) selected]->gain = juce::Decibels::decibelsToGain((float) gain.getValue());
            repaint(rightPanel);
        }
    };
    for (int i = 0; i < RackEngine::slotCount; ++i)
    {
        auto& cell = cells[(size_t) i];
        cell.slot = i;
        addAndMakeVisible(cell);
        cell.onClick = [this, i]
        {
            if (engine.racks[(size_t) selected]->slots[(size_t) i].plugin) selectSlot(i);
            else { selectedSlot = i; refresh(); choosePlugin(i); }
        };
    }
    for (auto* b : { &originalView, &genericView, &slotBypass, &popOut, &slotRemove, &slotLeft, &slotRight })
    {
        addAndMakeVisible(*b);
        b->setColour(juce::TextButton::textColourOffId, juce::Colour(0xff111111));
    }
    addAndMakeVisible(loadHere);
    loadHere.setColour(juce::TextButton::buttonColourId, ui::accent);
    loadHere.setColour(juce::TextButton::textColourOffId, juce::Colour(0xff111111));
    originalView.onClick = [this] { safeEditors.setToggleState(false, juce::dontSendNotification); showEmbeddedEditor(false); };
    genericView.onClick = [this] { showEmbeddedEditor(true); };
    slotBypass.onClick = [this]
    {
        auto& s = engine.racks[(size_t) selected]->slots[(size_t) selectedSlot];
        s.bypass = !s.bypass.load(); refresh();
    };
    popOut.onClick = [this] { popOutEmbedded(); };
    slotRemove.onClick = [this]
    {
        closeEditors(); engine.removePlugin(selected, selectedSlot); refresh(); showEmbeddedEditor();
    };
    slotLeft.onClick = [this]
    {
        if (selectedSlot <= 0) return;
        closeEditors(); engine.movePlugin(selected, selectedSlot, selectedSlot - 1); --selectedSlot; refresh(); showEmbeddedEditor();
    };
    slotRight.onClick = [this]
    {
        if (selectedSlot >= RackEngine::slotCount - 1) return;
        closeEditors(); engine.movePlugin(selected, selectedSlot, selectedSlot + 1); ++selectedSlot; refresh(); showEmbeddedEditor();
    };
    loadHere.onClick = [this] { choosePlugin(selectedSlot); };
    slotLeft.setTooltip("Mover antes en la cadena");
    slotRight.setTooltip(t("Mover después en la cadena"));
    slotRemove.setTooltip("Quitar efecto");
    addAndMakeVisible(editorHost);
    loadHere.toFront(false);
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
    setSize(1440, 900);
    if (gsuite::editorMarker().existsAsFile())
        notice = t("La última ventana VST3 no se cerró normalmente. Editor seguro activado.");
    message(engine.initialise());
    updatePorts(); rackList.selectRow(0); refresh(); setOverview(true); startTimerHz(20);
}

MainComponent::~MainComponent()
{
    stopTimer(); engine.disarm(); wavesScan.reset();
    if (devicePanel) delete devicePanel.getComponent();
    if (pluginPanel) delete pluginPanel.getComponent();
    closeEditors();
    setLookAndFeel(nullptr);
    if (&juce::LookAndFeel::getDefaultLookAndFeel() == &theme)
        juce::LookAndFeel::setDefaultLookAndFeel(nullptr);
}

void MainComponent::message(const juce::String& text)
{
    notice = text;
    if (text.isNotEmpty())
        juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon, "GSUITE RACK", text);
}

void MainComponent::setWindowTitle(const juce::String& sessionName)
{
    if (auto* w = findParentComponentOfClass<juce::DocumentWindow>())
        w->setName(sessionName.isEmpty() ? juce::String("GSUITE RACK") : t("GSUITE RACK — ") + sessionName);
}

//==============================================================================
void MainComponent::paint(juce::Graphics& g)
{
    g.fillAll(ui::bg);
    g.setColour(ui::bar);
    g.fillRect(topBar);
    g.setColour(ui::buttonLine);
    g.fillRect(topBar.withTop(topBar.getBottom() - 1));
    // Device readouts in the top bar.
    auto ro = readouts;
    auto* device = engine.deviceManager.getCurrentAudioDevice();
    const juce::String values[] {
        device ? juce::String(engine.sampleRate.load() / 1000.0, 1) + " kHz" : juce::String("-- kHz"),
        device ? juce::String(engine.blockSize.load()) + " smp" : juce::String("-- smp"),
        "CPU " + juce::String(juce::roundToInt(engine.cpu.load() * 100.0)) + "%" };
    for (int i = 0; i < 3; ++i)
    {
        auto box = ro.removeFromLeft(i == 2 ? ro.getWidth() : 76).reduced(2, 0).toFloat();
        g.setColour(ui::well);
        g.fillRoundedRectangle(box, 3.0f);
        g.setColour(i < 2 ? ui::lcd : ui::text);
        g.setFont(ui::mono(12.0f));
        g.drawText(values[i], box, juce::Justification::centred);
    }

    g.setColour(ui::side);
    g.fillRect(sideBar);
    g.setColour(ui::buttonLine);
    g.fillRect(sideBar.withLeft(sideBar.getRight() - 1));
    g.setColour(ui::dim);
    g.setFont(ui::font(12.0f, true));
    g.drawText(overviewMode ? "BANCOS" : "32 RACKS", sideTitle, juce::Justification::centredLeft);
    if (overviewMode) g.drawText("PLUGINS VST3", sideTitle2, juce::Justification::centredLeft);

    if (!overviewMode) paintRackView(g);
    paintStatus(g);
}

void MainComponent::paintStatus(juce::Graphics& g)
{
    g.setColour(ui::bar);
    g.fillRect(statusBar);
    g.setColour(ui::buttonLine);
    g.fillRect(statusBar.withHeight(1));
    auto r = statusBar.reduced(10, 0);
    const bool active = engine.isArmed();
    g.setColour(active ? ui::playGreen : ui::text);
    g.setFont(ui::font(13.0f, true));
    g.drawText(active ? t("● Live") : t("● Silenciado"), r.removeFromLeft(96), juce::Justification::centredLeft);
    auto* d = engine.deviceManager.getCurrentAudioDevice();
    g.setFont(ui::font(13.0f));
    g.setColour(juce::Colour(0xff9a9a9a));
    juce::String info = d ? d->getName() : t("Sin dispositivo: elige tu consola en Dispositivo");
    info << t("   ·   Bloques omitidos ") << (int) engine.droppedBlocks.load()
         << t("   ·   Suma ") << ui::db(engine.outputPeak.load()) << " dBFS";
    if (engine.inputLatency.load() + engine.outputLatency.load() > 0)
        info << t("   ·   Latencia dispositivo ")
             << juce::String(1000.0 * (engine.inputLatency.load() + engine.outputLatency.load()) / engine.sampleRate.load(), 2)
             << t(" ms, sin compensación entre racks");
    auto left = r.removeFromLeft(juce::jmax(0, r.getWidth() - 220));
    g.drawText(info, left, juce::Justification::centredLeft, true);
    if (engine.outputClipped.load())
    {
        g.setColour(ui::red);
        g.setFont(ui::font(13.0f, true));
        g.drawText("CLIP en la salida", r, juce::Justification::centredRight);
    }
    else if (notice.isNotEmpty())
        g.drawText(notice, r, juce::Justification::centredRight, true);
}

void MainComponent::paintVu(juce::Graphics& g, juce::Rectangle<int> area, float level)
{
    auto face = area.toFloat().withSizeKeepingCentre(juce::jmin((float) area.getWidth(), area.getHeight() * 1.65f),
                                                     (float) area.getHeight());
    g.setColour(juce::Colour(0xffe9e3cf));
    g.fillRoundedRectangle(face, 3.0f);
    g.setColour(juce::Colour(0xff111111));
    g.drawRoundedRectangle(face, 3.0f, 1.0f);
    const auto pivot = juce::Point<float>(face.getCentreX(), face.getBottom() - face.getHeight() * 0.08f);
    const float radius = face.getHeight() * 0.72f;
    const float start = -0.9f, end = 0.9f;
    juce::Path scale, hot;
    scale.addCentredArc(pivot.x, pivot.y, radius, radius, 0, start, end, true);
    g.setColour(juce::Colour(0xff333333));
    g.strokePath(scale, juce::PathStrokeType(1.0f));
    hot.addCentredArc(pivot.x, pivot.y, radius, radius, 0, 0.45f, end, true);
    g.setColour(juce::Colour(0xffd2463e));
    g.strokePath(hot, juce::PathStrokeType(3.0f));
    for (int i = 0; i <= 8; ++i)
    {
        const float a = start + (end - start) * (float) i / 8.0f;
        g.setColour(i >= 6 ? juce::Colour(0xffd2463e) : juce::Colour(0xff333333));
        g.drawLine(juce::Line<float>(pivot.getPointOnCircumference(radius, a), pivot.getPointOnCircumference(radius - 5.0f, a)), 1.0f);
    }
    g.setColour(juce::Colour(0xff555555));
    g.setFont(ui::font(12.0f, true));
    g.drawText("VU", face.withTrimmedTop(face.getHeight() * 0.45f).withHeight(16), juce::Justification::centred);
    // 0 VU = -18 dBFS; the scale spans -20 to +3 VU.
    const float vu = juce::Decibels::gainToDecibels(level, -60.0f) + 18.0f;
    const float proportion = juce::jlimit(0.0f, 1.0f, (vu + 20.0f) / 23.0f);
    const float angle = start + (end - start) * proportion;
    g.setColour(juce::Colour(0xff111111));
    g.drawLine(juce::Line<float>(pivot, pivot.getPointOnCircumference(radius + 4.0f, angle)), 1.6f);
    g.fillEllipse(juce::Rectangle<float>(8, 8).withCentre(pivot));
}

void MainComponent::paintRackView(juce::Graphics& g)
{
    const auto& r = *engine.racks[(size_t) selected];
    const auto colour = ui::rackColour(selected);
    // Rack header.
    g.setColour(ui::panel);
    g.fillRect(rackHeader);
    g.setColour(colour);
    g.fillRect(rackHeader.getX() + 14, rackHeader.getY() + 12, 6, rackHeader.getHeight() - 24);
    g.setColour(ui::dim);
    g.setFont(ui::font(12.0f, true));
    g.drawText("RACK " + juce::String(selected + 1).paddedLeft('0', 2), rackHeader.getX() + 30, rackHeader.getY() + 6, 100, 16,
               juce::Justification::centredLeft);
    int used = 0;
    for (const auto& s : r.slots) used += s.plugin != nullptr ? 1 : 0;
    g.setFont(ui::font(13.0f));
    g.drawText(juce::String(used) + " de 8 espacios usados" + t(" · latencia plugins ")
               + juce::String(engine.latency(selected)) + " smp", rackInfoArea, juce::Justification::centredRight, true);
    // Chain strip.
    g.setFont(ui::font(12.0f, true));
    g.drawText("CADENA DE EFECTOS", chainStrip.withHeight(18), juce::Justification::centredLeft);
    g.setColour(juce::Colour(0xff6e6e6e));
    g.setFont(ui::font(13.0f));
    g.drawText(t("Toca un efecto para ver su interfaz"), chainStrip.withHeight(18), juce::Justification::centredRight);
    // Editor area.
    g.setColour(ui::buttonLine);
    g.drawRect(editorArea.expanded(1), 1);
    const auto& slot = r.slots[(size_t) selectedSlot];
    const bool loaded = slot.plugin != nullptr;
    g.setColour(loaded ? (slot.bypass.load() ? juce::Colour(0xff4a4a4a) : colour) : juce::Colour(0xff333333));
    g.fillRect(editorBar);
    auto bar = editorBar.reduced(10, 0);
    ui::drawPlayBox(g, bar.removeFromLeft(16).withSizeKeepingCentre(16, 16).toFloat(), loaded && !slot.bypass.load());
    bar.removeFromLeft(10);
    const auto ink = loaded && !slot.bypass.load() ? juce::Colour(0xff111111) : ui::text;
    g.setColour(ink);
    g.setFont(ui::font(18.0f, true));
    const auto title = loaded ? slot.description.name : t("Espacio ") + juce::String(selectedSlot + 1) + t(" vacío");
    const int titleWidth = juce::jmin(260, (int) juce::GlyphArrangement::getStringWidth(ui::font(18.0f, true), title) + 12);
    g.drawText(title, bar.removeFromLeft(titleWidth), juce::Justification::centredLeft, true);
    g.setColour(ink.withAlpha(0.7f));
    g.setFont(ui::font(13.0f));
    g.drawText((loaded ? slot.description.manufacturerName + t(" · ") : juce::String())
               + "espacio " + juce::String(selectedSlot + 1) + " de 8",
               bar.withRight(originalView.getX() - 8), juce::Justification::centredLeft, true);
    // Editor footer: rack meters and plugin latency.
    g.setColour(juce::Colour(0xff262626));
    g.fillRect(editorFoot);
    auto foot = editorFoot.reduced(10, 0);
    g.setColour(juce::Colour(0xff9a9a9a));
    g.setFont(ui::mono(12.0f));
    g.drawText("IN", foot.removeFromLeft(24), juce::Justification::centredLeft);
    ui::drawMeter(g, foot.removeFromLeft(140).withSizeKeepingCentre(140, 6).toFloat(), r.inputPeak.load(), false);
    foot.removeFromLeft(14);
    g.setColour(juce::Colour(0xff9a9a9a));
    g.drawText("OUT", foot.removeFromLeft(32), juce::Justification::centredLeft);
    ui::drawMeter(g, foot.removeFromLeft(140).withSizeKeepingCentre(140, 6).toFloat(), r.outputPeak.load(), false);
    foot.removeFromLeft(14);
    g.setColour(juce::Colour(0xff9a9a9a));
    g.setFont(ui::font(13.0f));
    g.drawText(loaded ? "Latencia del plugin " + juce::String(slot.plugin->getLatencySamples()) + " smp" : juce::String(),
               foot, juce::Justification::centredLeft, true);
    // Right panel: routing, gain and VU.
    g.setColour(ui::panel);
    g.fillRect(rightPanel);
    g.setColour(ui::buttonLine);
    g.fillRect(rightPanel.withWidth(1));
    const auto l = rightLayout(rightPanel, r.channels);
    g.setColour(ui::dim);
    g.setFont(ui::font(12.0f, true));
    g.drawText("PATCH / RUTEO", l.title, juce::Justification::centredLeft);
    g.setFont(ui::font(13.0f, true));
    g.drawText(r.channels == 2 ? "Entrada L / R" : "Entrada", l.inputLabel, juce::Justification::centredLeft);
    g.drawText(r.channels == 2 ? "Salida L / R" : "Salida", l.outputLabel, juce::Justification::centredLeft);
    g.drawText("Ganancia de salida", l.gainLabel, juce::Justification::centredLeft);
    ui::drawPill(g, l.gainPill.toFloat(), juce::String(juce::Decibels::gainToDecibels(r.gain.load(), -60.0f), 1) + " dB",
                 ui::bright, 14.0f);
    g.setColour(ui::device);
    g.fillRoundedRectangle(l.vu.toFloat(), 3.0f);
    paintVu(g, l.vu.reduced(10).withTrimmedBottom(20), vuLevel);
    g.setColour(ui::lcd);
    g.setFont(ui::mono(12.0f));
    auto vuText = l.vu.reduced(12, 6).removeFromBottom(16);
    g.drawText("IN " + ui::db(r.inputPeak.load()), vuText, juce::Justification::centredLeft);
    g.drawText("OUT " + ui::db(r.outputPeak.load()), vuText, juce::Justification::centredRight);
    g.setColour(ui::dim);
    g.setFont(ui::font(13.0f));
    const double sr = engine.sampleRate.load();
    g.drawFittedText("Latencia declarada: plugins " + juce::String(engine.latency(selected)) + t(" smp · dispositivo ")
                     + juce::String(1000.0 * (engine.inputLatency.load() + engine.outputLatency.load()) / sr, 2)
                     + t(" ms. Sin compensación entre racks."), l.latency, juce::Justification::topLeft, 3);
}

//==============================================================================
void MainComponent::setOverview(bool enabled)
{
    overviewMode = enabled;
    overview.setVisible(enabled);
    chain.setVisible(enabled);
    for (auto& fader : overviewGains) fader.setVisible(enabled);
    if (enabled) updateOverviewGains();
    for (juce::Component* child : std::initializer_list<juce::Component*> { &bankA, &bankB, &pluginList })
        child->setVisible(enabled);
    for (juce::Component* child : std::initializer_list<juce::Component*> { &rackList, &rackName, &monoButton, &stereoButton,
        &rackBypass, &mute, &gain, &clearClip, &editorHost, &originalView, &genericView, &slotBypass, &popOut,
        &slotRemove, &slotLeft, &slotRight })
        child->setVisible(!enabled);
    for (auto& cell : cells) cell.setVisible(!enabled);
    overviewTab.setColour(juce::TextButton::buttonColourId, enabled ? ui::accent : ui::well);
    overviewTab.setColour(juce::TextButton::textColourOffId, enabled ? juce::Colour(0xff111111) : ui::text);
    rackTab.setColour(juce::TextButton::buttonColourId, !enabled ? ui::accent : ui::well);
    rackTab.setColour(juce::TextButton::textColourOffId, !enabled ? juce::Colour(0xff111111) : ui::text);
    if (enabled) editorHost.clear();
    refresh();
    resized();
    if (!enabled) showEmbeddedEditor();
    repaint();
}

void MainComponent::resized()
{
    auto area = getLocalBounds();
    topBar = area.removeFromTop(40);
    statusBar = area.removeFromBottom(24);
    sideBar = area.removeFromLeft(184);

    // Top bar.
    auto tb = topBar.reduced(8, 7);
    audio.setBounds(tb.removeFromLeft(96)); tb.removeFromLeft(5);
    plugins.setBounds(tb.removeFromLeft(108)); tb.removeFromLeft(5);
    wavesHelp.setBounds(tb.removeFromLeft(96));
    rackTab.setBounds(tb.removeFromRight(64));
    overviewTab.setBounds(tb.removeFromRight(70));
    tb.removeFromRight(12);
    save.setBounds(tb.removeFromRight(76)); tb.removeFromRight(5);
    open.setBounds(tb.removeFromRight(100));
    auto middle = tb.reduced(16, 0);
    auto centre = middle.withSizeKeepingCentre(juce::jmin(middle.getWidth(), 530), middle.getHeight());
    readouts = centre.removeFromLeft(230);
    centre.removeFromLeft(10);
    live.setBounds(centre.removeFromLeft(140)); centre.removeFromLeft(6);
    stop.setBounds(centre.removeFromLeft(140));

    // Side bar.
    auto sb = sideBar.reduced(0, 8);
    auto bottom = sb.removeFromBottom(64).reduced(12, 4);
    safeEditors.setBounds(bottom.removeFromTop(26));
    bottom.removeFromTop(4);
    diagnostics.setBounds(bottom.removeFromTop(26).withWidth(100));
    sideTitle = sb.removeFromTop(20).withTrimmedLeft(12);
    if (overviewMode)
    {
        bankA.setBounds(sb.removeFromTop(28).reduced(8, 1));
        bankB.setBounds(sb.removeFromTop(28).reduced(8, 1));
        sb.removeFromTop(12);
        sideTitle2 = sb.removeFromTop(20).withTrimmedLeft(12);
        pluginList.setBounds(sb);
    }
    else
    {
        rackList.setBounds(sb.withTrimmedTop(2));
    }

    if (overviewMode)
    {
        chain.setBounds(area.removeFromBottom(234));
        overview.setBounds(area);
        for (int col = 0; col < 16; ++col)
        {
            const auto fader = overview.strip(col).fader.toNearestInt();
            overviewGains[(size_t) col].setBounds(fader.translated(overview.getX(), overview.getY()));
        }
        return;
    }

    // Rack view.
    rightPanel = area.removeFromRight(260);
    rackHeader = area.removeFromTop(64);
    auto header = rackHeader.reduced(14, 0);
    header.removeFromLeft(16);
    rackName.setBounds(header.getX(), rackHeader.getY() + 24, juce::jmin(300, header.getWidth() / 3), 30);
    monoButton.setBounds(rackName.getRight() + 16, rackHeader.getY() + 26, 70, 26);
    stereoButton.setBounds(monoButton.getRight(), rackHeader.getY() + 26, 76, 26);
    rackInfoArea = header.withLeft(stereoButton.getRight() + 16);

    auto content = area.reduced(12, 0);
    chainStrip = content.removeFromTop(88).withTrimmedTop(10);
    auto cellsRow = chainStrip.withTrimmedTop(24);
    const int cw = cellsRow.getWidth() / RackEngine::slotCount;
    for (int i = 0; i < RackEngine::slotCount; ++i)
        cells[(size_t) i].setBounds(cellsRow.getX() + i * cw, cellsRow.getY(), cw - 4, cellsRow.getHeight());
    editorArea = content.withTrimmedTop(10).withTrimmedBottom(12);
    auto ea = editorArea;
    editorBar = ea.removeFromTop(40);
    editorFoot = ea.removeFromBottom(30);
    editorHost.setBounds(ea);
    auto bar = editorBar.reduced(8, 7);
    slotRemove.setBounds(bar.removeFromRight(28)); bar.removeFromRight(4);
    slotRight.setBounds(bar.removeFromRight(28)); bar.removeFromRight(2);
    slotLeft.setBounds(bar.removeFromRight(28)); bar.removeFromRight(8);
    popOut.setBounds(bar.removeFromRight(124)); bar.removeFromRight(4);
    slotBypass.setBounds(bar.removeFromRight(70)); bar.removeFromRight(10);
    genericView.setBounds(bar.removeFromRight(140));
    originalView.setBounds(bar.removeFromRight(124));
    loadHere.setBounds(editorHost.getBounds().withSizeKeepingCentre(160, 34).translated(0, 30));

    const auto l = rightLayout(rightPanel, engine.racks[(size_t) selected]->channels);
    for (int c = 0; c < 2; ++c)
    {
        inputs[(size_t) c].setBounds(l.in[(size_t) c]);
        outputs[(size_t) c].setBounds(l.out[(size_t) c]);
    }
    rackBypass.setBounds(l.buttons.withWidth(l.buttons.getWidth() / 2 - 3));
    mute.setBounds(l.buttons.withLeft(l.buttons.getCentreX() + 3));
    gain.setBounds(l.knob);
    clearClip.setBounds(l.clip);
    if (editorHost.get() != nullptr && !editorHost.isGeneric() && !editorHost.fits())
        juce::MessageManager::callAsync([safe = juce::Component::SafePointer<MainComponent>(this)]
        { if (safe != nullptr && safe->editorHost.get() != nullptr && !safe->editorHost.fits()) safe->popOutEmbedded(); });
}

//==============================================================================
void MainComponent::updateOverviewGains()
{
    bankA.setColour(juce::TextButton::buttonColourId, bank == 0 ? ui::stripSelected : ui::side);
    bankB.setColour(juce::TextButton::buttonColourId, bank == 1 ? ui::stripSelected : ui::side);
    const bool previous = refreshing;
    refreshing = true;
    for (int col = 0; col < 16; ++col)
    {
        const auto& r = *engine.racks[(size_t) (bank * 16 + col)];
        overviewGains[(size_t) col].setValue(juce::Decibels::gainToDecibels(r.gain.load(), -60.0f),
            juce::dontSendNotification);
        overviewGains[(size_t) col].setTooltip("Volumen del canal " + juce::String(bank * 16 + col + 1));
    }
    refreshing = previous;
}

MainComponent::Overview::Strip MainComponent::Overview::strip(int column) const
{
    Strip s;
    const float cw = (float) (getWidth() - masterWidth) / 16.0f;
    const float x = (float) column * cw, h = (float) getHeight();
    s.column = { x, 0, cw, h };
    s.tab = { x, 0, cw, 26 };
    s.slots = { x + 3, 28, cw - 6, 8 * 18 + 5 };
    s.input = { x + 6, s.slots.getBottom() + 9, cw - 12, 18 };
    s.output = s.input.translated(0, 22);
    s.gain = s.output.translated(0, 28);
    s.peak = s.gain.translated(0, 22);
    s.select = { x + cw * 0.5f - 16, h - 28, 32, 20 };
    s.on = { x + cw * 0.5f - 16, s.select.getY() - 30, 32, 26 };
    const float meterTop = s.peak.getBottom() + 12, meterBottom = s.on.getY() - 12;
    s.meter = { x + cw * 0.5f - 7.5f, meterTop, 15, juce::jmax(20.0f, meterBottom - meterTop) };
    // The fader's thumb travels the meter height; the slider adds its thumb radius above and below.
    s.fader = { s.meter.getX() - 16, meterTop - 6, 14, s.meter.getHeight() + 12 };
    return s;
}

juce::Rectangle<float> MainComponent::Overview::clipArea() const
{
    return { (float) (getWidth() - masterWidth + 10), 104, (float) masterWidth - 20, 22 };
}

void MainComponent::Overview::paint(juce::Graphics& g)
{
    g.fillAll(juce::Colour(0xff222222));
    for (int col = 0; col < 16; ++col)
    {
        const int index = owner.bank * 16 + col;
        const auto& r = *owner.engine.racks[(size_t) index];
        const auto s = strip(col);
        const bool sel = index == owner.selected;
        const auto colour = ui::rackColour(index);
        g.setColour(sel ? ui::stripSelected : ui::strip);
        g.fillRect(s.column.withTrimmedRight(1));
        // Name tab with the channel colour underneath.
        g.setColour(sel ? juce::Colour(0xff4a4a4a) : juce::Colour(0xff383838));
        g.fillRect(s.tab.withTrimmedRight(1));
        g.setColour(colour);
        g.fillRect(s.tab.withTrimmedRight(1).removeFromBottom(3));
        g.setColour(sel ? juce::Colours::white : juce::Colour(0xffbdbdbd));
        g.setFont(ui::font(15.0f, sel));
        g.drawText(r.name, s.tab.reduced(6, 0).withTrimmedBottom(3), juce::Justification::centredLeft, true);
        // Plugin slots, drawn like clips.
        g.setColour(juce::Colour(0xff252525));
        g.fillRect(s.slots);
        for (int k = 0; k < RackEngine::slotCount; ++k)
        {
            const auto& slot = r.slots[(size_t) k];
            auto cell = juce::Rectangle<float>(s.slots.getX() + 3, s.slots.getY() + 3 + (float) k * 18.0f,
                                               s.slots.getWidth() - 6, 17);
            if (!slot.plugin)
            {
                g.setColour(juce::Colour(0xff2c2c2c));
                g.fillRect(cell);
                continue;
            }
            const bool bypassed = slot.bypass.load();
            g.setColour(bypassed ? juce::Colour(0xff3a3a3a) : colour);
            g.fillRect(cell);
            if (bypassed) { g.setColour(juce::Colour(0xff555555)); g.drawRect(cell, 1.0f); }
            else { g.setColour(juce::Colours::black.withAlpha(0.12f)); g.fillRect(cell.withLeft(cell.getRight() - cell.getWidth() * 0.22f)); }
            ui::drawPlayBox(g, { cell.getX() + 2, cell.getY() + 2, 13, 13 }, !bypassed);
            g.setColour(bypassed ? juce::Colour(0xff8a8a8a) : juce::Colour(0xff111111));
            g.setFont(ui::font(13.0f, true));
            g.drawText(slot.description.name, cell.withTrimmedLeft(18).withTrimmedRight(2), juce::Justification::centredLeft, true);
        }
        // Routing, gain and peak readouts.
        ui::drawPill(g, s.input, "IN " + route(r.input[0]) + (r.channels == 2 ? "/" + route(r.input[1]) : ""), ui::text, 12.0f);
        ui::drawPill(g, s.output, "OUT " + route(r.output[0]) + (r.channels == 2 ? "/" + route(r.output[1]) : ""), ui::text, 12.0f);
        ui::drawPill(g, s.gain, juce::String(juce::Decibels::gainToDecibels(r.gain.load(), -60.0f), 1), ui::bright, 12.0f);
        g.setColour(juce::Colour(0xff4a4a4a));
        g.drawRoundedRectangle(s.peak.reduced(0.5f), 2.0f, 1.0f);
        g.setColour(r.outputPeak.load() >= 1.0f ? ui::red : juce::Colour(0xff9a9a9a));
        g.setFont(ui::mono(11.0f));
        g.drawText(ui::db(r.outputPeak.load()), s.peak, juce::Justification::centred);
        // Meters (input and output), the volume triangle is the slider on top.
        ui::drawMeter(g, s.meter.withWidth(6), r.inputPeak.load());
        ui::drawMeter(g, s.meter.withTrimmedLeft(9), r.mute.load() ? 0.0f : r.outputPeak.load());
        // Activator (channel number) and select buttons.
        const bool muted = r.mute.load();
        g.setColour(muted ? juce::Colour(0xff4a4a4a) : ui::yellow);
        g.fillRoundedRectangle(s.on, 2.0f);
        g.setColour(muted ? ui::dim : juce::Colour(0xff111111));
        g.setFont(ui::font(16.0f, true));
        g.drawText(juce::String(index + 1), s.on, juce::Justification::centred);
        g.setColour(sel ? ui::accent : juce::Colour(0xff4a4a4a));
        g.fillRoundedRectangle(s.select, 2.0f);
        g.setColour(sel ? juce::Colour(0xff111111) : juce::Colour(0xffcfcfcf));
        g.setFont(ui::font(13.0f, true));
        g.drawText("S", s.select, juce::Justification::centred);
    }
    // Output sum.
    auto master = getLocalBounds().removeFromRight(masterWidth).toFloat();
    g.setColour(juce::Colour(0xff343434));
    g.fillRect(master);
    g.setColour(ui::bg);
    g.fillRect(master.withWidth(2));
    g.setColour(juce::Colour(0xff4a4a4a));
    g.fillRect(master.withHeight(26).withTrimmedLeft(2));
    g.setColour(ui::bright);
    g.setFont(ui::font(15.0f, true));
    g.drawText("SUMA", master.withHeight(26), juce::Justification::centred);
    auto info = master.reduced(10, 0).withTrimmedTop(34);
    g.setColour(ui::dim);
    g.setFont(ui::font(12.0f));
    g.drawText("PICO", info.removeFromTop(16), juce::Justification::centredLeft);
    ui::drawPill(g, info.removeFromTop(24), ui::db(owner.engine.outputPeak.load()), ui::bright, 14.0f);
    g.setColour(ui::dim);
    g.drawText("dBFS", info.removeFromTop(18), juce::Justification::centredLeft);
    const auto clip = clipArea();
    const bool clipped = owner.engine.outputClipped.load();
    g.setColour(clipped ? ui::red : juce::Colour(0xff3e3e3e));
    g.fillRoundedRectangle(clip, 2.0f);
    g.setColour(clipped ? juce::Colours::white : juce::Colour(0xff9a9a9a));
    g.setFont(ui::font(12.0f, true));
    g.drawText(clipped ? "CLIP (borrar)" : "CLIP", clip, juce::Justification::centred);
    ui::drawMeter(g, { master.getCentreX() - 8, clip.getBottom() + 16, 16, master.getBottom() - clip.getBottom() - 30 },
                  owner.engine.outputPeak.load());
}

void MainComponent::Overview::mouseDown(const juce::MouseEvent& e)
{
    const auto p = e.position;
    if (p.x >= (float) (getWidth() - masterWidth))
    {
        if (clipArea().contains(p)) { owner.engine.outputClipped = false; repaint(); }
        return;
    }
    const float cw = (float) (getWidth() - masterWidth) / 16.0f;
    const int col = juce::jlimit(0, 15, (int) (p.x / cw));
    const int index = owner.bank * 16 + col;
    const auto s = strip(col);
    auto& r = *owner.engine.racks[(size_t) index];
    if (s.on.contains(p)) { r.mute = !r.mute.load(); repaint(); return; }
    owner.selectRack(index);
    if (s.slots.contains(p))
    {
        const int slot = juce::jlimit(0, RackEngine::slotCount - 1, (int) ((p.y - s.slots.getY() - 3) / 18.0f));
        owner.selectedSlot = slot;
        owner.setOverview(false);
        if (!r.slots[(size_t) slot].plugin) owner.choosePlugin(slot);
        return;
    }
    if (s.tab.contains(p) && e.getNumberOfClicks() > 1) owner.setOverview(false);
}

//==============================================================================
void MainComponent::paintListBoxItem(int row, juce::Graphics& g, int width, int height, bool isSelected)
{
    if (row < 0 || row >= RackEngine::rackCount) return;
    const auto& r = *engine.racks[(size_t) row];
    if (isSelected) g.fillAll(juce::Colour(0xff4a4a4a));
    g.setColour(ui::rackColour(row));
    g.fillRect(12.0f, (float) height * 0.5f - 4.0f, 8.0f, 8.0f);
    g.setColour(ui::dim);
    g.setFont(ui::mono(12.0f));
    g.drawText(juce::String(row + 1).paddedLeft('0', 2), 26, 0, 24, height, juce::Justification::centredLeft);
    g.setColour(isSelected ? juce::Colours::white : ui::text);
    g.setFont(ui::font(14.0f, isSelected));
    g.drawText(r.name, 52, 0, width - 92, height, juce::Justification::centredLeft, true);
    int used = 0;
    for (const auto& s : r.slots) used += s.plugin != nullptr ? 1 : 0;
    if (used > 0)
    {
        g.setColour(juce::Colour(0xff6e6e6e));
        g.setFont(ui::font(12.0f));
        g.drawText(juce::String(used) + "/8", width - 40, 0, 32, height, juce::Justification::centredRight);
    }
}

void MainComponent::selectedRowsChanged(int row)
{
    if (refreshing || row < 0 || row >= RackEngine::rackCount || row == selected) return;
    selectRack(row);
}

void MainComponent::selectRack(int rack)
{
    if (rack != selected) closeEditors();
    selected = juce::jlimit(0, RackEngine::rackCount - 1, rack);
    selectedSlot = 0;
    const auto& r = *engine.racks[(size_t) selected];
    for (int i = 0; i < RackEngine::slotCount; ++i)
        if (r.slots[(size_t) i].plugin) { selectedSlot = i; break; }
    if (rackList.getSelectedRow() != selected)
    {
        refreshing = true; rackList.selectRow(selected); refreshing = false;
    }
    refresh();
    resized();
    if (!overviewMode) showEmbeddedEditor();
}

void MainComponent::selectSlot(int slot)
{
    selectedSlot = juce::jlimit(0, RackEngine::slotCount - 1, slot);
    refresh();
    showEmbeddedEditor();
}

int MainComponent::firstFreeSlot() const
{
    const auto& r = *engine.racks[(size_t) selected];
    for (int i = 0; i < RackEngine::slotCount; ++i)
        if (!r.slots[(size_t) i].plugin) return i;
    return -1;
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
            box.addItem(juce::String(i + 1) + t(" · ") + names[i], i + 2);
    };
    refreshing = true;
    for (int c = 0; c < 2; ++c) { fill(inputs[(size_t) c], in); fill(outputs[(size_t) c], out); }
    refreshing = false;
    refresh();
}

void MainComponent::refresh()
{
    const bool previous = refreshing;
    refreshing = true;
    auto& r = *engine.racks[(size_t) selected];
    rackName.setText(r.name, false);
    for (auto* b : { &monoButton, &stereoButton })
    {
        const bool on = (b == &monoButton) == (r.channels == 1);
        b->setColour(juce::TextButton::buttonColourId, on ? ui::yellow : juce::Colour(0xff4a4a4a));
        b->setColour(juce::TextButton::textColourOffId, on ? juce::Colour(0xff111111) : juce::Colour(0xffcfcfcf));
    }
    for (int c = 0; c < 2; ++c)
    {
        inputs[(size_t) c].setSelectedId(r.input[(size_t) c] + 2, juce::dontSendNotification);
        outputs[(size_t) c].setSelectedId(r.output[(size_t) c] + 2, juce::dontSendNotification);
        inputs[(size_t) c].setVisible(!overviewMode && c < r.channels);
        outputs[(size_t) c].setVisible(!overviewMode && c < r.channels);
    }
    const bool bypassed = r.bypass.load(), muted = r.mute.load();
    rackBypass.setColour(juce::TextButton::buttonColourId, bypassed ? ui::yellow : juce::Colour(0xff4a4a4a));
    rackBypass.setColour(juce::TextButton::textColourOffId, bypassed ? juce::Colour(0xff111111) : juce::Colour(0xffcfcfcf));
    mute.setButtonText(muted ? "Mute" : "Activo");
    mute.setColour(juce::TextButton::buttonColourId, muted ? ui::red : ui::yellow);
    mute.setColour(juce::TextButton::textColourOffId, muted ? juce::Colours::white : juce::Colour(0xff111111));
    gain.setValue(juce::Decibels::gainToDecibels(r.gain.load(), -60.0f), juce::dontSendNotification);
    for (int i = 0; i < RackEngine::slotCount; ++i)
    {
        auto& slot = r.slots[(size_t) i];
        auto& cell = cells[(size_t) i];
        cell.loaded = slot.plugin != nullptr;
        cell.bypassed = slot.bypass.load();
        cell.selected = i == selectedSlot;
        cell.name = cell.loaded ? slot.description.name : juce::String();
        cell.colour = ui::rackColour(selected);
        cell.repaint();
    }
    const auto& current = r.slots[(size_t) selectedSlot];
    const bool loaded = current.plugin != nullptr;
    const bool showingGeneric = editorHost.get() == nullptr || editorHost.isGeneric();
    const auto barInk = juce::Colour(0xff111111);
    for (auto* b : { &originalView, &genericView, &slotBypass, &popOut, &slotRemove, &slotLeft, &slotRight })
    {
        b->setEnabled(loaded);
        b->setColour(juce::TextButton::buttonColourId, juce::Colours::black.withAlpha(0.18f));
        b->setColour(juce::TextButton::textColourOffId, loaded && !current.bypass.load() ? barInk : ui::text);
    }
    auto& activeView = showingGeneric ? genericView : originalView;
    activeView.setColour(juce::TextButton::buttonColourId, juce::Colour(0xff111111));
    activeView.setColour(juce::TextButton::textColourOffId, juce::Colours::white);
    slotLeft.setEnabled(loaded && selectedSlot > 0);
    slotRight.setEnabled(loaded && selectedSlot < RackEngine::slotCount - 1);
    loadHere.setVisible(!overviewMode && !loaded);
    editorHost.emptyText = loaded ? juce::String() : t("Este espacio está vacío. Carga un plugin VST3 y su interfaz aparecerá aquí.");
    chain.update();
    rackList.repaint(); overview.repaint(); pluginList.updateContent(); pluginList.repaint();
    refreshing = previous;
    if (overviewMode) updateOverviewGains();
    repaint();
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
    const auto& r = *engine.racks[(size_t) selected];
    const float target = r.mute.load() ? 0.0f : r.outputPeak.load();
    vuLevel = target > vuLevel ? vuLevel + (target - vuLevel) * 0.35f : vuLevel * 0.88f;
    const bool active = engine.isArmed();
    live.setButtonText(active ? "AUDIO ACTIVO" : "ACTIVAR AUDIO");
    live.setColour(juce::TextButton::buttonColourId, active ? juce::Colour(0xff2f5a3a) : ui::button);
    // Configuration operations are deliberately unavailable while a scanner/device panel is open.
    live.setEnabled(pluginPanel == nullptr && devicePanel == nullptr && wavesScan == nullptr);
    plugins.setEnabled(wavesScan == nullptr); wavesHelp.setEnabled(wavesScan == nullptr);
    if (overviewMode) { overview.repaint(); chain.repaint(chain.vuArea); }
    else { repaint(rightPanel); repaint(editorFoot); }
    repaint(readouts); repaint(statusBar);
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
            else safe->message(t("Autoriza el acceso al micrófono en Ajustes del Sistema > Privacidad y seguridad para recibir audio de la consola."));
        });
        return;
    }
    if (devicePanel) { devicePanel->toFront(true); return; }
    auto* selector = new juce::AudioDeviceSelectorComponent(engine.deviceManager, 0, 64, 0, 64,
                                                           false, false, true, false);
    selector->setSize(620, 540);
    juce::DialogWindow::LaunchOptions options;
   #if JUCE_WINDOWS
    options.dialogTitle = t("Audio · ASIO o WASAPI · activa los puertos que utilizarás");
   #else
    options.dialogTitle = t("Audio · Core Audio · activa los puertos que utilizarás");
   #endif
    options.dialogBackgroundColour = ui::panel; options.useNativeTitleBar = true;
    options.resizable = false; options.content.setOwned(selector);
    devicePanel = options.launchAsync();
}

void MainComponent::showPlugins()
{
    engine.disarm();
    if (wavesScan) { message(t("Espera a que termine la búsqueda de Waves.")); return; }
    if (pluginPanel) { pluginPanel->toFront(true); return; }
    auto* list = new juce::PluginListComponent(engine.formats, engine.knownPlugins,
        engine.dataFolder().getChildFile("scan-dead-man.txt"), nullptr, false);
    gsuite::log("SCAN panel opened. Use Common Files/VST3 for WaveShell.");
    // Each candidate is inspected in its own worker process, so several can run at once.
    list->setNumberOfThreadsForScanning(juce::jlimit(1, 4, juce::SystemStats::getNumCpus() - 1));
    list->setOptionsButtonText("Opciones / Buscar VST3"); list->setSize(830, 520);
    juce::DialogWindow::LaunchOptions options;
    options.dialogTitle = "Plugins VST3 - escanea con el audio silenciado";
    options.dialogBackgroundColour = ui::panel; options.useNativeTitleBar = true;
    options.resizable = true; options.content.setOwned(list);
    pluginPanel = options.launchAsync();
}

void MainComponent::choosePlugin(int slot)
{
    const auto list = engine.knownPlugins.getTypes();
    if (list.isEmpty()) { showPlugins(); return; }
    juce::PopupMenu menu;
    menu.addSectionHeader("Cargar en el espacio " + juce::String(slot + 1));
    for (int i = 0; i < list.size(); ++i)
        menu.addItem(i + 1, list[i].manufacturerName + " / " + list[i].name);
    juce::Component::SafePointer<MainComponent> safe(this);
    juce::Component* target = overviewMode ? static_cast<juce::Component*>(&chain) : &cells[(size_t) slot];
    const int rack = selected;
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(target),
        [safe, list, rack, slot](int choice)
        {
            if (!safe || choice <= 0 || choice > list.size() || safe->selected != rack) return;
            safe->loadIntoRack(list[choice - 1], slot);
        });
}

void MainComponent::loadIntoRack(const juce::PluginDescription& desc, int slot)
{
    closeEditors();
    message(engine.loadPlugin(selected, slot, desc));
    selectedSlot = slot;
    refresh();
    if (!overviewMode) showEmbeddedEditor();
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
    if (!overviewMode)
    {
        editorHost.emptyText = t("La interfaz de ") + p->getName() + t(" está abierta en una ventana aparte.");
        editorHost.repaint();
    }
}

void MainComponent::showEmbeddedEditor(bool forceGeneric)
{
    if (overviewMode) return;
    editors.clear();
    editorHost.clear();
    auto* p = engine.racks[(size_t) selected]->slots[(size_t) selectedSlot].plugin.get();
    if (!p) { refresh(); return; }
    bool generic = forceGeneric || safeEditors.getToggleState() || !p->hasEditor();
    std::unique_ptr<juce::AudioProcessorEditor> editor;
    if (!generic)
    {
        gsuite::log("EDITOR embed begin: " + p->getName());
        gsuite::editorMarker().replaceWithText(p->getName());
        try { editor.reset(p->createEditorIfNeeded()); }
        catch (...) { gsuite::log("EDITOR embed exception: " + p->getName()); editor.reset(); }
    }
    if (editor == nullptr)
    {
        editor = std::make_unique<juce::GenericAudioProcessorEditor>(*p);
        generic = true;
    }
    editorHost.setEditor(std::move(editor), generic);
    refresh();
    if (!generic && !editorHost.fits())
        popOutEmbedded();
}

void MainComponent::popOutEmbedded()
{
    const bool generic = editorHost.get() == nullptr || editorHost.isGeneric();
    editorHost.clear();
    openEditor(selectedSlot, generic && safeEditors.getToggleState());
    refresh();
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
    chooser = std::make_unique<juce::FileChooser>(saving ? t("Guardar sesión GSUITE") : t("Abrir sesión GSUITE"),
        juce::File::getSpecialLocation(juce::File::userDocumentsDirectory).getChildFile(t("Mi sesión.gsrack")), "*.gsrack;*.gasrack");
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
        if (result.isEmpty()) safe->setWindowTitle(f.getFileNameWithoutExtension());
        safe->selectRack(safe->selected);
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
    // Embed the native and generic editors in the Rack view.
    selected = 0; selectedSlot = 0; setOverview(false);
    if (editorHost.get() == nullptr && editors.empty()) return 33;
    showEmbeddedEditor(true);
    if (editorHost.get() == nullptr) return 34;
    selected = 0; refresh(); setOverview(true);
    bank = 1; updateOverviewGains();
    overviewGains[0].setValue(-6.0, juce::sendNotificationSync);
    if (std::abs(engine.racks[16]->gain.load() - juce::Decibels::decibelsToGain(-6.0f)) > 0.001f
        || std::abs(engine.racks[0]->gain.load() - 1.0f) > 0.001f) return 31;
    bank = 0; updateOverviewGains();
    auto snapshot = createComponentSnapshot(getLocalBounds());
    juce::FileOutputStream output(screenshot);
    if (!output.openedOk() || !juce::PNGImageFormat().writeImageToStream(snapshot, output)) return 30;
    gsuite::log("UI TEST passed: scan/load/native+generic editors 24 cycles/embedded editors/process/session/snapshot");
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
