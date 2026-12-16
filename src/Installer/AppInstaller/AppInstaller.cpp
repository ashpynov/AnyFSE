// MIT License
//
// Copyright (c) 2025 Artem Shpynov
//
// Permission is hereby granted, free of charge, to any person obtaining a copy
// of this software and associated documentation files (the "Software"), to deal
// in the Software without restriction, including without limitation the rights
// to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
// copies of the Software, and to permit persons to whom the Software is
// furnished to do so, subject to the following conditions:
//
// The above copyright notice and this permission notice shall be included in all
// copies or substantial portions of the Software.
//
// THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
// IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
// FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
// AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
// LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
// OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
// SOFTWARE.
//

#include <windows.h>
#include <sddl.h>
#include "Tools/Com.hpp"
#include "App/Constants.hpp"
#include "Zip.hpp"
#ifndef OFFLINE_INSTALLER
#include <urlmon.h>
#include "Tools/Unicode.hpp"
#pragma comment(lib, "urlmon.lib")
#endif
#include <shellapi.h>
#include <string>
#include <filesystem>

#include "AppInstaller.hpp"
#include "Installer/Constants.hpp"
#include "Tools/Elevated.hpp"
#include "Tools/Registry.hpp"
#include "Options/Options.hpp"
#include "Installer/Admin.hpp"
#include "Logging/LogManager.hpp"
#include "Tools/Process.hpp"
#include "Tools/Paths.hpp"
#include "Tools/Packages.hpp"
#include "App/GamingExperience.hpp"

#pragma comment(lib, "delayimp.lib")
#pragma comment(lib, "Shell32.lib")
#pragma comment(lib, "Ole32.lib")
#pragma comment(lib, "ComCtl32.lib")
#pragma comment(lib, "Advapi32.lib")
#pragma comment(lib, "gdi32.lib")


#pragma comment(linker, "\"/manifestdependency:type='win32' \
name='Microsoft.Windows.Common-Controls' version='6.0.0.0' \
processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")

int WINAPI wWinMain(HINSTANCE, HINSTANCE, LPWSTR lpCmdLine, int)
{
    opt::Parse(lpCmdLine ? lpCmdLine : L"");

    return AnyFSE::Installer::AppInstaller().Main(lpCmdLine);
}
namespace AnyFSE::Installer
{
    namespace fs = std::filesystem;
    namespace
    {
        Logger log = LogManager::GetLogger("Installer");
        constexpr wchar_t TempFolder[] = L"Temp";
        constexpr wchar_t PayloadPrefix[] = L"AnyFSE-";
        constexpr wchar_t PayloadSecurity[] = L"O:BAD:P(A;OICI;FA;;;BA)(A;OICI;FA;;;SY)";

        // The elevated installer executes code from this directory. Never reuse a user-controlled staging path.
        class PayloadDirectory
        {
        public:
            PayloadDirectory()
            {
                GUID id{};
                wchar_t guid[40]{};
                wchar_t windows[MAX_PATH]{};
                PSECURITY_DESCRIPTOR descriptor = nullptr;
                SECURITY_ATTRIBUTES security{sizeof(security), nullptr, FALSE};

                TRY(CoCreateGuid(&id));
                const UINT length = GetSystemWindowsDirectory(windows, MAX_PATH);
                if (!length || length >= MAX_PATH || !StringFromGUID2(id, guid, (int)std::size(guid)))
                    throw std::runtime_error("Cannot determine temporary directory");
                path = fs::path(windows) / TempFolder / (std::wstring(PayloadPrefix) + guid);
                if (!ConvertStringSecurityDescriptorToSecurityDescriptor(PayloadSecurity, SDDL_REVISION_1, &descriptor, nullptr))
                    throw Logger::APIError(GetLastError());
                security.lpSecurityDescriptor = descriptor;
                const DWORD error = CreateDirectory(path.c_str(), &security) ? ERROR_SUCCESS : GetLastError();
                LocalFree(descriptor);
                if (error != ERROR_SUCCESS)
                    throw Logger::APIError(error);
            }

            PayloadDirectory(const PayloadDirectory&) = delete;
            PayloadDirectory& operator=(const PayloadDirectory&) = delete;
            ~PayloadDirectory()
            {
                std::error_code error;
                fs::remove_all(path, error);
                if (error)
                    log.Error("Cannot remove temporary directory %ls: %d", path.c_str(), error.value());
            }

            fs::path path;
        };

        void ShowStartupError(DWORD error)
        {
            if (opt::Silent())
                return;
            wchar_t message[512]{};
            if (!FormatMessage(FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS, nullptr, error, 0, message, (DWORD)std::size(message), nullptr))
                FormatMessage(FORMAT_MESSAGE_FROM_SYSTEM, nullptr, ERROR_INSTALL_FAILURE, 0, message, (DWORD)std::size(message), nullptr);
            MessageBox(nullptr, message, TEXT(VER_PRODUCT_NAME), MB_OK | MB_ICONERROR);
        }
    }

    int AppInstaller::Main(const wchar_t *arguments)
    {
        try
        {
            namespace c = App::Constants;
            namespace w = AnyFSE::Wizzard;
            const bool elevated = Admin::IsRunningAsAdministrator();
            const std::wstring installedVersion = Registry::ReadString(Constants::UninstallAnyFseRegKey, L"DisplayVersion");
            const bool installed = std::filesystem::is_regular_file(Paths::InstallPath() / c::AnyFseExe);
            const InstallMode mode = SelectInstallMode(false, installed, opt::Update(), installedVersion);
            if (mode == InstallMode::RegisterOnly)
            {
                const HRESULT registration = elevated ? Elevated::HasRegistration()
                    : (Packages::IsPackageInstalled(Paths::PackageFamilyName()) ? S_OK : S_FALSE);
                if (FAILED(registration))
                {
                    log.Error("Cannot check user registration: 0x%08lX", (unsigned long)registration);
                }
                if (registration == S_FALSE)
                {
                    if (!elevated)
                    {
                        const DWORD result = Process::StartProcess(Paths::InstallPath() / c::AnyFseExe,
                            opt::Silent() ? c::RegisterSilentArguments : c::RegisterArgument, opt::Silent());
                        if (result == ERROR_SUCCESS && opt::Silent()) Elevated::StartBackground();
                        return (int)result;
                    }
                    const HRESULT result = opt::Silent() ? Elevated::RegisterSilent() : Elevated::RegisterDialog();
                    if (result == S_OK && opt::Silent()) Elevated::StartBackground();
                    return FAILED(result) ? 1 : 0;
                }
            }
            if (!elevated) return RestartElevated(arguments) ? 0 : 1;

            if (opt::Silent() && !GamingExperience::ApiIsAvailable)
                return 1;

            const PayloadDirectory payload;
#ifdef OFFLINE_INSTALLER
            ExtractEmbeddedZip(payload.path.native());
#else
            DownloadFiles(payload.path.native());
#endif
            if (!fs::is_regular_file(payload.path / c::AnyFseExe) || !fs::is_regular_file(payload.path / c::AnyFseUiDll))
                throw std::runtime_error("Incomplete installation archive");

            if (opt::Silent())
                return OnInstall(payload.path, [](bool, const std::wstring&) {}) ? 0 : 1;

            const w::WizzardId id = mode == InstallMode::Install ? w::WizzardId::Install : w::WizzardId::Update;
            const HRESULT result = w::ShowWizzard(payload.path, id, [&](w::WizzardStage stage, const w::StatusCallback& setStatus)
            {
                if (stage != w::WizzardStage::InstallAll)
                    return E_INVALIDARG;
                return OnInstall(payload.path, setStatus) ? S_OK : w::E_INSTALATION_ERROR;
            });
            if (FAILED(result) && result != w::E_INSTALATION_ERROR)
            {
                log.Error("Cannot start installer dialog: 0x%08lX", (unsigned long)result);
                ShowStartupError(HRESULT_FACILITY(result) == FACILITY_WIN32 ? HRESULT_CODE(result) : ERROR_INSTALL_FAILURE);
            }
            return result == S_OK ? IDOK : result == S_FALSE ? IDCANCEL : ERROR_INSTALL_FAILURE;
        }
        catch (const std::exception &error)
        {
            log.Error(error, "Installer startup failed");
            ShowStartupError(ERROR_INSTALL_FAILURE);
            return 1;
        }
    }

    bool AppInstaller::RestartElevated(const wchar_t *arguments)
    {
        const DWORD error = Admin::RestartElevated(arguments);
        if (error == ERROR_SUCCESS)
            return true;
        log.Error(Logger::APIError(error), "Cannot restart installer as administrator");
        ShowStartupError(error);
        return false;
    }

#ifdef OFFLINE_INSTALLER
    void AppInstaller::ExtractEmbeddedZip(const std::wstring &path)
    {
        HINSTANCE hInstance = GetModuleHandle(NULL);

        // Find the embedded ZIP archive (RCDATA is a numeric resource type).
        HRSRC hResource = FindResource(hInstance, MAKEINTRESOURCE(IDR_EMBEDDED_ZIP), RT_RCDATA);
        if (!hResource)
        {
            throw std::runtime_error("Installation file is corrupted. No packed files resource.");
        }

        // Load the resource
        HGLOBAL hGlobal = LoadResource(hInstance, hResource);
        if (!hGlobal)
        {
            throw std::runtime_error("Installation file is corrupted. Cannot load packed files.");
        }

        // Get resource data
        LPVOID zipData = LockResource(hGlobal);
        DWORD zipSize = SizeofResource(hInstance, hResource);

        if (!zipData || zipSize == 0)
        {
            throw std::runtime_error("Installation file is corrupted. No ZIP data.");
        }

        if (!Zip::Extract(zipData, zipSize, path))
        {
            throw std::runtime_error("Installation file is corrupted. Failed unpacking.");
        }
    }
#else
    namespace
    {
        constexpr wchar_t GitHubReleaseRoot[] = L"https://github.com/ashpynov/AnyFSE/releases/download/v";
        constexpr wchar_t CodebergReleaseRoot[] = L"https://codeberg.org/ashpynov/AnyFSE/releases/download/v";
    }

    void AppInstaller::DownloadFiles(const std::wstring &path)
    {
        const std::wstring rootPath = std::wstring(GitHubReleaseRoot) + Unicode::to_wstring(APP_VERSION);
        const std::wstring rootPathAlt = std::wstring(CodebergReleaseRoot) + Unicode::to_wstring(APP_VERSION);
        const std::wstring zipName = L"AnyFSE." + Unicode::to_wstring(APP_VERSION) + L".zip";
        const std::wstring zipArchive = path + L"\\" + zipName;

        HRESULT hr = URLDownloadToFile(
            NULL,
            (rootPath + L"/" + zipName).c_str(),
            zipArchive.c_str(),
            0,
            NULL);

        if (FAILED(hr))
        {
            hr = URLDownloadToFile(
                NULL,
                (rootPathAlt + L"/" + zipName).c_str(),
                zipArchive.c_str(),
                0,
                NULL);
        }

        if (FAILED(hr))
        {
            throw std::runtime_error("Download failed");
        }

        bool success = Zip::Extract(zipArchive, path);
        if (!DeleteFile(zipArchive.c_str()))
            throw Logger::APIError(GetLastError());
        if (!success)
        {
            throw std::runtime_error("Download failed unpacking");
        }
    }
#endif

}
