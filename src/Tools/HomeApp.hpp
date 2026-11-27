#pragma once

#include <string>

namespace AnyFSE::Configuration { struct LauncherConfig; }

namespace AnyFSE::Tools::HomeApp
{
    bool IsAnyFSE(const std::wstring &appUserModelId);
    void Register(const Configuration::LauncherConfig &launcher);
}

namespace HomeApp = AnyFSE::Tools::HomeApp;
