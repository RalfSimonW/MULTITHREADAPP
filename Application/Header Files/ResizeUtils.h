#pragma once

#include <Windows.h>
#include <cstdint>

namespace ResizeUtils
{
    inline void UnpackSize(
        uint64_t packed,
        UINT& width,
        UINT& height)
    {
        width = static_cast<UINT>(packed >> 32);
        height = static_cast<UINT>(packed & 0xFFFFFFFFu);
    }

    // Pack width and height into one atomic 64-bit value.
    inline std::uint64_t PackSize(UINT width, UINT height)
    {
        return (static_cast<std::uint64_t>(width) << 32) |
            static_cast<std::uint64_t>(height);
    }

}
