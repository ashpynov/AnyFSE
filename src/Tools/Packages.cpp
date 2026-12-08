

#include <windows.h>
#include <appmodel.h>
#include <cwchar>
#include <exception>
#include <memory>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <system_error>
#include <stdexcept>
#include <set>

#include "Packages.hpp"
#include "App/Constants.hpp"
#include "Tools/Unicode.hpp"
#include "Tools/Paths.hpp"
#include "Tools/Registry.hpp"
#include "Logging/LogManager.hpp"

#include <winrt/windows.foundation.collections.h>
#include <winrt/Windows.Management.Deployment.h>
#include <winrt/Windows.ApplicationModel.h>
#include <winrt/Windows.ApplicationModel.Core.h>
#include <winrt/Windows.Storage.Streams.h>
#include <winrt/Windows.System.Diagnostics.h>
#include <winrt/Windows.ApplicationModel.AppExtensions.h>

using namespace winrt;
using namespace Windows::Management::Deployment;
using namespace Windows::ApplicationModel;
using namespace Windows::Storage::Streams;
using namespace Windows::System;
using namespace Windows::System::Diagnostics;
using namespace Windows::ApplicationModel::AppExtensions;


namespace AnyFSE::Tools::Packages
{
    namespace fs = std::filesystem;

    void CreateLink(const fs::path &link, const fs::path &target)
    {
        if (!fs::exists(target))
            throw std::runtime_error("The package link target is missing");
        std::error_code error;
        const fs::file_status status = fs::symlink_status(link, error);
        if (error && error != std::errc::no_such_file_or_directory)
            throw fs::filesystem_error("Cannot inspect the package symbolic link", link, error);
        if (fs::is_symlink(status))
        {
            if (fs::read_symlink(link) == target)
                return;
            fs::remove(link);
        }
        else if (fs::exists(status))
            throw std::runtime_error("The package symbolic path is occupied by a file that is not a symbolic link");
        const DWORD flags = SYMBOLIC_LINK_FLAG_ALLOW_UNPRIVILEGED_CREATE | (fs::is_directory(target) ? SYMBOLIC_LINK_FLAG_DIRECTORY : 0);
        if (!CreateSymbolicLink(link.c_str(), target.c_str(), flags))
            throw std::system_error(static_cast<int>(GetLastError()), std::system_category(), "Cannot create the package symbolic link");
    }

    static std::string EscapeXml(const std::wstring &value)
    {
        std::string escaped;
        for (const char character : Unicode::to_string(value))
        {
            switch (character)
            {
            case '&': escaped += "&amp;"; break;
            case '<': escaped += "&lt;"; break;
            case '>': escaped += "&gt;"; break;
            case '"': escaped += "&quot;"; break;
            case '\'': escaped += "&apos;"; break;
            case '\r': escaped += "&#13;"; break;
            case '\n': escaped += "&#10;"; break;
            case '\t': escaped += "&#9;"; break;
            default: escaped += character; break;
            }
        }
        return escaped;
    }

    static void Replace(std::string &text, const std::string &placeholder, const std::string &value)
    {
        size_t position = text.find(placeholder);
        while (position != std::string::npos)
        {
            text.replace(position, placeholder.size(), value);
            position = text.find(placeholder, position + value.size());
        }
    }

    void WriteManifest(const fs::path &templatePath, const fs::path &manifestPath,
        const std::wstring &packageName, const std::wstring &launcherName)
    {
        std::ifstream input(templatePath, std::ios::binary);
        if (!input)
            throw std::runtime_error("Cannot open the package manifest template");
        std::string manifest((std::istreambuf_iterator<char>(input)), std::istreambuf_iterator<char>());
        if (input.bad())
            throw std::runtime_error("Cannot read the package manifest template");
        // Substitute the launcher name last, so placeholder-like text in it remains literal.
        Replace(manifest, "%PACKAGE_NAME%", EscapeXml(packageName));
        Replace(manifest, "%INSTALL_PATH%", EscapeXml(Paths::GetInstallPath()));
        Replace(manifest, "%LAUNCHER_NAME%", EscapeXml(launcherName));
        std::ofstream output;
        output.exceptions(std::ios::failbit | std::ios::badbit);
        output.open(manifestPath, std::ios::binary | std::ios::trunc);
        output.write(manifest.data(), static_cast<std::streamsize>(manifest.size()));
        output.close();
    }


    template<typename Async>
    static auto GetAsyncResults(const Async& operation)
    {
        if (operation.Status() == Windows::Foundation::AsyncStatus::Started)
        {
            const std::shared_ptr<winrt::handle> completedEvent = std::make_shared<winrt::handle>(CreateEvent(nullptr, TRUE, FALSE, nullptr));
            winrt::check_bool(completedEvent->get() != nullptr);
            operation.Completed([completedEvent](const Async&, Windows::Foundation::AsyncStatus)
            {
                SetEvent(completedEvent->get());
            });

            // Keep servicing COM calls in STA without dispatching arbitrary UI input.
            HANDLE waitHandle = completedEvent->get();
            DWORD signaledIndex = 0;
            winrt::check_hresult(CoWaitForMultipleHandles(COWAIT_DISPATCH_CALLS, INFINITE, 1, &waitHandle, &signaledIndex));
        }

        if (operation.Status() == Windows::Foundation::AsyncStatus::Canceled)
            throw winrt::hresult_canceled();

        return operation.GetResults();
    }

    std::wstring GetPackageFamilyName(const std::wstring& appUserModelID)
    {
        size_t pos = appUserModelID.find(L'!');
        return pos == std::wstring::npos ? appUserModelID : appUserModelID.substr(0, pos);
    }

    std::wstring GetAppxInstallLocation(const std::wstring &appUserModelID)
    {
        UINT32 count = 0;
        UINT32 bufferLength = 0;

        // Search for packages with the specific name pattern
        std::wstring searchPattern = GetPackageFamilyName(appUserModelID);

        // First call to get the count and buffer size
        LONG result = GetPackagesByPackageFamily(
            searchPattern.c_str(),
            &count,
            nullptr,
            &bufferLength,
            nullptr);

        if (result == ERROR_INSUFFICIENT_BUFFER && count > 0)
        {
            std::vector<WCHAR> buffer(bufferLength);
            std::vector<WCHAR*> packageFullNames(count);

            // Second call to get the actual package names
            result = GetPackagesByPackageFamily(
                searchPattern.c_str(),
                &count,
                packageFullNames.data(),
                &bufferLength,
                buffer.data());

            if (result == ERROR_SUCCESS && count > 0)
            {
                // Get the install path for the first matching package
                WCHAR path[MAX_PATH];
                UINT32 pathLength = MAX_PATH;

                if (GetStagedPackagePathByFullName(buffer.data(), &pathLength, path) == ERROR_SUCCESS)
                {
                    return std::wstring(path);
                }
            }
        }

        return L"";
    }

    std::wstring GetAppDisplayName(const std::wstring &appUserModelID)
    {
        PackageManager pm;
        auto packages = pm.FindPackagesForUser(L"", GetPackageFamilyName(appUserModelID));

        for (auto const &pkg : packages)
        {
            return pkg.DisplayName().c_str();
        }
        return L"";
    }

    std::vector<uint8_t> GetAppDisplayLogoRawBytes(const std::wstring &path, int size)
    {
        PackageManager pm;

        const size_t pathPos = path.find(L'/');
        const std::wstring packageName = pathPos == std::wstring::npos ? path : path.substr(0, pathPos);
        const std::wstring familyName = packageName.empty() ? Paths::GetPackageFamilyName() : GetPackageFamilyName(packageName);
        std::wstring resourcePath = pathPos == std::wstring::npos ? L"" : path.substr(pathPos);

        auto packages = pm.FindPackagesForUser(L"", familyName);

        for (auto const &pkg : packages)
        {
            try
            {
                IRandomAccessStreamWithContentType stream;
                if ( resourcePath.empty() )
                {
                    auto logoRef = pkg.GetLogoAsRandomAccessStreamReference(Windows::Foundation::Size((float)size, (float)size));
                    stream = GetAsyncResults(logoRef.OpenReadAsync());
                }
                else
                {
                    auto installFolder = pkg.InstalledLocation();
                    std::replace(resourcePath.begin(), resourcePath.end(), L'/', L'\\');
                    std::wstring fullPath = installFolder.Path().c_str() + resourcePath;
                    Windows::Storage::StorageFile file = GetAsyncResults(Windows::Storage::StorageFile::GetFileFromPathAsync(fullPath));
                    auto streamRef = RandomAccessStreamReference::CreateFromFile(file);

                    stream = GetAsyncResults(streamRef.OpenReadAsync());
                }

                auto buffer = Buffer(static_cast<uint32_t>(stream.Size()));
                IBuffer readBuffer = GetAsyncResults(stream.ReadAsync(buffer, (uint32_t)stream.Size(), InputStreamOptions::None));

                std::vector<uint8_t> bytes(readBuffer.Length());
                auto reader = DataReader::FromBuffer(readBuffer);
                reader.ReadBytes(bytes);

                return bytes;
            }
            catch (hresult_error const&)
            {
            }
        }
        return std::vector<uint8_t>();
    }

    std::vector<DWORD> GetAppProcessIds(const std::wstring &appUserModelID)
    {
        std::vector<DWORD> pids;
        auto infos = AppDiagnosticInfo::RequestInfoForAppAsync(appUserModelID).get();

        for (const auto& info : infos)
        {
            auto groups = info.GetResourceGroups();
            for (const auto& group : groups)
            {
                auto processes = group.GetProcessDiagnosticInfos();
                for (const auto& process : processes)
                {
                    const wchar_t * c = process.ExecutableFileName().c_str();
                    pids.push_back(process.ProcessId());
                }
            }
        }
        return pids;
    }

    std::vector<std::wstring> GetNativeLaunchers()
    {
        std::vector<std::wstring> launchers;

        auto catalog = AppExtensionCatalog::Open(L"windows.gamingApp");
        auto extensions = catalog.FindAll();

        for (auto extension : extensions)
        {
            launchers.push_back(extension.AppInfo().AppUserModelId().c_str());
        }

        return launchers;

    }

    bool IsPackageInstalled(const std::wstring &packageFamilyName, bool allUsers)
    {
        init_apartment(); // Initialize WinRT apartment for using WinRT APIs
        PackageManager packageManager;

        const auto packages = allUsers ? packageManager.FindPackages(packageFamilyName)
            : packageManager.FindPackagesForUser(L"", packageFamilyName);
        return packages.begin() != packages.end();
    }

    std::string GetPackageVersion(const std::wstring &packageFamilyName)
    {
        init_apartment();

        PackageManager packageManager;
        const auto packages = packageManager.FindPackagesForUser(L"", packageFamilyName);
        for (const auto &package : packages)
        {
            const auto version = package.Id().Version();
            return std::to_string(version.Major) + "." + std::to_string(version.Minor) + "."
                + std::to_string(version.Build) + "." + std::to_string(version.Revision);
        }
        return "";
    }

    class DeveloperModeScope
    {
        bool m_existed;
        DWORD m_previous;
    public:
        DeveloperModeScope()
            : m_existed(Registry::ValueExists(Constants::AppModelUnlockRegKey, Constants::AllowDevelopmentRegValue)),
              m_previous(Registry::ReadDWORD(Constants::AppModelUnlockRegKey, Constants::AllowDevelopmentRegValue))
        {
            if (m_previous != 1 && !Registry::WriteDWORD(Constants::AppModelUnlockRegKey, Constants::AllowDevelopmentRegValue, 1))
                throw std::runtime_error("Cannot enable Developer Mode for package registration");
        }

        ~DeveloperModeScope()
        {
            if (m_previous == 1)
                return;
            const bool restored = m_existed
                ? Registry::WriteDWORD(Constants::AppModelUnlockRegKey, Constants::AllowDevelopmentRegValue, m_previous)
                : Registry::DeleteValue(Constants::AppModelUnlockRegKey, Constants::AllowDevelopmentRegValue);
            if (!restored)
                LogManager::GetLogger("Packages").Error("Cannot restore Developer Mode after package registration");
        }
    };

    bool InstallPackage(const std::wstring &packageFilePath, const std::wstring &externalInstallPath)
    {
        init_apartment();

        try
        {
            const DeveloperModeScope developerMode;
            PackageManager packageManager;
            const Windows::Foundation::Uri packageUri(packageFilePath);
            RegisterPackageOptions options;
            options.DeveloperMode(true);
            options.ForceUpdateFromAnyVersion(true);
            if (!externalInstallPath.empty())
                options.ExternalLocationUri(Windows::Foundation::Uri(externalInstallPath));

            const DeploymentResult result = packageManager.RegisterPackageByUriAsync(packageUri, options).get();
            if (result.IsRegistered())
                return true;

            throw std::exception(Unicode::to_string(result.ErrorText().c_str()).c_str());
        }
        catch (const hresult_error &e)
        {
            throw std::exception(Unicode::to_string(e.message().c_str()).c_str());
        }
    }

    static void RemoveForAllUsers(const PackageManager &packageManager, const std::set<std::wstring> &packageFullNames)
    {
        for (const std::wstring &fullName : packageFullNames)
        {
            const DeploymentResult result = packageManager.RemovePackageAsync(fullName, RemovalOptions::RemoveForAllUsers).get();
            check_hresult(result.ExtendedErrorCode());
        }
    }

    void RemovePackageForAllUsers(const std::wstring &packageFamilyName)
    {
        if (packageFamilyName.empty())
            throw std::invalid_argument("A package family name is required for removal");
        init_apartment();
        PackageManager packageManager;
        std::set<std::wstring> packageFullNames;
        for (const Package &package : packageManager.FindPackages(packageFamilyName))
            packageFullNames.emplace(package.Id().FullName());
        // Snapshot every version before changing any user's registrations.
        RemoveForAllUsers(packageManager, packageFullNames);
    }

    void RemovePackagesByNamePrefix(const std::wstring &packageNamePrefix, const std::wstring &publisherId)
    {
        if (packageNamePrefix.empty() || publisherId.empty())
            throw std::invalid_argument("A package name prefix and publisher ID are required for removal");
        init_apartment();
        PackageManager packageManager;
        std::set<std::wstring> packageFullNames;
        for (const Package &package : packageManager.FindPackages())
        {
            const PackageId id = package.Id();
            const std::wstring packageName(id.Name());
            if (packageName.compare(0, packageNamePrefix.size(), packageNamePrefix) == 0
                && _wcsicmp(id.PublisherId().c_str(), publisherId.c_str()) == 0)
                packageFullNames.emplace(id.FullName());
        }
        // Snapshot the matches before changing registrations.
        RemoveForAllUsers(packageManager, packageFullNames);
    }

    bool RemovePackage(const std::wstring &packageFamilyName, bool preserveData)
    {
        init_apartment(); // Initialize WinRT apartment for using WinRT APIs

        try
        {
            PackageManager packageManager;
            for (const Package &package : packageManager.FindPackagesForUser(L"", packageFamilyName))
            {
                RemovalOptions options = !preserveData ? RemovalOptions::None
                    : package.IsDevelopmentMode()
                        ? RemovalOptions::PreserveApplicationData
                        : RemovalOptions::PreserveRoamableApplicationData;

                const DeploymentResult result =
                    packageManager.RemovePackageAsync(package.Id().FullName(), options).get();
                check_hresult(result.ExtendedErrorCode());
            }
            return true;
        }
        catch (const hresult_error &e)
        {
            throw std::exception(Unicode::to_string(e.message().c_str()).c_str());
        }
        return false;
    }
}
