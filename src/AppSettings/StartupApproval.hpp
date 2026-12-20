#pragma once

#include <algorithm>
#include <cwchar>
#include "Configuration/Config.hpp"
#include "Configuration/EscalationProtection.hpp"

namespace AnyFSE::App::AppSettings::Settings
{
    struct StartupApproval
    {
        std::list<Configuration::StartupApp> apps;

        void Load()
        {
            apps = EscalationProtection::GetApprovedStartupApps();
        }

        bool Required(const Configuration::StartupApp &current) const
        {
            return current.Enabled && current.AsAdmin
                && std::none_of(apps.begin(), apps.end(), [&current](const Configuration::StartupApp &app)
                {
                    return app.Enabled && app.AsAdmin
                        && _wcsicmp(app.Path.c_str(), current.Path.c_str()) == 0
                        && _wcsicmp(app.Args.c_str(), current.Args.c_str()) == 0;
                });
        }

        void Revert(Configuration::StartupApp &current) const
        {
            if (Required(current)) current.AsAdmin = false;
        }
    };
}
