#pragma once

#include <windows.h>
#include <shlobj.h>
#include <propkey.h>
#include <propvarutil.h>
#include <filesystem>
#include <exception>
#include "App/Constants.hpp"
#include "Logging/LogManager.hpp"
#include "Tools/Com.hpp"
#include "Tools/Paths.hpp"

#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "propsys.lib")

namespace AnyFSE::ToolsEx::StartMenu
{
    namespace c = App::Constants;
    inline Logger log = LogManager::GetLogger("StartMenu");

    inline std::filesystem::path GetShortcutPath()
    {
        wchar_t programsPath[MAX_PATH] = {};
        TRY(SHGetFolderPath(nullptr, CSIDL_COMMON_PROGRAMS, nullptr, SHGFP_TYPE_CURRENT, programsPath));
        return std::filesystem::path(programsPath) / c::StartMenuShortcutFile;
    }

    inline void Register()
    {
        HRESULT comResult = E_FAIL;
        IShellLink* link = nullptr;
        IPropertyStore* properties = nullptr;
        IPersistFile* file = nullptr;
        PROPVARIANT appId = {};
        const std::wstring installPath = Paths::GetInstallPath();
        const std::wstring executablePath = (std::filesystem::path(installPath) / c::AnyFseExe).wstring();
        std::filesystem::path shortcutPath;

        try
        {
            comResult = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
            if (comResult != RPC_E_CHANGED_MODE)
                TRY(comResult);
            TRY(CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&link)));
            TRY(link->SetPath(executablePath.c_str()));
            TRY(link->SetWorkingDirectory(installPath.c_str()));
            TRY(link->SetIconLocation(executablePath.c_str(), 0));
            TRY(link->QueryInterface(IID_PPV_ARGS(&properties)));
            TRY(InitPropVariantFromString(c::AppUserModelId, &appId));
            TRY(properties->SetValue(PKEY_AppUserModel_ID, appId));
            TRY(properties->Commit());
            TRY(link->QueryInterface(IID_PPV_ARGS(&file)));
            shortcutPath = GetShortcutPath();
            std::filesystem::create_directories(shortcutPath.parent_path());
            TRY(file->Save(shortcutPath.c_str(), TRUE));
        }
        catch (const std::exception& error)
        {
            log.Error(error, "Cannot register Start Menu shortcut");
        }

        PropVariantClear(&appId);
        FREE(file);
        FREE(properties);
        FREE(link);
        UNITIALIZE(comResult);
    }

    inline void Remove()
    {
        std::filesystem::remove(GetShortcutPath());
    }
}
