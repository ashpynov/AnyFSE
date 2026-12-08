#pragma once

#include <string>
#include <windows.h>
#include <userenv.h>
#include <filesystem>
#include <memory>
#include <system_error>
#include <vector>

#include "Paths.hpp"
#include "App/Constants.hpp"

#pragma comment(lib, "advapi32.lib")
#pragma comment(lib, "userenv.lib")
#pragma comment(lib, "user32.lib")

namespace AnyFSE::Tools::Paths
{
    namespace c = AnyFSE::App::Constants;
    namespace fs = std::filesystem;

    static constexpr ULONGLONG Fnv1aOffsetBasis = 14695981039346656037ull;
    static constexpr ULONGLONG Fnv1aPrime = 1099511628211ull;
    static constexpr wchar_t Base32Alphabet[] = L"0123456789abcdefghjkmnpqrstvwxyz";
    static constexpr wchar_t LogsDirectory[] = L"logs";
    static constexpr wchar_t DumpsDirectory[] = L"dumps";
    static constexpr wchar_t SplashDirectory[] = L"splash";

    typedef std::unique_ptr<void, decltype(&CloseHandle)> Handle;

    static Handle OpenUserToken()
    {
        HANDLE tokenHandle = nullptr;
        const DWORD access = TOKEN_QUERY | TOKEN_DUPLICATE | TOKEN_IMPERSONATE;
        // An explicitly impersonated caller takes precedence over the interactive session.
        if (OpenThreadToken(GetCurrentThread(), access, TRUE, &tokenHandle))
            return Handle(tokenHandle, CloseHandle);
        if (GetLastError() != ERROR_NO_TOKEN)
            throw std::system_error(static_cast<int>(GetLastError()), std::system_category(), "Cannot open the caller token");
        if (!OpenProcessToken(GetCurrentProcess(), access, &tokenHandle))
            throw std::system_error(static_cast<int>(GetLastError()), std::system_category(), "Cannot open the current user token");
        Handle token(tokenHandle, CloseHandle);
        TOKEN_ELEVATION elevation{};
        DWORD size = 0;
        if (!GetTokenInformation(token.get(), TokenElevation, &elevation, sizeof(elevation), &size))
            throw std::system_error(static_cast<int>(GetLastError()), std::system_category(), "Cannot read token elevation");
        if (!elevation.TokenIsElevated)
            return token;

        // UAC may have used credentials belonging to a different account. Use the shell
        // on this desktop, rather than the active console session (which may differ in RDP).
        const HWND shell = GetShellWindow();
        if (!shell)
            return token; // Noninteractive launch: there is no shell caller to recover.
        DWORD shellProcessId = 0;
        if (!GetWindowThreadProcessId(shell, &shellProcessId))
            throw std::system_error(static_cast<int>(GetLastError()), std::system_category(), "Cannot identify the shell process");
        const Handle process(OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, shellProcessId), CloseHandle);
        if (!process || !OpenProcessToken(process.get(), access, &tokenHandle))
            throw std::system_error(static_cast<int>(GetLastError()), std::system_category(), "Cannot open the launching user's token");
        return Handle(tokenHandle, CloseHandle);
    }

    static HANDLE UserToken()
    {
        static const Handle token = OpenUserToken();
        return token.get();
    }

    static std::wstring ComputeUserId()
    {
        DWORD size = 0;
        GetTokenInformation(UserToken(), TokenUser, nullptr, 0, &size);
        const DWORD error = GetLastError();
        if (error != ERROR_INSUFFICIENT_BUFFER)
            throw std::system_error(static_cast<int>(error), std::system_category(), "Cannot determine the user token size");
        std::vector<BYTE> buffer(size);
        if (!GetTokenInformation(UserToken(), TokenUser, buffer.data(), size, &size))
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
        return encoded;
    }

    const std::wstring &UserId()
    {
        static const std::wstring userId = ComputeUserId();
        return userId;
    }

    std::wstring PackageName()
    {
        return std::wstring(c::PackageNamePrefix) + UserId();
    }

    std::wstring PackageFamilyName()
    {
        return PackageName() + L"_" + c::PackagePublisherId;
    }

    std::wstring AppUserModelId()
    {
        return PackageFamilyName() + L"!" + c::PackageApplicationId;
    }

    fs::path ExpandPath(const std::wstring &path)
    {
        std::vector<wchar_t> expanded(32768);
        if (!ExpandEnvironmentStringsForUser(UserToken(), path.c_str(), expanded.data(), static_cast<DWORD>(expanded.size())))
            throw std::system_error(static_cast<int>(GetLastError()), std::system_category(), "Cannot expand the launching user's path");
        return expanded.data();
    }

    static fs::path ExpandProcessPath(const std::wstring &path)
    {
        const DWORD size = ExpandEnvironmentStrings(path.c_str(), nullptr, 0);
        if (!size)
            throw std::system_error(static_cast<int>(GetLastError()), std::system_category(), "Cannot determine the system path size");
        std::vector<wchar_t> expanded(size);
        const DWORD written = ExpandEnvironmentStrings(path.c_str(), expanded.data(), size);
        if (!written || written > size)
            throw std::runtime_error("Cannot expand the system path");
        return expanded.data();
    }

    const fs::path &UserTempPath()
    {
        static const fs::path path = ExpandPath(c::UserTempPath);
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
        static const fs::path path = ExpandProcessPath(c::DataRootPath);
        return path;
    }

    const fs::path &InstallPath()
    {
        static const fs::path path = ExpandProcessPath(c::InstallRootPath);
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
