#pragma once
#include <juce_core/juce_core.h>
#include <array>
#include <atomic>
#include <optional>

// Read-only HTTP client for Mixing Station Desktop. No audio or console writes.
// Network work never runs on the message thread or the audio callback.
class MixingStationRemote final : private juce::Thread
{
public:
    static constexpr int channelCount = 64;
    struct Settings
    {
        juce::String address { "http://127.0.0.1:8080" };
        bool enabled = false, openPlugin = true;
        std::array<int, channelCount> racks {};
        Settings() { for (int i = 0; i < channelCount; ++i) racks[(size_t) i] = i < 32 ? i : -1; }
    };
    MixingStationRemote() : juce::Thread("G-RACK Mixing Station") {}
    ~MixingStationRemote() override { stop(); }

    static juce::String validateAddress(const juce::String& address)
    {
        const juce::URL url(address);
        if (!address.startsWith("http://") || url.getDomain().isEmpty()
            || url.getSubPath().isNotEmpty() || address.containsAnyOf("?#@ \t\r\n"))
            return juce::String::fromUTF8("Escribe http://IP:puerto, por ejemplo http://127.0.0.1:8080.");
        // Numeric addresses avoid unbounded DNS lookups during shutdown.
        const auto host = url.getDomain();
        bool numeric = host.containsChar(':') && host.containsOnly("0123456789abcdefABCDEF.:[]");
        if (!numeric)
        {
            const auto octets = juce::StringArray::fromTokens(host, ".", "");
            numeric = octets.size() == 4;
            for (const auto& octet : octets)
                numeric = numeric && octet.isNotEmpty() && octet.containsOnly("0123456789") && octet.getIntValue() <= 255;
        }
        if (host != "localhost" && !numeric)
            return juce::String::fromUTF8("Usa la dirección IP del equipo con Mixing Station o localhost.");
        return {};
    }

    juce::String configure(Settings next)
    {
        next.address = next.address.trim().trimCharactersAtEnd("/");
        if (auto error = validateAddress(next.address); error.isNotEmpty()) return error;
        stop();
        settings = next;
        if (next.enabled)
        {
            setStatus("Conectando con Mixing Station...");
            if (!startThread())
            {
                settings.enabled = false;
                setStatus("No se pudo iniciar el seguimiento por red.");
                return statusText();
            }
        }
        return {};
    }
    void stop()
    {
        signalThreadShouldExit(); notify();
        std::shared_ptr<juce::WebInputStream> stream;
        { const juce::ScopedLock lock(streamLock); stream = activeStream; }
        if (stream) stream->cancel();
        stopThread(-1);
        pending.store(-1);
        setStatus("Red desactivada");
    }
    const Settings& getSettings() const { return settings; } // message thread only
    juce::String statusText() const { const juce::ScopedLock lock(statusLock); return status; }
    int takeSelectedChannel() { return pending.exchange(-1); }

    static std::optional<int> decodeSelection(const juce::var& response)
    {
        // Mixing Station Desktop 3.2 returns {name, genericName, index}.
        // index is the global zero-based channel index, not a display name.
        if (!response.isObject() || !response.hasProperty("index")) return {};
        auto value = response["index"];
        if (!value.isInt() && !value.isInt64()) return {};
        const auto index = (juce::int64) value;
        if (index < 0 || index >= channelCount) return {};
        return (int) index;
    }

private:
    void setStatus(const juce::String& text) { const juce::ScopedLock lock(statusLock); status = text; }
    std::optional<juce::var> get(const juce::String& path, int& code)
    {
        auto stream = std::make_shared<juce::WebInputStream>(juce::URL(settings.address + path), false);
        stream->withConnectionTimeout(800).withNumRedirectsToFollow(0);
        { const juce::ScopedLock lock(streamLock); activeStream = stream; }
        if (threadShouldExit()) { stream->cancel(); return {}; }
        const bool connected = stream->connect(nullptr);
        code = stream->getStatusCode();
        std::optional<juce::var> result;
        if (connected && code == 200 && !threadShouldExit())
        {
            juce::MemoryBlock bytes;
            stream->readIntoMemoryBlock(bytes, 4097);
            juce::var json;
            if (!threadShouldExit() && bytes.getSize() <= 4096
                && juce::JSON::parse(juce::String::fromUTF8((const char*) bytes.getData(), (int) bytes.getSize()), json).wasOk())
                result = json;
        }
        { const juce::ScopedLock lock(streamLock); activeStream.reset(); }
        return result;
    }
    void run() override
    {
        int previous = -1;
        while (!threadShouldExit())
        {
            int code = 0;
            const auto state = get("/app/state", code);
            if (!state || !state->isObject() || !state->hasProperty("topState"))
            {
                previous = -1; pending.store(-1);
                setStatus(code == 401 || code == 403 ? "Acceso REST rechazado por Mixing Station."
                    : "Sin respuesta REST. Reintentando...");
                wait(1500); continue;
            }
            if ((*state)["topState"].toString() != "connected")
            {
                previous = -1; pending.store(-1);
                setStatus("Mixing Station: esperando una consola conectada.");
                wait(500); continue;
            }
            const auto data = get("/app/ui/selectedChannel", code);
            const auto selected = data ? decodeSelection(*data) : std::optional<int>();
            if (!selected)
            {
                previous = -1; pending.store(-1);
                setStatus(code == 404 ? "La API no ofrece selectedChannel. Revisa Mixing Station."
                    : "Esperando un canal de entrada compatible (1-64).");
            }
            else
            {
                setStatus("Red conectada / canal " + juce::String(*selected + 1));
                if (*selected != previous) { pending.store(*selected); previous = *selected; }
            }
            wait(250);
        }
    }
    Settings settings;
    std::atomic<int> pending { -1 };
    mutable juce::CriticalSection statusLock;
    juce::CriticalSection streamLock;
    juce::String status { "Red desactivada" };
    std::shared_ptr<juce::WebInputStream> activeStream;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MixingStationRemote)
};
