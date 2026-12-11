#pragma once

#include <string_view>

namespace AnyFSE::Installer
{
    enum class InstallMode { Install, Update, RegisterOnly };

    constexpr bool HasMatchingInstallation(bool installed, std::wstring_view installedVersion, std::wstring_view installerVersion)
    {
        return installed && !installedVersion.empty() && installedVersion == installerVersion;
    }

    constexpr InstallMode SelectInstallMode(bool hasProfile, bool installed, bool autoUpdate,
        std::wstring_view installedVersion, std::wstring_view installerVersion)
    {
        if (!hasProfile && HasMatchingInstallation(installed, installedVersion, installerVersion))
            return InstallMode::RegisterOnly;
        return autoUpdate || hasProfile || installed ? InstallMode::Update : InstallMode::Install;
    }
}
