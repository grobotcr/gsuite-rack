#include "Routing.h"
#include <iostream>
#include <limits>
#include <cstdlib>

static void require(bool value) { if (!value) { std::cerr << "Routing test failed\n"; std::exit(1); } }
int main()
{
    const float a[] { 0.1f, -0.2f, 0.3f, -0.4f };
    const float* in[] { a, nullptr };
    float buffer[4] {};
    gsuite::copyInput(in, 2, 0, buffer, 4);
    require(buffer[1] == -0.2f && buffer[3] == -0.4f);
    for (int port : { -1, 1, 2, 999 })
    {
        gsuite::copyInput(in, 2, port, buffer, 4);
        for (float v : buffer) require(v == 0);
    }
    float destination[4] {}; float* out[] { destination, nullptr };
    gsuite::sumOutput(out, 2, 0, a, 4); gsuite::sumOutput(out, 2, 0, a, 4);
    require(std::abs(destination[2] - 0.6f) < 0.0001f);
    for (int port : { -1, 1, 2, 999 }) gsuite::sumOutput(out, 2, port, a, 4);
    require(std::abs(destination[2] - 0.6f) < 0.0001f);
    const float invalid[] { std::numeric_limits<float>::quiet_NaN(),
        std::numeric_limits<float>::infinity(), 0, 0 };
    gsuite::sumOutput(out, 2, 0, invalid, 4);
    require(std::isfinite(destination[0]) && std::isfinite(destination[1]));
    gsuite::copyInput(in, 2, 0, buffer, 2);
    require(buffer[0] == a[0] && buffer[1] == a[1]);
    // The sum can clip even if neither individual rack clips.
    const float loud[] { 0.75f, -0.8f, 0.1f, 0.0f };
    std::fill_n(destination, 4, 0.0f);
    gsuite::sumOutput(out, 2, 0, loud, 4); gsuite::sumOutput(out, 2, 0, loud, 4);
    require(std::abs(gsuite::sanitizeAndPeak(destination, 4) - 1.6f) < 0.0001f);
    require(destination[0] == 1.5f); // Meter must not silently limit the audio.
    float bad[] { std::numeric_limits<float>::quiet_NaN(),
        std::numeric_limits<float>::infinity(), -0.6f, 0.5f };
    require(gsuite::sanitizeAndPeak(bad, 4) == 0.6f);
    require(bad[0] == 0 && bad[1] == 0 && bad[2] == -0.6f);
    require(gsuite::sanitizeAndPeak(nullptr, 0) == 0.0f);
    // WING USB 17 and 48 enabled, all earlier ports disabled.
    const auto inputMap = gsuite::makePortMap([](int p) { return p == 16 || p == 47; });
    const auto outputMap = gsuite::makePortMap([](int p) { return p == 3 || p == 47; });
    const float* usbIn[] { a, loud };
    float usb4[4] {}, usb48[4] {};
    float* usbOut[] { usb4, usb48 };
    gsuite::copyInput(usbIn, 2, gsuite::callbackPort(inputMap, 16), buffer, 4);
    gsuite::sumOutput(usbOut, 2, gsuite::callbackPort(outputMap, 47), buffer, 4);
    require(usb4[0] == 0.0f && usb48[0] == a[0]);
    gsuite::copyInput(usbIn, 2, gsuite::callbackPort(inputMap, 47), buffer, 4);
    gsuite::sumOutput(usbOut, 2, gsuite::callbackPort(outputMap, 3), buffer, 4);
    require(usb4[0] == loud[0] && usb48[0] == a[0]);
    for (int p : { -1, 0, 17, 48, 1024 })
        require(gsuite::callbackPort(inputMap, p) == -1);
    std::cout << "Routing tests passed\n";
}