#pragma once

namespace AnyFSE::Tools::Elevated
{
    bool StartLauncher();
    bool LaunchStartupApps();
    bool StartBackground();
    bool EnableGamingHandheld();
    bool RestoreGamingPC();
    bool SetDevMode(bool enable);
}

namespace Elevated = AnyFSE::Tools::Elevated;
