#pragma once

#include <windows.h>
#include "Elevated.hpp"

namespace AnyFSE::Tools
{
    class DevModeScope
    {
    public:
        DevModeScope() : m_wasEnabled(!Elevated::SetDevMode(true)) {}
        ~DevModeScope()
        {
            const DWORD error = GetLastError();
            Elevated::SetDevMode(m_wasEnabled);
            SetLastError(error);
        }
        DevModeScope(const DevModeScope &) = delete;
        DevModeScope &operator=(const DevModeScope &) = delete;
    private:
        bool m_wasEnabled;
    };
}
