#include <string>
#include <windows.h>
#include <filesystem>

#include "AppInstaller.hpp"
#include "App/Constants.hpp"
#include "Logging/LogManager.hpp"
#include "Tools/Paths.hpp"
#include "Tools/Registry.hpp"
#include "Tools/Unicode.hpp"
#include "Tools/Process.hpp"
#include "Ally/Services.hpp"
#include "Tools/Semver.hpp"


namespace AnyFSE::Installer
{
    namespace c = App::Constants;
    static Logger log = LogManager::GetLogger("Installer");

    namespace
    {
        constexpr char MinimumUpdateUninstallVersion[] = "0.99.0";
    }

    const wchar_t *SelectUninstallArguments(std::wstring_view installedVersion)
    {
        if (!installedVersion.empty() && Semver::SemVerGreater(MinimumUpdateUninstallVersion, Unicode::to_string(std::wstring(installedVersion))))
            return c::UninstallerFullArguments;
        return c::UninstallerUpdateArguments;
    }

    bool MigrateConfig(const std::filesystem::path &packagesRoot, const std::filesystem::path &configPath)
    {
        namespace fs = std::filesystem;
        const fs::path destination = configPath / c::AnyFseConfigFile;
        if (fs::exists(destination) || !fs::exists(packagesRoot))
            return false;

        fs::path source;
        fs::file_time_type newest = (fs::file_time_type::min)();
        for (const fs::directory_entry &entry : fs::directory_iterator(packagesRoot))
        {
            const std::wstring name = entry.path().filename().native();
            if (name.compare(0, std::size(c::ConfigPackageNamePrefix) - 1, c::ConfigPackageNamePrefix) != 0 || !entry.is_directory())
                continue;
            const fs::path candidate = entry.path() / c::AppLocalStateDirectory / c::AnyFseConfigFile;
            if (!fs::is_regular_file(candidate) || (fs::exists(configPath) && fs::equivalent(candidate.parent_path(), configPath)))
                continue;
            const fs::file_time_type modified = fs::last_write_time(candidate);
            if (source.empty() || modified > newest || (modified == newest && candidate < source))
            {
                source = candidate;
                newest = modified;
            }
        }
        if (source.empty())
            return false;

        fs::create_directories(configPath);
        return fs::copy_file(source, destination, fs::copy_options::skip_existing);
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
        const std::wstring uninstallPath = Paths::InstallPath() / App::Constants::UninstallerExe;
        const DWORD estimatedSizeKb = (DWORD)((GetDirectorySize(Paths::InstallPath()) + 1023) / 1024);

        return
            Registry::WriteString(registryPath, L"DisplayName", Unicode::to_wstring(VER_PRODUCT_NAME)) &&
            Registry::WriteString(registryPath, App::Constants::UninstallDisplayVersionRegValue, Unicode::to_wstring(VER_DISPLAY_VERSION_STR)) &&
            Registry::WriteString(registryPath, L"Publisher", Unicode::to_wstring(VER_COMPANY_NAME)) &&
            Registry::WriteString(registryPath, L"InstallLocation", Paths::InstallPath()) &&
            Registry::WriteString(registryPath, L"DisplayIcon", Paths::InstallPath() / App::Constants::AnyFseExe) &&
            Registry::WriteString(registryPath, L"UninstallString", uninstallPath) &&
            Registry::WriteString(registryPath, L"QuietUninstallString", uninstallPath + L" /s") &&
            Registry::WriteDWORD(registryPath, L"EstimatedSize", estimatedSizeKb) &&
            Registry::WriteDWORD(registryPath, L"NoModify", 1) &&
            Registry::WriteDWORD(registryPath, L"NoRepair", 1);
    }

    bool AppInstaller::IsInjectorServiceRun()
    {
        return Process::FindFirstByExe(App::Constants::InjectorExe) != 0;
    }

    bool AppInstaller::EnableInjectorService()
    {
        return Ally::Services::EnableInjectorService();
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
