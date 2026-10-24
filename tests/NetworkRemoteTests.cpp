#include "MixingStationRemote.h"
#include <chrono>
#include <functional>
#include <iostream>
#include <stdexcept>

static void require(bool condition, const char* message)
{
    if (!condition) throw std::runtime_error(message);
}

// A real HTTP peer validates the transport and reconnect behavior without a mixer.
class FakeMixingStation final : private juce::Thread
{
public:
    FakeMixingStation() : juce::Thread("Mixing Station test peer")
    {
        require(listener.createListener(0, "127.0.0.1"), "cannot bind test listener");
        port = listener.getBoundPort(); startThread();
    }
    ~FakeMixingStation() override { signalThreadShouldExit(); listener.close(); stopThread(-1); }
    int port = 0;
    std::atomic<int> index { 0 }, mode { 0 }, requests { 0 }, unexpected { 0 };
private:
    void run() override
    {
        while (!threadShouldExit())
        {
            if (listener.waitUntilReady(true, 100) <= 0) continue;
            std::unique_ptr<juce::StreamingSocket> client(listener.waitForNextConnection());
            if (!client) continue;
            juce::String header;
            while (!threadShouldExit() && !header.contains("\r\n\r\n") && header.length() < 4096)
            {
                if (client->waitUntilReady(true, 500) <= 0) break;
                char bytes[1024]; const int n = client->read(bytes, sizeof(bytes), false);
                if (n <= 0) break;
                header += juce::String::fromUTF8(bytes, n);
            }
            ++requests;
            juce::String body;
            int code = 200;
            const int current = mode.load();
            if (current == 2) { code = 503; body = "{}"; }
            else if (header.startsWith("GET /app/state HTTP/"))
                body = current == 1 ? "{\"state\":\"idle\",\"topState\":\"idle\"}"
                                    : "{\"state\":\"connected\",\"topState\":\"connected\"}";
            else if (header.startsWith("GET /app/ui/selectedChannel HTTP/"))
                body = current == 3 ? "{\"index\":\"bad\"}"
                    : "{\"name\":\"Channel\",\"genericName\":\"CH\",\"index\":" + juce::String(index.load()) + "}";
            else { ++unexpected; code = 404; body = "{}"; }
            const auto response = "HTTP/1.1 " + juce::String(code) + " Test\r\nContent-Type: application/json\r\nConnection: close\r\nContent-Length: "
                                + juce::String(body.getNumBytesAsUTF8()) + "\r\n\r\n" + body;
            const auto* bytes = response.toRawUTF8();
            int remaining = (int) response.getNumBytesAsUTF8();
            while (remaining > 0)
            {
                const int n = client->write(bytes, remaining);
                if (n <= 0) break;
                bytes += n; remaining -= n;
            }
        }
    }
    juce::StreamingSocket listener;
};

static bool until(const std::function<bool()>& predicate, int timeoutMs = 5000)
{
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(timeoutMs);
    while (std::chrono::steady_clock::now() < deadline)
    {
        if (predicate()) return true;
        juce::Thread::sleep(20);
    }
    return false;
}

int main()
{
    try
    {
        auto parse = [](const char* json) { return MixingStationRemote::decodeSelection(juce::JSON::parse(json)); };
        require(parse("{\"index\":0}") == 0, "first channel must use zero-based index");
        require(parse("{\"index\":31}") == 31, "channel 32 decoding failed");
        require(parse("{\"index\":63}") == 63, "channel 64 decoding failed");
        for (const auto* invalid : { "null", "{}", "0", "{\"index\":true}", "{\"index\":-1}",
                                    "{\"index\":64}", "{\"index\":0.5}", "{\"index\":\"1\"}", "{\"index\":4294967296}" })
            require(!parse(invalid), "invalid selection must not select a rack");
        require(MixingStationRemote::validateAddress("http://127.0.0.1:8080").isEmpty(), "loopback address rejected");
        require(MixingStationRemote::validateAddress("http://192.168.1.20:8080").isEmpty(), "LAN address rejected");
        for (const auto* invalid : { "https://127.0.0.1:8080", "http://user:pass@127.0.0.1", "http://example.org:8080", "http://127.0.0.1/path", "http://999.0.0.1" })
            require(MixingStationRemote::validateAddress(invalid).isNotEmpty(), "unsafe/invalid endpoint accepted");

        FakeMixingStation peer;
        MixingStationRemote remote;
        MixingStationRemote::Settings settings;
        settings.enabled = true; settings.address = "http://127.0.0.1:" + juce::String(peer.port);
        settings.racks[0] = 17;
        require(remote.configure(settings).isEmpty(), "network configuration failed");
        const bool arrived = until([&] { return remote.takeSelectedChannel() == 0; });
        if (!arrived) std::cerr << remote.statusText() << " / requests=" << peer.requests << " / unexpected=" << peer.unexpected << '\n';
        require(arrived, "initial selection did not arrive");
        require(remote.getSettings().racks[0] == 17, "custom assignment lost");
        juce::Thread::sleep(650);
        require(remote.takeSelectedChannel() == -1, "same channel must not reopen plugins every poll");
        peer.index = 31;
        require(until([&] { return remote.takeSelectedChannel() == 31; }), "bank 17-32 selection did not arrive");
        peer.mode = 1;
        require(until([&] { return remote.statusText().contains("esperando una consola"); }), "mixer disconnection not reported");
        require(remote.takeSelectedChannel() == -1, "disconnected mixer produced selection");
        peer.mode = 0;
        require(until([&] { return remote.takeSelectedChannel() == 31; }), "same-channel reconnect not detected");
        peer.mode = 2;
        require(until([&] { return remote.statusText().contains("Reintentando"); }), "HTTP failure not reported");
        peer.mode = 0; peer.index = 7;
        require(until([&] { return remote.takeSelectedChannel() == 7; }), "HTTP recovery failed");
        peer.mode = 3;
        require(until([&] { return remote.statusText().contains("compatible"); }), "invalid payload not reported");
        require(remote.takeSelectedChannel() == -1, "invalid payload selected channel zero");
        const auto start = std::chrono::steady_clock::now();
        remote.stop();
        require(std::chrono::steady_clock::now() - start < std::chrono::seconds(3), "shutdown blocked");
        require(remote.takeSelectedChannel() == -1, "stale selection after stop");
        require(peer.unexpected == 0, "client sent unsupported request or wrote to console");
        std::cout << "Network follow-select passed: HTTP, decode, mapping, duplicate suppression, disconnect, reconnect, shutdown.\n";
        return 0;
    }
    catch (const std::exception& e) { std::cerr << e.what() << '\n'; return 1; }
}
