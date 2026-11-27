#include "HomeApp.hpp"

#include <windows.h>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <stdexcept>
#include <system_error>
#include <vector>

#include "App/Constants.hpp"
#include "Configuration/Config.hpp"
#include "Logging/LogManager.hpp"
#include "Tools/Packages.hpp"
#include "Tools/Paths.hpp"
#include "Tools/Registry.hpp"
#include "Tools/Unicode.hpp"
#include "Tools/Icon.hpp"
#include "Tools/GdiPlus.hpp"
#include "Tools/PriIndexer.hpp"

#pragma comment(lib, "advapi32.lib")
#pragma comment(lib, "gdiplus.lib")



namespace AnyFSE::Tools::HomeApp
{
    namespace fs = std::filesystem;
    struct HomeAppLogo
    {
        const wchar_t *FileName;
        int LogoSize;
        int CanvasSize;
        bool HasAlternateForms = false;
    };

    static constexpr HomeAppLogo HomeAppLogos[] = {
        { L"StoreLogo.png", 50, 50 },
        { L"Square150x150Logo.png", 110, 150 },
        { L"Square44x44Logo.png", 44, 44, true }
    };

    static constexpr ULONGLONG Fnv1aOffsetBasis = 14695981039346656037ull;
    static constexpr ULONGLONG Fnv1aPrime = 1099511628211ull;
    static constexpr wchar_t Base32Alphabet[] = L"0123456789abcdefghjkmnpqrstvwxyz";

    static Logger log = LogManager::GetLogger("HomeApp");

    static std::wstring GetHomeAppPackageName()
    {
        HANDLE tokenHandle = nullptr;
        if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &tokenHandle))
            throw std::system_error(static_cast<int>(GetLastError()), std::system_category(), "Cannot open the current user token");
        const std::unique_ptr<void, decltype(&CloseHandle)> token(tokenHandle, CloseHandle);
        DWORD size = 0;
        GetTokenInformation(token.get(), TokenUser, nullptr, 0, &size);
        const DWORD error = GetLastError();
        if (error != ERROR_INSUFFICIENT_BUFFER)
            throw std::system_error(static_cast<int>(error), std::system_category(), "Cannot determine the user token size");
        std::vector<BYTE> buffer(size);
        if (!GetTokenInformation(token.get(), TokenUser, buffer.data(), size, &size))
            throw std::system_error(static_cast<int>(GetLastError()), std::system_category(), "Cannot read the current user token");
        const TOKEN_USER *user = reinterpret_cast<const TOKEN_USER *>(buffer.data());

        const BYTE *sid = static_cast<const BYTE *>(user->User.Sid);
        const DWORD sidSize = GetLengthSid(user->User.Sid);
        ULONGLONG hash = Fnv1aOffsetBasis;
        for (DWORD index = 0; index < sidSize; ++index)
        {
            hash ^= sid[index];
            hash *= Fnv1aPrime;
        }

        // Encode all 64 hash bits as 13 Crockford Base32 characters, padding the final bit with zero.
        std::wstring encoded(13, L'0');
        encoded.back() = Base32Alphabet[(hash & 15) << 1];
        hash >>= 4;
        for (size_t index = encoded.size() - 1; index > 0; --index)
        {
            encoded[index - 1] = Base32Alphabet[hash & 31];
            hash >>= 5;
        }
        DWORD rid = *GetSidSubAuthority(user->User.Sid, static_cast<DWORD>(*GetSidSubAuthorityCount(user->User.Sid)) - 1);
        std::wstring encodedRid;
        do
        {
            encodedRid += Base32Alphabet[rid & 31];
            rid >>= 5;
        } while (rid);
        encoded += L'-';
        encoded.append(encodedRid.rbegin(), encodedRid.rend());
        return std::wstring(Constants::HomeAppPackageNamePrefix) + encoded;
    }

    static void CreateExecutableLink(const fs::path &homeAppPackageRoot, const fs::path &installRoot)
    {
        const fs::path link = homeAppPackageRoot / Constants::AnyFseExe;
        const fs::path target = installRoot / Constants::AnyFseExe;
        if (!fs::is_regular_file(target))
            throw std::runtime_error("The installed AnyFSE executable is missing");
        std::error_code error;
        const fs::file_status status = fs::symlink_status(link, error);
        if (error && error != std::errc::no_such_file_or_directory)
            throw fs::filesystem_error("Cannot inspect the HomeApp executable link", link, error);
        if (fs::is_symlink(status))
        {
            if (fs::read_symlink(link) == target)
                return;
            fs::remove(link);
        }
        else if (fs::exists(status))
            throw std::runtime_error("The HomeApp executable path is occupied by a file that is not a symbolic link");
        if (!CreateSymbolicLink(link.c_str(), target.c_str(), SYMBOLIC_LINK_FLAG_ALLOW_UNPRIVILEGED_CREATE))
            throw std::system_error(static_cast<int>(GetLastError()), std::system_category(), "Cannot create the HomeApp executable link");
    }

    static void GenerateLogos(const Configuration::LauncherConfig &launcher, const fs::path &assetsRoot)
    {
        std::unique_ptr<Gdiplus::GdiPlusScope> gdippScope;
        std::unique_ptr<Gdiplus::Bitmap> source;

        bool extracted = false;
        try
        {
            gdippScope.reset(new Gdiplus::GdiPlusScope());
            source.reset(Icon::LoadBitmapFromIcon(launcher.IconFile));
            extracted = source && source->GetLastStatus() == Gdiplus::Ok && source->GetWidth() && source->GetHeight();
        }
        catch (const std::exception &error)
        {
            log.Warn(error, "Cannot extract Launcher image; using the AnyFSE PNG asset");
        }

        const fs::path defaultsRoot = fs::path(Paths::GetInstallPath()) / Constants::AssetsDirectory;
        for (const HomeAppLogo &logo : HomeAppLogos)
        {
            const fs::path destination = assetsRoot / logo.FileName;
            if (extracted)
            {
                try
                {
                    Icon::SaveLogo(*source, logo.LogoSize, destination.wstring(), logo.CanvasSize);
                    continue;
                }
                catch (const std::exception &error)
                {
                    log.Warn(error, "Cannot generate %s; using the AnyFSE PNG asset", Unicode::to_string(logo.FileName).c_str());
                }
            }
            fs::copy_file(defaultsRoot / logo.FileName, destination, fs::copy_options::overwrite_existing);
        }
    }

    static void GenerateResourceIndex(const fs::path &homeAppPackageRoot, const std::wstring &packageName)
    {
        std::vector<PriIndexer::PngResource> resources;
        for (const HomeAppLogo &logo : HomeAppLogos)
        {
            const std::wstring path = (fs::path(Constants::AssetsDirectory) / logo.FileName).generic_wstring();
            resources.push_back({ path, path });
            if (logo.HasAlternateForms)
            {
                resources.push_back({ path, path, PriIndexer::AlternateForm::Unplated });
                resources.push_back({ path, path, PriIndexer::AlternateForm::LightUnplated });
            }
        }
        const fs::path indexPath = homeAppPackageRoot / Constants::ResourceIndexFile;
        // Replace the previous file rather than truncating a PRI that Windows may have mapped.
        fs::remove(indexPath);
        PriIndexer::Write(indexPath, packageName, resources);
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

    static void WriteManifest(const fs::path &manifestPath, const std::wstring &packageName, const std::wstring &launcherName)
    {
        std::ifstream input(fs::path(Paths::GetExePath()) / Constants::HomeAppManifestTemplateFile, std::ios::binary);
        if (!input)
            throw std::runtime_error("Cannot open the HomeApp manifest template");
        std::string manifest((std::istreambuf_iterator<char>(input)), std::istreambuf_iterator<char>());
        if (input.bad())
            throw std::runtime_error("Cannot read the HomeApp manifest template");
        // Substitute the launcher name last, so placeholder-like text in it remains literal.
        Replace(manifest, "%PACKAGE_NAME%", EscapeXml(packageName));
        Replace(manifest, "%LAUNCHER_NAME%", EscapeXml(launcherName));
        std::ofstream output;
        output.exceptions(std::ios::failbit | std::ios::badbit);
        output.open(manifestPath, std::ios::binary | std::ios::trunc);
        output.write(manifest.data(), static_cast<std::streamsize>(manifest.size()));
        output.close();
    }

    bool IsAnyFSE(const std::wstring &appUserModelId)
    {
        return appUserModelId == Constants::AppUserModelId
            || appUserModelId.compare(0, std::size(Constants::HomeAppPackageNamePrefix) - 1, Constants::HomeAppPackageNamePrefix) == 0;
    }

    void Register(const Configuration::LauncherConfig &launcher)
    {
        const std::wstring packageName = GetHomeAppPackageName();
        const std::wstring packageFamilyName = packageName + L"_" + Constants::PackagePublisherId;

        if (launcher.Type == LauncherType::Native || launcher.Type == LauncherType::None)
        {
            Packages::RemovePackage(packageFamilyName);
            return;
        }

        const fs::path installRoot(Paths::GetInstallPath());
        const fs::path homeAppPackageRoot(Paths::GetHomeAppPath());
        const fs::path homeAppAssetsRoot = homeAppPackageRoot / Constants::AssetsDirectory;
        const fs::path manifestPath = homeAppPackageRoot / Constants::AppxManifestFile;
        const std::wstring displayName = launcher.Name.empty() ? Constants::AnyFseTaskName : launcher.Name;

        Packages::RemovePackage(packageFamilyName, true);
        fs::create_directories(homeAppAssetsRoot);
        CreateExecutableLink(homeAppPackageRoot, installRoot);
        WriteManifest(manifestPath, packageName, displayName);
        GenerateLogos(launcher, homeAppAssetsRoot);
        GenerateResourceIndex(homeAppPackageRoot, packageName);
        fs::copy_file(installRoot / Constants::CustomCapabilityFile, homeAppPackageRoot / Constants::CustomCapabilityFile, fs::copy_options::overwrite_existing);

        if (!Packages::InstallPackage(manifestPath.wstring(), homeAppPackageRoot.wstring()))
            throw std::runtime_error("HomeApp package registration failed");

        const std::wstring appUserModelId = packageFamilyName + L"!" + Constants::PackageApplicationId;
        Registry::WriteString(Constants::GamingHomeAppRegKey, Constants::GamingHomeAppRegValue, appUserModelId);

        log.Info("Registered HomeApp: %s", Unicode::to_string(appUserModelId).c_str());
    }
}
