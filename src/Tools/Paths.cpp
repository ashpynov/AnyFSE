#pragma once

#include <string>
#include <windows.h>
#include <filesystem>
#include "Paths.hpp"
#include "App/Constants.hpp"

namespace AnyFSE::Tools::Paths
{
    namespace c = AnyFSE::App::Constants;
    namespace fs = std::filesystem;

    std::wstring ExpandPath(const std::wstring &path)
    {
        wchar_t expanded[MAX_PATH] = {};
        ExpandEnvironmentStrings(path.c_str(), expanded, MAX_PATH);
        return expanded;
    }

    std::wstring GetAppLocalPath()
    {
        return (fs::path(GetAppPath()) / c::AppLocalStateDirectory).wstring();
    }

    std::wstring GetAppLocalCachePath()
    {
        return (fs::path(GetAppPath()) / c::AppLocalCacheDirectory).wstring();
    }

    std::wstring GetAppTempPath()
    {
        return (fs::path(GetAppPath()) / c::AppTempStateDirectory).wstring();
    }

    std::wstring GetConfigPath()
    {
        // All launcher identities share the original AnyFSE configuration directory.
        return GetAppLocalPath();
    }

    std::wstring GetLogsPath()
    {
        return (fs::path(GetAppLocalCachePath()) / L"logs").wstring();
    }

    std::wstring GetTempPath()
    {
        return GetAppTempPath();
    }

    std::wstring GetDumpsPath()
    {
        return (fs::path(GetAppTempPath()) / L"dumps").wstring();
    }

    std::wstring GetSplashDefaultPath()
    {
        return (fs::path(GetDataPath()) / L"splash").wstring();
    }

    std::wstring GetExeFileName()
    {
        wchar_t path[MAX_PATH] = {};
        ::GetModuleFileNameW(NULL, path, MAX_PATH);
        return path;
    }

    std::wstring GetExePath()
    {
        return fs::path(GetExeFileName()).parent_path().wstring();
    }

    std::wstring GetDataPath()
    {
        return ExpandPath(c::DataRootPath);
    }

    std::wstring GetInstallPath()
    {
        return ExpandPath(c::InstallRootPath);
    }

    std::wstring GetAppPath()
    {
        return (fs::path(ExpandPath(c::PackagesRootPath)) / c::PackageFamilyName).wstring();
    }

    std::wstring GetHomeAppPath()
    {
        return (fs::path(GetAppLocalPath()) / c::HomeAppDirectory).wstring();
    }
}
