#pragma once
#include <algorithm>
#include <array>
#include <cmath>

namespace gsuite
{
// Channel numbers are zero based physical device indices; -1 means disconnected.
using PortMap = std::array<int, 1024>;

template <typename IsActive>
PortMap makePortMap(IsActive isActive)
{
    PortMap map {};
    int callbackIndex = 0;
    for (int port = 0; port < (int) map.size(); ++port)
        map[(size_t) port] = isActive(port) ? callbackIndex++ : -1;
    return map;
}

inline int callbackPort(const PortMap& map, int physicalPort)
{
    return physicalPort >= 0 && physicalPort < (int) map.size() ? map[(size_t) physicalPort] : -1;
}

inline void copyInput(const float* const* in, int count, int port, float* dest, int n)
{
    if (port >= 0 && port < count && in[port] != nullptr)
        std::copy_n(in[port], n, dest);
    else
        std::fill_n(dest, n, 0.0f);
}
inline void sumOutput(float* const* out, int count, int port, const float* src, int n)
{
    if (port >= 0 && port < count && out[port] != nullptr)
        for (int i = 0; i < n; ++i)
            out[port][i] += std::isfinite(src[i]) ? src[i] : 0.0f;
}

// Observe the actual combined output, including multiple racks sharing a port.
// This is a meter/invalid-value guard, not a limiter.
inline float sanitizeAndPeak(float* samples, int n)
{
    float peak = 0.0f;
    for (int i = 0; i < n; ++i)
    {
        if (!std::isfinite(samples[i])) samples[i] = 0.0f;
        peak = std::max(peak, std::abs(samples[i]));
    }
    return peak;
}
}