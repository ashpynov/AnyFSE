#pragma once

#include <functional>
#include <string>
#include <windows.h>

namespace AnyFSE::App::Task
{
    inline constexpr wchar_t TaskPlaceholder[] = L"$(Arg0)";
    inline constexpr wchar_t EventPlaceholder[] = L"$(Arg1)";

    // Register handlers at startup, before calling CallHandler().
    void Register(const std::wstring &name, std::function<HRESULT()> handler);
    bool IsTask();
    HRESULT CallHandler();
    HRESULT Run();

    HRESULT RegisterDialog();
    HRESULT RegisterSilent();
    HRESULT CountInstallations();
    HRESULT HasRegistration();
    HRESULT StartBackground();
    HRESULT StartLauncher();
    HRESULT StartStartupApps();
    HRESULT EnableDevMode();
    HRESULT DisableDevMode();
    HRESULT EnableInjector();
    HRESULT DisableInjector();

    HRESULT EnableGamingHandheld();
    HRESULT RestoreGamingPC();

}

namespace Task = AnyFSE::App::Task;
