#pragma once
#include <filesystem>
#include <string>

namespace AnyFSE::Tools::Paths
{
    std::filesystem::path ExpandPath(const std::wstring &path);
    // Fixed paths are initialized on first use and remain valid for the module's lifetime.
    const std::filesystem::path &UserTempPath();
    const std::wstring &UserId();
    std::wstring PackageName();
    std::wstring PackageFamilyName();
    std::wstring AppUserModelId();
    const std::filesystem::path &PackagePath();
    const std::filesystem::path &ConfigPath();
    const std::filesystem::path &LogsPath();
    const std::filesystem::path &TempPath();
    const std::filesystem::path &DumpsPath();
    const std::filesystem::path &SplashDefaultPath();
    const std::filesystem::path &ExeFileName();
    const std::filesystem::path &ExePath();
    const std::filesystem::path &InstallPath();
    const std::filesystem::path &HomeAppPath();

    const std::filesystem::path &AppPath();
    const std::filesystem::path &DataPath();
}

namespace Paths = AnyFSE::Tools::Paths;
