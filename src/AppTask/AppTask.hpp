#pragma once

#include <functional>
#include <string>
#include <windows.h>

namespace AnyFSE::AppTask
{
    // Register handlers at startup, before calling CallHandler().
    void Register(const std::wstring &name, std::function<void()> handler);
    bool IsTask(const char *commandLine);
    bool CallHandler(const char *commandLine);
    DWORD Run(const std::wstring &parameters);

    bool EnableGamingHandheld();
    bool RestoreGamingPC();

    void SystemSetDevMode(bool enable);
}
