#pragma once

#include "gui_profile.h"
#include "../vendor/tesmio_api.h"

namespace wrsr::detail {
inline bool imageMatches(const TsmHost* host, void* module, unsigned timestamp, unsigned imageSize)
{
    const auto* image = static_cast<const unsigned char*>(module);
    if (!image || !host->readablePtr(image, 0x40)) return false;
    const auto pe = *reinterpret_cast<const unsigned*>(image + 0x3c);
    if (pe < 0x40 || pe > 0x1000 || !host->readablePtr(image + pe, 0x54)) return false;
    return *reinterpret_cast<const unsigned*>(image + pe) == 0x4550 &&
        *reinterpret_cast<const unsigned*>(image + pe + 8) == timestamp &&
        *reinterpret_cast<const unsigned*>(image + pe + 0x50) == imageSize;
}

inline bool profileMatches(const TsmHost* host)
{
    return host->exeSize == wrsr_profile::image_size &&
        imageMatches(host, host->exeBase, wrsr_profile::timestamp, wrsr_profile::image_size) &&
        imageMatches(host, host->engineModule, wrsr_profile::engine_timestamp, wrsr_profile::engine_image_size);
}

template<size_t N>
inline bool guardsMatch(const TsmHost* host, const void* module, unsigned imageSize,
                        const wrsr_profile::CodeGuard (&guards)[N])
{
    const auto* image = static_cast<const unsigned char*>(module);
    for (const auto& guard : guards) {
        if (guard.rva > imageSize || guard.size > imageSize - guard.rva) return false;
        const auto* address = image + guard.rva;
        if (!host->readablePtr(address, guard.size)) return false;
        for (unsigned i = 0; i < guard.size; ++i) {
            if (address[i] == guard.bytes[i]) continue;
            host->log("wrsr.gui  executable guard %s changed", guard.name);
            return false;
        }
    }
    return true;
}
} // namespace wrsr::detail
