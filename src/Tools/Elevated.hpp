#pragma once
#include <windows.h>

namespace AnyFSE::Tools::Elevated
{
    bool StartLauncher();
    bool RevokeEscalated();
    bool LaunchStartupApps();
    bool StartBackground();
    bool EnableGamingHandheld();
    bool RestoreGamingPC();
    bool SetDevMode(bool enable);
    bool SetInjectorEnabled(bool enable);
    HRESULT HasRegistration();
    HRESULT RegisterDialog();
    HRESULT RegisterSilent();
    HRESULT CleanupShared();
}

namespace Elevated = AnyFSE::Tools::Elevated;
