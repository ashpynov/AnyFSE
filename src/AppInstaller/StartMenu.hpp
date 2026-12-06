#pragma once

#include <windows.h>
#include <shlobj.h>
#include <wrl/client.h>
#include <filesystem>
#include <stdexcept>
#include "App/Constants.hpp"
#include "Tools/Paths.hpp"

#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "ole32.lib")

namespace AnyFSE::ToolsEx::StartMenu
{
    namespace c = App::Constants;

    inline void Check(HRESULT result)
    {
        if (FAILED(result))
            throw std::runtime_error("AnyFSE Start Menu shortcut error: " + std::to_string(static_cast<unsigned long>(result)));
    }

    inline std::filesystem::path GetShortcutPath()
    {
        wchar_t programsPath[MAX_PATH] = {};
        Check(SHGetFolderPath(nullptr, CSIDL_COMMON_PROGRAMS, nullptr, SHGFP_TYPE_CURRENT, programsPath));
        return std::filesystem::path(programsPath) / c::StartMenuShortcutFile;
    }

    inline void Register()
    {
        struct ComScope
        {
            HRESULT result = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);

            ComScope()
            {
                if (result != RPC_E_CHANGED_MODE)
                    Check(result);
            }

            ~ComScope()
            {
                if (SUCCEEDED(result))
                    CoUninitialize();
            }
        } com;

        Microsoft::WRL::ComPtr<IShellLink> link;
        Check(CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&link)));
        const std::wstring installPath = Paths::GetInstallPath();
        const std::wstring executablePath = (std::filesystem::path(installPath) / c::AnyFseExe).wstring();
        Check(link->SetPath(executablePath.c_str()));
        Check(link->SetWorkingDirectory(installPath.c_str()));
        Check(link->SetIconLocation(executablePath.c_str(), 0));

        Microsoft::WRL::ComPtr<IPersistFile> file;
        Check(link.As(&file));
        const std::filesystem::path shortcutPath = GetShortcutPath();
        std::filesystem::create_directories(shortcutPath.parent_path());
        Check(file->Save(shortcutPath.c_str(), TRUE));
    }

    inline void Remove()
    {
        std::filesystem::remove(GetShortcutPath());
    }
}
