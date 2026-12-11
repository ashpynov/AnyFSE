#pragma once

#include <functional>
#include <string>
#include <windows.h>

namespace AnyFSE::AppTask
{
    // Register handlers at startup, before calling CallHandler().
    void Register(const std::wstring &name, std::function<HRESULT()> handler);
    bool IsTask(const char *commandLine);
    HRESULT CallHandler(const char *commandLine);
    HRESULT Run(const std::wstring &parameters);

    HRESULT RegisterDialog();
    HRESULT RegisterSilent();
    HRESULT HasRegistration();
    HRESULT StartBackground();
    HRESULT StartLauncher();
    HRESULT StartStartupApps();
    HRESULT EnableDevMode();
    HRESULT DisableDevMode();

    HRESULT EnableGamingHandheld();
    HRESULT RestoreGamingPC();

}
