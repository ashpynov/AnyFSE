#pragma once

#include <string_view>

namespace AnyFSE::Installer
{
    enum class InstallMode { Install, Update, RegisterOnly };

    constexpr InstallMode SelectInstallMode(bool isRegistered, bool hasSystemHelperTask, bool autoUpdate,
        std::wstring_view installedVersion, std::wstring_view installerVersion)
    {
        const bool sameVersion = !installedVersion.empty() && installedVersion == installerVersion;
        if (!isRegistered && hasSystemHelperTask && sameVersion)
            return InstallMode::RegisterOnly;
        return autoUpdate || isRegistered || hasSystemHelperTask ? InstallMode::Update : InstallMode::Install;
    }
}
