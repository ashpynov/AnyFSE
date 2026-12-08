#pragma once

#include <functional>
#include <string>
#include <windows.h>

namespace AnyFSE::Tools::Elevated
{
    // Register handlers at startup, before calling CallHandler().
    void Register(const std::wstring &name, std::function<void()> handler, bool runAsSystem = false);
    bool IsTask(const char *commandLine);
    bool IsSystemTask(const char *commandLine);
    bool CallHandler(const char *commandLine);
    // Waits for this call's completion event; timeout includes queue time. Handler errors are logged by the task.
    bool Call(const std::wstring &name, bool runAsSystem = false, DWORD timeout = 10000);
    bool ElevatedStartupApps();
}

namespace Elevated = AnyFSE::Tools::Elevated;
