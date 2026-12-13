#pragma once

#include <string>
#include <windows.h>
#include <filesystem>
#include <vector>

#include "Paths.hpp"
#include "App/Constants.hpp"

#pragma comment(lib, "advapi32.lib")

namespace AnyFSE::Tools::Paths
{
    namespace c = AnyFSE::App::Constants;
    namespace fs = std::filesystem;

    namespace
    {
        static constexpr ULONGLONG Fnv1aOffsetBasis = 14695981039346656037ull;
        static constexpr ULONGLONG Fnv1aPrime = 1099511628211ull;
        static constexpr wchar_t Base32Alphabet[] = L"0123456789abcdefghjkmnpqrstvwxyz";
        static constexpr wchar_t LogsDirectory[] = L"logs";
        static constexpr wchar_t DumpsDirectory[] = L"dumps";
        static constexpr wchar_t SplashDirectory[] = L"splash";

        std::wstring ComputeUserId()
        {
            const HANDLE token = GetCurrentThreadEffectiveToken();
            DWORD size = 0;
            if (!GetTokenInformation(token, TokenUser, nullptr, 0, &size) && GetLastError() != ERROR_INSUFFICIENT_BUFFER)
            {
                return std::wstring();
            }
            GetTokenInformation(token, TokenUser, nullptr, 0, &size);
            std::vector<BYTE> buffer(size);
            if (!GetTokenInformation(token, TokenUser, buffer.data(), size, &size))
            {
                return std::wstring();
            }
            const TOKEN_USER *user = reinterpret_cast<const TOKEN_USER *>(buffer.data());

            const BYTE *sid = (const BYTE *)user->User.Sid;
            const DWORD sidSize = GetLengthSid(user->User.Sid);
            ULONGLONG hash = Fnv1aOffsetBasis;
            for (DWORD index = 0; index < sidSize; ++index)
            {
                hash ^= sid[index];
                hash *= Fnv1aPrime;
            }

            // Encode all 64 hash bits as 13 Crockford Base32 characters, padding the final bit with zero.
            std::wstring encoded(13, L'0');
            encoded.back() = Base32Alphabet[((hash & 15) << 1) & 31];
            hash >>= 4;
            for (size_t index = encoded.size() - 1; index > 0; --index)
            {
                encoded[index - 1] = Base32Alphabet[hash & 31];
                hash >>= 5;
            }
            return encoded;
        }

        fs::path ExpandPath(const std::wstring &path)
        {
            const DWORD size = ExpandEnvironmentStrings(path.c_str(), nullptr, 0);
            std::vector<wchar_t> expanded(size);
            ExpandEnvironmentStrings(path.c_str(), expanded.data(), size);
            return expanded.data();
        }
    }

    const std::wstring &UserId()
    {
        static const std::wstring userId = ComputeUserId();
        return userId;
    }

    const std::wstring &PackageName()
    {
        static const std::wstring packageName = std::wstring(c::PackageNamePrefix) + UserId();
        return packageName;
    }

    const std::wstring &PackageFamilyName()
    {
        static const std::wstring packageFamilyName = PackageName() + L"_" + c::PackagePublisherId;
        return packageFamilyName;
    }

    const std::wstring &AppUserModelId()
    {
        static const std::wstring appUserModelId = PackageFamilyName() + L"!" + c::PackageApplicationId;
        return appUserModelId;
    }

    const fs::path &UserTempPath()
    {
        static const fs::path path = ExpandPath(c::UserTempPath);
        return path;
    }

    const fs::path &AllyProfileRootPath()
    {
        static const fs::path path = ExpandPath(c::AllyProfileRootPath);
        return path;
    }

    const fs::path &PlayniteConfigPath()
    {
        static const fs::path path = ExpandPath(c::PlayniteConfigPath);
        return path;
    }

    static const fs::path &AppLocalPath()
    {
        static const fs::path path = AppPath() / c::AppLocalStateDirectory;
        return path;
    }

    static const fs::path &AppLocalCachePath()
    {
        static const fs::path path = AppPath() / c::AppLocalCacheDirectory;
        return path;
    }

    static const fs::path &AppTempPath()
    {
        static const fs::path path = AppPath() / c::AppTempStateDirectory;
        return path;
    }

    const fs::path &ConfigPath()
    {
        // All launcher identities share the base AnyFSE configuration directory.
        return AppLocalPath();
    }

    const fs::path &LogsPath()
    {
        static const fs::path path = AppLocalCachePath() / LogsDirectory;
        return path;
    }

    const fs::path &TempPath()
    {
        return AppTempPath();
    }

    const fs::path &DumpsPath()
    {
        static const fs::path path = AppTempPath() / DumpsDirectory;
        return path;
    }

    const fs::path &SplashDefaultPath()
    {
        static const fs::path path = DataPath() / SplashDirectory;
        return path;
    }

    const fs::path &ExeFileName()
    {
        static const fs::path path = []()
        {
            wchar_t executable[MAX_PATH] = {};
            ::GetModuleFileName(nullptr, executable, MAX_PATH);
            return fs::canonical(executable);
        }();
        return path;
    }

    const fs::path &ExePath()
    {
        static const fs::path path = ExeFileName().parent_path();
        return path;
    }

    const fs::path &DataPath()
    {
        static const fs::path path = ExpandPath(c::DataRootPath);
        return path;
    }

    const fs::path &InstallPath()
    {
        static const fs::path path = ExpandPath(c::InstallRootPath);
        return path;
    }

    const fs::path &AppPath()
    {
        static const fs::path path = ExpandPath(c::PackagesRootPath) / PackageFamilyName();
        return path;
    }

    const fs::path &PackagePath()
    {
        static const fs::path path = AppLocalPath() / c::BaseAppDirectory;
        return path;
    }

    const fs::path &HomeAppPath()
    {
        static const fs::path path = AppLocalPath() / c::HomeAppDirectory;
        return path;
    }
}
