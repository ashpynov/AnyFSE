#pragma once

#include <windows.h>
#include <string>
#include "Config.hpp"

namespace AnyFSE::Configuration::EscalationProtection
{
    enum class Action { None, Revoke, Approve };

    Action GetRequiredAction();
    LauncherConfig GetApprovedLauncher();
    std::list<StartupApp> GetApprovedStartupApps();
    bool Save(HWND owner, Action action);
    DWORD SaveRequest();
    HRESULT Revoke();
    DWORD Start(const std::wstring &path, const std::wstring &arguments, bool launcher);
}

namespace EscalationProtection = AnyFSE::Configuration::EscalationProtection;
