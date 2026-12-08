#pragma once
#include <string>

namespace AnyFSE::Tools::Paths
{
    std::wstring ExpandPath(const std::wstring &path);
    std::wstring GetUserTempPath();
    const std::wstring &GetUserId();
    std::wstring GetPackageName();
    std::wstring GetPackageFamilyName();
    std::wstring GetAppUserModelId();
    std::wstring GetBaseAppPath();
    std::wstring GetConfigPath();
    std::wstring GetLogsPath();
    std::wstring GetTempPath();
    std::wstring GetDumpsPath();
    std::wstring GetSplashDefaultPath();
    std::wstring GetExeFileName();
    std::wstring GetExePath();
    std::wstring GetInstallPath();
    std::wstring GetHomeAppPath();

    std::wstring GetAppPath();
    std::wstring GetDataPath();
}

namespace Paths = AnyFSE::Tools::Paths;
