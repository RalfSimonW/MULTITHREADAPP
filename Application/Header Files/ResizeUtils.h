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
}
