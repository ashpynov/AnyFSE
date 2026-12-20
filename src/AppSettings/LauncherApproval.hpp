#pragma once

#include <cwchar>
#include "Configuration/Config.hpp"
#include "Configuration/EscalationProtection.hpp"

namespace AnyFSE::App::AppSettings::Settings
{
    struct LauncherApproval
    {
        bool asAdmin = false;
        Configuration::LauncherConfig launcher;

        void Load()
        {
            launcher = EscalationProtection::GetApprovedLauncher();
            asAdmin = !launcher.StartCommand.empty();
        }

        bool LauncherChanged(const Configuration::LauncherConfig &current) const
        {
            return _wcsicmp(launcher.StartCommand.c_str(), current.StartCommand.c_str()) != 0
                || _wcsicmp(launcher.StartArg.c_str(), current.StartArg.c_str()) != 0;
        }

        bool Required(bool currentAsAdmin, const Configuration::LauncherConfig &current) const
        {
            return currentAsAdmin && (!asAdmin || LauncherChanged(current));
        }

        void Revert(bool &currentAsAdmin, Configuration::LauncherConfig &current) const
        {
            if (!asAdmin && currentAsAdmin)
                currentAsAdmin = asAdmin;
            else if (LauncherChanged(current))
                current = launcher;
        }
    };
}
