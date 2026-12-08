#pragma once

#include <windows.h>
#include "Elevated.hpp"

namespace AnyFSE::Tools
{
    class DevMode
    {
    public:
        DevMode() : m_wasEnabled(!Elevated::SetDevMode(true)) {}
        ~DevMode()
        {
            const DWORD error = GetLastError();
            Elevated::SetDevMode(m_wasEnabled);
            SetLastError(error);
        }
        DevMode(const DevMode &) = delete;
        DevMode &operator=(const DevMode &) = delete;
    private:
        bool m_wasEnabled;
    };
}
