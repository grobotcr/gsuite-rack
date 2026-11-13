#include "Engine.h"
#include "PluginScanner.h"

RackEngine::RackEngine()
{
    formats.addFormat(std::make_unique<juce::VST3PluginFormat>());
    knownPlugins.setCustomScanner(std::make_unique<IsolatedPluginScanner>());
    for (int i = 0; i < rackCount; ++i)
    {
        racks[(size_t) i] = std::make_unique<Rack>();
        racks[(size_t) i]->name = "Rack " + juce::String(i + 1).paddedLeft('0', 2);
        racks[(size_t) i]->buffer.setSize(2, capacity);
    }
    midi.ensureSize(65536);
    if (auto xml = juce::XmlDocument::parse(dataFolder().getChildFile("plugins.xml")))
        knownPlugins.recreateFromXml(*xml);
    knownPlugins.addChangeListener(this);
}

RackEngine::~RackEngine()
{
    disarm();
    knownPlugins.removeChangeListener(this);
    deviceManager.removeAudioCallback(this);
    deviceManager.closeAudioDevice();
    if (auto xml = knownPlugins.createXml())
        xml->writeTo(dataFolder().getChildFile("plugins.xml"));
}

void RackEngine::changeListenerCallback(juce::ChangeBroadcaster*)
{
    if (auto xml = knownPlugins.createXml())
    {
        juce::TemporaryFile temp(dataFolder().getChildFile("plugins.xml"));
        if (xml->writeTo(temp.getFile())) temp.overwriteTargetFileWithTemporary();
    }
}

juce::File RackEngine::dataFolder() const
{
    auto f = juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
                 .getChildFile("GSUITE RACK");
    f.createDirectory();
    return f;
}

juce::String RackEngine::initialise()
{
    // Never restore a previous device or enable outputs automatically.
    auto result = deviceManager.initialise(0, 0, nullptr, false);
    deviceManager.addAudioCallback(this);
    return result;
}

juce::String RackEngine::configure(juce::AudioPluginInstance& plugin, int channels)
{
    plugin.setPlayHead(&playHead);
    if (plugin.getTotalNumInputChannels() == 0 || plugin.getTotalNumOutputChannels() == 0)
        return "Este rack admite efectos de audio, no instrumentos ni plugins solo MIDI.";
    auto layout = plugin.getBusesLayout();
    const auto set = channels == 1 ? juce::AudioChannelSet::mono() : juce::AudioChannelSet::stereo();
    for (int i = 0; i < layout.inputBuses.size(); ++i)
        layout.inputBuses.getReference(i) = i == 0 ? set : juce::AudioChannelSet::disabled();
    for (int i = 0; i < layout.outputBuses.size(); ++i)
        layout.outputBuses.getReference(i) = i == 0 ? set : juce::AudioChannelSet::disabled();
    if (!plugin.setBusesLayout(layout))
        return "El plugin no admite el formato " + juce::String(channels == 1 ? "mono" : juce::String::fromUTF8("estéreo"))
               + " sin buses auxiliares. Cambia el formato del rack.";
    plugin.setRateAndBufferSizeDetails(sampleRate.load(), blockSize.load());
    plugin.prepareToPlay(sampleRate.load(), blockSize.load());
    return {};
}

void RackEngine::prepare(Rack& r)
{
    r.buffer.setSize(r.channels, capacity);
    r.smoothedGain.reset(sampleRate.load(), 0.02);
    r.smoothedGain.setCurrentAndTargetValue(r.gain.load());
    r.smoothedInputGain.reset(sampleRate.load(), 0.02);
    r.smoothedInputGain.setCurrentAndTargetValue(r.inputGain.load());
    for (auto& s : r.slots)
        if (s.plugin)
        {
            s.plugin->releaseResources();
            s.plugin->setRateAndBufferSizeDetails(sampleRate.load(), blockSize.load());
            s.plugin->prepareToPlay(sampleRate.load(), blockSize.load());
        }
}

void RackEngine::audioDeviceAboutToStart(juce::AudioIODevice* device)
{
    disarm();
    const juce::ScopedLock guard(lock);
    sampleRate = device->getCurrentSampleRate();
    playHead.rate = sampleRate.load();
    blockSize = device->getCurrentBufferSizeSamples();
    capacity = juce::jmax(1, blockSize.load());
    const auto inputs = device->getActiveInputChannels();
    const auto outputs = device->getActiveOutputChannels();
    inputPortMap = gsuite::makePortMap([&](int port) { return inputs[port]; });
    outputPortMap = gsuite::makePortMap([&](int port) { return outputs[port]; });
    inputLatency = device->getInputLatencyInSamples();
    outputLatency = device->getOutputLatencyInSamples();
    for (auto& r : racks) prepare(*r);
}

void RackEngine::audioDeviceStopped()
{
    disarm();
    const juce::ScopedLock guard(lock);
    for (auto& r : racks)
        for (auto& s : r->slots)
            if (s.plugin) s.plugin->releaseResources();
}

bool RackEngine::setActiveRackCount(int count)
{
    if (count != 8 && count != 16 && count != 24 && count != 32) return false;
    disarm();
    const juce::ScopedLock guard(lock);
    activeRackCount = count;
    for (int i = count; i < rackCount; ++i)
    {
        racks[(size_t) i]->inputPeak = 0;
        racks[(size_t) i]->outputPeak = 0;
        racks[(size_t) i]->latencySamples = 0;
    }
    return true;
}

juce::String RackEngine::arm()
{
    const juce::ScopedLock guard(lock);
    auto* device = deviceManager.getCurrentAudioDevice();
    if (device == nullptr || !device->isOpen()) return "Selecciona primero un dispositivo de audio.";
    bool hasRoute = false;
    const auto ins = device->getActiveInputChannels(), outs = device->getActiveOutputChannels();
    const int availableIns = device->getInputChannelNames().size();
    const int availableOuts = device->getOutputChannelNames().size();
    for (int index = 0; index < activeRackCount.load(); ++index)
    {
        const auto& r = racks[(size_t) index];
        for (int c = 0; c < r->channels; ++c)
        {
            const int output = r->output[(size_t) c];
            if (output < 0) continue;
            const int input = r->input[(size_t) c];
            const juce::String rack = "Canal " + juce::String(index + 1) + " (" + r->name + ")"
                + (r->channels == 2 ? (c == 0 ? " L" : " R") : "");
            if (input < 0)
                return rack + ": falta asignar la entrada. En Overview, pulsa IN; o en RACK, elige Entradas L/R.";
            if (input >= availableIns)
                return rack + ": la entrada " + juce::String(input + 1)
                    + " no existe en el dispositivo seleccionado. Elige otra entrada.";
            if (!ins[input])
                return rack + ": la entrada " + juce::String(input + 1)
                    + juce::String::fromUTF8(" está desactivada. Abre Dispositivo, activa esa entrada y revisa la ruta.");
            if (output >= availableOuts)
                return rack + ": la salida " + juce::String(output + 1)
                    + " no existe en el dispositivo seleccionado. Elige otra salida.";
            if (!outs[output])
                return rack + ": la salida " + juce::String(output + 1)
                    + juce::String::fromUTF8(" está desactivada. Abre Dispositivo, activa esa salida y revisa la ruta.");
            hasRoute = true;
        }
    }
    if (!hasRoute) return "Asigna al menos una entrada y una salida antes de activar audio.";
    playHead.playing = true;
    armed = true;
    return {};
}

void RackEngine::audioDeviceIOCallbackWithContext(const float* const* in, int numIn,
    float* const* out, int numOut, int n, const juce::AudioIODeviceCallbackContext&)
{
    juce::ScopedNoDenormals noDenormals;
    const auto start = juce::Time::getHighResolutionTicks();
    for (int c = 0; c < numOut; ++c)
        if (out[c]) juce::FloatVectorOperations::clear(out[c], n);
    outputPeak = 0.0f;
    const juce::CriticalSection::ScopedTryLockType guard(lock);
    if (!guard.isLocked()) { ++droppedBlocks; return; }
    if (!armed.load())
    {
        for (auto& r : racks) { r->inputPeak = 0; r->outputPeak = 0; }
        cpu = 0;
        return;
    }
    if (n > capacity) { ++droppedBlocks; armed = false; return; }
    for (int index = 0; index < activeRackCount.load(); ++index)
    {
        auto& r = *racks[(size_t) index];
        float ip = 0, op = 0;
        for (int c = 0; c < r.channels; ++c)
        {
            gsuite::copyInput(in, numIn, gsuite::callbackPort(inputPortMap, r.input[(size_t) c]), r.buffer.getWritePointer(c), n);

        }
        r.smoothedInputGain.setTargetValue(r.inputGain.load());
        for (int i = 0; i < n; ++i)
        {
            const float inputLevel = r.smoothedInputGain.getNextValue();
            for (int c = 0; c < r.channels; ++c)
                *r.buffer.getWritePointer(c, i) *= inputLevel;
        }
        for (int c = 0; c < r.channels; ++c)
            ip = juce::jmax(ip, r.buffer.getMagnitude(c, 0, n));
        // A lightweight non-owning view accommodates a smaller callback block.
        juce::AudioBuffer<float> view(r.buffer.getArrayOfWritePointers(), r.channels, n);
        int reportedLatency = 0;
        if (!r.bypass.load())
            for (auto& s : r.slots)
                if (s.plugin && !s.bypass.load())
                {
                    const juce::CriticalSection::ScopedTryLockType pluginGuard(s.plugin->getCallbackLock());
                    if (!pluginGuard.isLocked() || s.plugin->isSuspended())
                    {
                        view.clear();
                        ++droppedBlocks;
                        break;
                    }
                    midi.clear();
                    s.plugin->processBlock(view, midi);
                    reportedLatency += s.plugin->getLatencySamples();
                }
        r.latencySamples = reportedLatency;
        r.smoothedGain.setTargetValue(isEffectivelyMuted(index) ? 0.0f : r.gain.load());
        for (int i = 0; i < n; ++i)
        {
            const float gain = r.smoothedGain.getNextValue();
            for (int c = 0; c < r.channels; ++c)
            {
                auto& value = *r.buffer.getWritePointer(c, i);
                value = std::isfinite(value) ? value * gain : 0.0f;
            }
        }
        for (int c = 0; c < r.channels; ++c)
        {
            op = juce::jmax(op, r.buffer.getMagnitude(c, 0, n));
            gsuite::sumOutput(out, numOut, gsuite::callbackPort(outputPortMap, r.output[(size_t) c]), r.buffer.getReadPointer(c), n);
        }
        r.inputPeak = ip; r.outputPeak = op;
    }
    float peak = 0.0f;
    for (int c = 0; c < numOut; ++c)
        if (out[c]) peak = juce::jmax(peak, gsuite::sanitizeAndPeak(out[c], n));
    outputPeak = peak;
    if (peak >= 1.0f) outputClipped = true;
    const auto seconds = juce::Time::highResolutionTicksToSeconds(juce::Time::getHighResolutionTicks() - start);
    cpu = seconds * sampleRate.load() / juce::jmax(1, n);
    playHead.samples.fetch_add(n);
}

juce::String RackEngine::loadPlugin(int r, int s, const juce::PluginDescription& desc)
{
    disarm();
    gsuite::log("LOAD begin: " + desc.name + " | " + desc.fileOrIdentifier + " | " + desc.createIdentifierString());
    juce::String error;
    auto instance = formats.createPluginInstance(desc, sampleRate.load(), blockSize.load(), error);
    if (!instance) { gsuite::log("LOAD failed: " + error); return error.isNotEmpty() ? error : "No se pudo abrir el plugin."; }
    const juce::ScopedLock guard(lock);
    if (auto problem = configure(*instance, racks[(size_t) r]->channels); problem.isNotEmpty())
    { gsuite::log("LOAD layout failed: " + desc.name + " | " + problem); return problem; }
    auto& slot = racks[(size_t) r]->slots[(size_t) s];
    slot.plugin = std::move(instance); slot.description = desc; slot.bypass = false;
    gsuite::log("LOAD ready: " + desc.name);
    return {};
}

void RackEngine::removePlugin(int r, int s)
{
    disarm();
    const juce::ScopedLock guard(lock);
    auto& slot = racks[(size_t) r]->slots[(size_t) s];
    slot.plugin.reset(); slot.description = {}; slot.bypass = false;
}

void RackEngine::movePlugin(int r, int from, int to)
{
    if (r < 0 || r >= rackCount || from < 0 || from >= slotCount || to < 0 || to >= slotCount) return;
    disarm();
    const juce::ScopedLock guard(lock);
    auto& a = racks[(size_t) r]->slots[(size_t) from];
    auto& b = racks[(size_t) r]->slots[(size_t) to];
    a.plugin.swap(b.plugin);
    std::swap(a.description, b.description);
    const bool bypass = a.bypass.load();
    a.bypass = b.bypass.load(); b.bypass = bypass;
}

juce::String RackEngine::copyPluginChain(int r, ChainSnapshot& snapshot)
{
    if (r < 0 || r >= rackCount) return juce::String::fromUTF8("Canal no válido.");
    disarm();
    const juce::ScopedLock guard(lock);
    ChainSnapshot staged;
    for (int i = 0; i < slotCount; ++i)
    {
        const auto& slot = racks[(size_t) r]->slots[(size_t) i];
        if (!slot.plugin) continue;
        auto& item = staged.slots[(size_t) i];
        item.description = slot.description;
        item.bypass = slot.bypass.load();
        slot.plugin->getStateInformation(item.state);
        item.present = true;
    }
    snapshot = std::move(staged);
    return {};
}

juce::String RackEngine::pastePluginChain(int r, const ChainSnapshot& snapshot)
{
    if (r < 0 || r >= rackCount) return juce::String::fromUTF8("Canal no válido.");
    disarm();
    // Build the entire chain before replacing any existing plugin.
    std::array<std::unique_ptr<juce::AudioPluginInstance>, slotCount> staged;
    for (int i = 0; i < slotCount; ++i)
    {
        const auto& item = snapshot.slots[(size_t) i];
        if (!item.present) continue;
        juce::String error;
        auto instance = formats.createPluginInstance(item.description, sampleRate.load(), blockSize.load(), error);
        if (!instance) return "No se pudo copiar " + item.description.name + ": " + error;
        if (auto problem = configure(*instance, racks[(size_t) r]->channels); problem.isNotEmpty())
            return "No se pudo copiar " + item.description.name + ": " + problem;
        instance->setStateInformation(item.state.getData(), (int) item.state.getSize());
        instance->releaseResources();
        if (auto problem = configure(*instance, racks[(size_t) r]->channels); problem.isNotEmpty())
            return "No se pudo restaurar " + item.description.name + ": " + problem;
        staged[(size_t) i] = std::move(instance);
    }
    const juce::ScopedLock guard(lock);
    auto& rack = *racks[(size_t) r];
    for (int i = 0; i < slotCount; ++i)
    {
        auto& dest = rack.slots[(size_t) i];
        dest.plugin = std::move(staged[(size_t) i]);
        dest.description = snapshot.slots[(size_t) i].present
            ? snapshot.slots[(size_t) i].description : juce::PluginDescription {};
        dest.bypass = snapshot.slots[(size_t) i].present && snapshot.slots[(size_t) i].bypass;
    }
    return {};
}

juce::String RackEngine::setChannels(int r, int channels)
{
    disarm();
    const juce::ScopedLock guard(lock);
    auto& rack = *racks[(size_t) r];
    for (auto& s : rack.slots)
        if (s.plugin) return juce::String::fromUTF8("Vacía los plugins del rack antes de cambiar entre mono y estéreo.");
    rack.channels = juce::jlimit(1, 2, channels);
    prepare(rack);
    return {};
}

int RackEngine::latency(int r) const
{
    return racks[(size_t) r]->latencySamples.load();
}

bool RackEngine::isEffectivelyMuted(int rack) const
{
    const auto& r = *racks[(size_t) rack];
    if (r.mute.load()) return true;
    const unsigned mask = r.muteGroups.load();
    for (int group = 0; group < muteGroupCount; ++group)
        if ((mask & (1u << group)) && mutedGroups[(size_t) group].load()) return true;
    return false;
}

void RackEngine::setGroupMuted(int group, bool muted)
{
    if (juce::isPositiveAndBelow(group, muteGroupCount)) mutedGroups[(size_t) group] = muted;
}

bool RackEngine::isGroupMuted(int group) const
{
    return juce::isPositiveAndBelow(group, muteGroupCount) && mutedGroups[(size_t) group].load();
}

void RackEngine::setGroupMembership(int rack, int group, bool member)
{
    if (!juce::isPositiveAndBelow(rack, rackCount) || !juce::isPositiveAndBelow(group, muteGroupCount)) return;
    auto& mask = racks[(size_t) rack]->muteGroups;
    const unsigned bit = 1u << group;
    if (member) mask.fetch_or(bit);
    else mask.fetch_and(~bit);
}

bool RackEngine::isGroupMember(int rack, int group) const
{
    return juce::isPositiveAndBelow(rack, rackCount) && juce::isPositiveAndBelow(group, muteGroupCount)
        && (racks[(size_t) rack]->muteGroups.load() & (1u << group)) != 0;
}

bool RackEngine::setMacroAction(int button, int action)
{
    if (!juce::isPositiveAndBelow(button, macroCount)
        || action < 0 || action > (int) MacroAction::selectChannel1 + rackCount - 1) return false;
    macroActions[(size_t) button] = action;
    return true;
}

int RackEngine::getMacroAction(int button) const
{
    return juce::isPositiveAndBelow(button, macroCount) ? macroActions[(size_t) button].load() : 0;
}

juce::String RackEngine::saveSession(const juce::File& file)
{
    disarm();
    const juce::ScopedLock guard(lock);
    juce::XmlElement root("GSUITE_SESSION"); root.setAttribute("version", 1);
    root.setAttribute("activeRacks", activeRackCount.load());
    root.setAttribute("sessionId", sessionId);
    root.setAttribute("bpm", playHead.bpm.load());
    root.setAttribute("notes", sessionNotes);
    for (int group = 0; group < muteGroupCount; ++group)
        root.setAttribute("groupMuted" + juce::String(group), mutedGroups[(size_t) group].load());
    for (int button = 0; button < macroCount; ++button)
        root.setAttribute("macro" + juce::String(button), macroActions[(size_t) button].load());
    for (int i = 0; i < hotPluginCount; ++i)
        root.setAttribute("hotPlugin" + juce::String(i), hotPlugins[(size_t) i]);
    // Device configuration and armed state are intentionally not part of a session.
    for (auto& p : racks)
    {
        auto* r = root.createNewChildElement("RACK");
        r->setAttribute("name", p->name); r->setAttribute("channels", p->channels);
        r->setAttribute("gain", (double) p->gain.load());
        r->setAttribute("inputGain", (double) p->inputGain.load());
        r->setAttribute("mute", p->mute.load()); r->setAttribute("bypass", p->bypass.load());
        r->setAttribute("muteGroups", (int) p->muteGroups.load());
        for (int c = 0; c < 2; ++c)
        {
            r->setAttribute("input" + juce::String(c), p->input[(size_t) c]);
            r->setAttribute("output" + juce::String(c), p->output[(size_t) c]);
        }
        for (int i = 0; i < slotCount; ++i)
            if (auto& s = p->slots[(size_t) i]; s.plugin)
            {
                auto* slot = r->createNewChildElement("SLOT");
                slot->setAttribute("index", i); slot->setAttribute("bypass", s.bypass.load());
                slot->addChildElement(s.description.createXml().release());
                juce::MemoryBlock state; s.plugin->getStateInformation(state);
                slot->createNewChildElement("STATE")->addTextElement(state.toBase64Encoding());
            }
    }
    juce::TemporaryFile temp(file);
    if (!root.writeTo(temp.getFile()) || !temp.overwriteTargetFileWithTemporary())
        return juce::String::fromUTF8("No se pudo guardar la sesión: ") + file.getFullPathName();
    return {};
}

juce::String RackEngine::loadSession(const juce::File& file)
{
    disarm();
    const juce::ScopedLock guard(lock);
    if (file.getSize() <= 0 || file.getSize() > 128 * 1024 * 1024)
        return juce::String::fromUTF8("Tamaño de archivo de sesión no válido (máximo 128 MiB).");
    auto root = juce::XmlDocument::parse(file);
    if (!root || !(root->hasTagName("GSUITE_SESSION") || root->hasTagName("GASUITE_SESSION"))
        || root->getIntAttribute("version") != 1)
        return juce::String::fromUTF8("Archivo de sesión no válido o versión no compatible.");
    if (root->getNumChildElements() != rackCount) return juce::String::fromUTF8("La sesión debe contener 32 racks.");
    const int savedCount = root->getIntAttribute("activeRacks", rackCount);
    if (savedCount != 8 && savedCount != 16 && savedCount != 24 && savedCount != 32)
        return juce::String::fromUTF8("Cantidad de canales de la sesión no válida.");
    const double savedBpm = root->getDoubleAttribute("bpm", 120.0);
    if (!std::isfinite(savedBpm) || savedBpm < 20.0 || savedBpm > 300.0)
        return juce::String::fromUTF8("Tempo de sesión fuera de rango.");
    const auto savedNotes = root->getStringAttribute("notes");
    if (savedNotes.length() > 16384) return juce::String::fromUTF8("Notas de sesión demasiado largas.");
    auto savedSessionId = root->getStringAttribute("sessionId");
    if (savedSessionId.isEmpty()) savedSessionId = juce::Uuid().toString();
    if (savedSessionId.length() > 64 || !savedSessionId.containsOnly("0123456789abcdefABCDEF-"))
        return juce::String::fromUTF8("Identificador de sesión no válido.");
    std::array<juce::String, hotPluginCount> stagedHot {};
    for (int i = 0; i < hotPluginCount; ++i)
    {
        stagedHot[(size_t) i] = root->getStringAttribute("hotPlugin" + juce::String(i));
        if (stagedHot[(size_t) i].length() > 1024) return "Identificador de plugin favorito demasiado largo.";
    }
    std::array<bool, muteGroupCount> stagedGroups {};
    std::array<int, macroCount> stagedMacros {};
    for (int group = 0; group < muteGroupCount; ++group)
        stagedGroups[(size_t) group] = root->getBoolAttribute("groupMuted" + juce::String(group));
    for (int button = 0; button < macroCount; ++button)
    {
        const int action = root->getIntAttribute("macro" + juce::String(button));
        if (action < 0 || action > (int) MacroAction::selectChannel1 + rackCount - 1)
            return juce::String::fromUTF8("Acción de botón fuera de rango.");
        stagedMacros[(size_t) button] = action;
    }
    std::array<std::unique_ptr<Rack>, rackCount> staged;
    int index = 0;
    // Stage all plugins first. Any failure leaves the previous session intact and muted.
    for (auto* x : root->getChildIterator())
    {
        if (!x->hasTagName("RACK")) return juce::String::fromUTF8("Contenido de sesión no válido.");
        auto r = std::make_unique<Rack>();
        r->name = x->getStringAttribute("name"); r->channels = x->getIntAttribute("channels");
        if (r->channels != 1 && r->channels != 2) return juce::String::fromUTF8("Formato de rack no válido.");
        const auto gain = x->getDoubleAttribute("gain", 1);
        if (!std::isfinite(gain) || gain < 0 || gain > 4) return juce::String::fromUTF8("Ganancia de sesión fuera de rango.");
        const auto inputGain = x->getDoubleAttribute("inputGain", 1);
        if (!std::isfinite(inputGain) || inputGain < 0 || inputGain > 4)
            return "Ganancia de entrada fuera de rango.";
        r->gain = (float) gain; r->inputGain = (float) inputGain; r->mute = x->getBoolAttribute("mute"); r->bypass = x->getBoolAttribute("bypass");
        const int groups = x->getIntAttribute("muteGroups");
        if (groups < 0 || groups >= (1 << muteGroupCount)) return "Grupo de muteo fuera de rango.";
        r->muteGroups = (unsigned) groups;
        for (int c = 0; c < 2; ++c)
        {
            r->input[(size_t) c] = x->getIntAttribute("input" + juce::String(c), -1);
            r->output[(size_t) c] = x->getIntAttribute("output" + juce::String(c), -1);
            if (r->input[(size_t) c] < -1 || r->output[(size_t) c] < -1
                || r->input[(size_t) c] > 1023 || r->output[(size_t) c] > 1023)
                return juce::String::fromUTF8("Puerto de sesión fuera de rango.");
        }
        for (auto* element : x->getChildIterator())
        {
            if (!element->hasTagName("SLOT")) return "Elemento inesperado en el rack.";
            auto s = element->getIntAttribute("index", -1);
            if (s < 0 || s >= slotCount || r->slots[(size_t) s].plugin) return juce::String::fromUTF8("Espacio de plugin no válido.");
            auto* descXml = element->getChildByName("PLUGIN");
            auto* stateXml = element->getChildByName("STATE");
            juce::PluginDescription desc;
            if (!descXml || !stateXml || !desc.loadFromXml(*descXml) || desc.pluginFormatName != "VST3")
                return juce::String::fromUTF8("Descripción VST3 no válida.");
            juce::MemoryBlock state;
            if (!state.fromBase64Encoding(stateXml->getAllSubText()) || state.getSize() > 64 * 1024 * 1024)
                return juce::String::fromUTF8("Estado de plugin no válido o demasiado grande.");
            juce::String error;
            auto plugin = formats.createPluginInstance(desc, sampleRate.load(), blockSize.load(), error);
            if (!plugin) return "No se pudo cargar " + desc.name + ": " + error;
            if (auto e = configure(*plugin, r->channels); e.isNotEmpty()) return desc.name + ": " + e;
            plugin->setStateInformation(state.getData(), (int) state.getSize());
            // Recheck layout after state restoration; auxiliary buses are unsupported.
            plugin->releaseResources();
            if (auto e = configure(*plugin, r->channels); e.isNotEmpty()) return desc.name + ": " + e;
            auto& slot = r->slots[(size_t) s];
            slot.description = desc; slot.plugin = std::move(plugin);
            slot.bypass = element->getBoolAttribute("bypass");
        }
        r->buffer.setSize(r->channels, capacity);
        r->smoothedGain.reset(sampleRate.load(), 0.02);
        r->smoothedGain.setCurrentAndTargetValue(r->gain.load());
        r->smoothedInputGain.reset(sampleRate.load(), 0.02);
        r->smoothedInputGain.setCurrentAndTargetValue(r->inputGain.load());
        staged[(size_t) index++] = std::move(r);
    }
    racks.swap(staged);
    activeRackCount = savedCount;
    playHead.bpm = savedBpm;
    sessionNotes = savedNotes;
    sessionId = savedSessionId;
    hotPlugins = std::move(stagedHot);
    for (int group = 0; group < muteGroupCount; ++group)
        mutedGroups[(size_t) group] = stagedGroups[(size_t) group];
    for (int button = 0; button < macroCount; ++button)
        macroActions[(size_t) button] = stagedMacros[(size_t) button];
    return {};
}
