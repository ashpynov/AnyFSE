#pragma once

#include <functional>
#include <string>

namespace AnyFSE::AppElevated
{
    // Register handlers at startup, before calling CallHandler().
    void Register(const std::wstring &name, std::function<void()> handler, bool runAsSystem = false);
    bool IsTask(const char *commandLine);
    bool IsSystemTask(const char *commandLine);
    bool CallHandler(const char *commandLine);

    bool EnableGamingHandheld();
    bool RestoreGamingPC();

    void SystemSetDevMode(bool enable);
}
