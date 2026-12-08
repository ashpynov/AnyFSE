#pragma once

namespace AnyFSE::Tools::Elevated
{
    bool StartLauncher();
    bool LaunchStartupApps();
    bool StartHidListener();
    bool EnableGamingHandheld();
    bool RestoreGamingPC();
    bool SetDevMode(bool enable);
}

namespace Elevated = AnyFSE::Tools::Elevated;
