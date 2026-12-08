#pragma once
#include <windows.h>

namespace AnyFSE::Tools::Elevated
{
    bool StartLauncher();
    bool LaunchStartupApps();
    bool StartBackground();
    bool EnableGamingHandheld();
    bool RestoreGamingPC();
    bool SetDevMode(bool enable);
    bool SetInjectorEnabled(bool enable);
    HRESULT CountInstallations();
    HRESULT HasRegistration();
    HRESULT RegisterDialog();
    HRESULT RegisterSilent();
}

namespace Elevated = AnyFSE::Tools::Elevated;
