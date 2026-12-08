#pragma once

#include <windows.h>

namespace ACSEFilter::Config
{

    inline constexpr DWORD kAtkWmiIoControlCode = 0x0022240C;
    inline constexpr DWORD kAtkDevsMethod = 0x53564544;
    inline constexpr DWORD kAtkHidEventDeviceId = 0x00100021;

    enum SuppressionOption : DWORD
    {
        ARMOURY_CRATE = 1u << 0,
        LIBRARY = 1u << 1,
        COMMAND_CENTER = 1u << 2,
        MAPPING_SHOW = 1u << 3,
        MAPPING_HIDE = 1u << 4
    };

    inline constexpr DWORD AllSuppressionOptions =
        ARMOURY_CRATE | LIBRARY | COMMAND_CENTER | MAPPING_SHOW | MAPPING_HIDE;

    inline DWORD SuppressionOptionForButton(DWORD buttonCode)
    {
        switch (buttonCode)
        {
        case 0x38: return ARMOURY_CRATE;
        case 0x93: return LIBRARY;
        case 0xA6: return COMMAND_CENTER;
        case 0xA7: return MAPPING_SHOW;
        case 0xA8: return MAPPING_HIDE;
        default: return 0;
        }
    }

} // namespace ACSEFilter::Config
