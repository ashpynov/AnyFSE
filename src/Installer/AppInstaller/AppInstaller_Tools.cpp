#include <string>
#include <windows.h>
#include <filesystem>

#include "AppInstaller.hpp"
#include "Installer/Constants.hpp"
#include "App/Constants.hpp"
#include "Logging/LogManager.hpp"
#include "Tools/Paths.hpp"
#include "Tools/Registry.hpp"
#include "Tools/Unicode.hpp"
#include "Tools/Process.hpp"
#include "Ally/Services.hpp"
#include "Tools/Semver.hpp"
#include "Tools/Elevated.hpp"


namespace AnyFSE::Installer
{
    namespace c = App::Constants;

    namespace
    {
        constexpr char MinimumUpdateUninstallVersion[] = "0.99.0";
    }

    bool HasMatchingInstallation(bool installed, std::wstring_view installedVersion, std::wstring_view installerVersion)
    {
        return installed && !installedVersion.empty() && installedVersion == installerVersion;
    }

    InstallMode SelectInstallMode(bool hasProfile, bool installed, bool autoUpdate, std::wstring_view installedVersion)
    {
        const std::wstring installerVersion = TEXT(VER_DISPLAY_VERSION_STR);
        if (!hasProfile && HasMatchingInstallation(installed, installedVersion, installerVersion))
            return InstallMode::RegisterOnly;
        return autoUpdate || hasProfile || installed ? InstallMode::Update : InstallMode::Install;
    }

    namespace
    {
        bool WaitForServiceState(SC_HANDLE service, DWORD desiredState, DWORD timeoutMs)
        {
            const ULONGLONG deadline = GetTickCount64() + timeoutMs;

            for (;;)
            {
                SERVICE_STATUS_PROCESS status = {};
                DWORD bytesNeeded = 0;
                if (!QueryServiceStatusEx(
                        service,
                        SC_STATUS_PROCESS_INFO,
                        reinterpret_cast<LPBYTE>(&status),
                        sizeof(status),
                        &bytesNeeded))
                {
                    return false;
                }

                if (status.dwCurrentState == desiredState)
                {
                    return true;
                }

                if (GetTickCount64() >= deadline)
                {
                    return false;
                }

                Sleep(250);
            }
        }

        uint64_t GetDirectorySize(const std::filesystem::path& dir)
        {
            uint64_t total = 0;
            std::error_code ec;

            for (std::filesystem::recursive_directory_iterator it(dir, ec), end; it != end; it.increment(ec))
            {
                if (ec)
                {
                    continue;
                }

                if (it->is_regular_file(ec))
                {
                    total += it->file_size(ec);
                }
            }

            return total;
        }
    }

    bool AppInstaller::CopyFiles( const std::wstring & sourcePath, const std::wstring & destPath)
    {
        namespace fs = std::filesystem;

        fs::create_directories(destPath);
        fs::copy(sourcePath, destPath, fs::copy_options::recursive | fs::copy_options::overwrite_existing);
        return true;
    }

    bool AppInstaller::RegisterUninstall()
    {
        const std::wstring uninstallPath = Paths::InstallPath() / L"unins000.exe";
        const DWORD estimatedSizeKb = (DWORD)((GetDirectorySize(Paths::InstallPath()) + 1023) / 1024);

        return
            Registry::WriteString(Constants::UninstallAnyFseRegKey, L"DisplayName", Unicode::to_wstring(VER_PRODUCT_NAME)) &&
            Registry::WriteString(Constants::UninstallAnyFseRegKey, L"DisplayVersion", Unicode::to_wstring(VER_DISPLAY_VERSION_STR)) &&
            Registry::WriteString(Constants::UninstallAnyFseRegKey, L"Publisher", Unicode::to_wstring(VER_COMPANY_NAME)) &&
            Registry::WriteString(Constants::UninstallAnyFseRegKey, L"InstallLocation", Paths::InstallPath()) &&
            Registry::WriteString(Constants::UninstallAnyFseRegKey, L"DisplayIcon", Paths::InstallPath() / c::AnyFseExe) &&
            Registry::WriteString(Constants::UninstallAnyFseRegKey, L"UninstallString", uninstallPath) &&
            Registry::WriteString(Constants::UninstallAnyFseRegKey, L"QuietUninstallString", uninstallPath + L" /s") &&
            Registry::WriteDWORD(Constants::UninstallAnyFseRegKey, L"EstimatedSize", estimatedSizeKb) &&
            Registry::WriteDWORD(Constants::UninstallAnyFseRegKey, L"NoModify", 1) &&
            Registry::WriteDWORD(Constants::UninstallAnyFseRegKey, L"NoRepair", 1);
    }

    bool AppInstaller::IsInjectorServiceInstalled()
    {
        DWORD state = 0;
        return Ally::Services::QueryState(c::InjectorServiceName, state);
    }

    bool AppInstaller::EnableInjectorService()
    {
        return Elevated::SetInjectorEnabled(true);
    }

    bool AppInstaller::IsNeedEnableAsusOptimization()
    {
        return Process::FindFirstByExe(App::Constants::ArmouryCrateServiceProcess) && !Process::FindFirstByExe(App::Constants::AsusOptimizationProcess);
    }
    bool AppInstaller::EnableAsusOptimization()
    {
        return Ally::Services::EnableAsusOptimizationService();
    }

};
