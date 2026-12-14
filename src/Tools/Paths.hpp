#pragma once
#include <filesystem>
#include <string>

namespace AnyFSE::Tools::Paths
{
    namespace fs = std::filesystem;
    // Fixed paths are initialized on first use and remain valid for the module's lifetime.
    const std::wstring &UserId();
    const std::wstring &PackageName();
    const std::wstring &PackageFamilyName();
    const std::wstring &HomeAppPackageFamilyName();
    const std::wstring &AppUserModelId();

    const fs::path &UserTempPath();
    const fs::path &AllyProfileRootPath();
    const fs::path &AppDataPath();
    const fs::path &PackagePath();
    const fs::path &ConfigPath();
    const fs::path &LogsPath();
    const fs::path &TempPath();
    const fs::path &DumpsPath();
    const fs::path &SplashDefaultPath();
    const fs::path &ExeFileName();
    const fs::path &ExePath();
    const fs::path &InstallPath();
    const fs::path &HomeAppPath();
    const fs::path &AppPath();
    const fs::path &DataPath();
}

namespace Paths = AnyFSE::Tools::Paths;
