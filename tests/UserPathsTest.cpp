#include "doctest.h"
// Exercise the real path resolver with different process/shell identities, without
// requiring administrator credentials or modifying the machine's user profiles.
#include <windows.h>
#include <userenv.h>
#include <filesystem>
#include <memory>
#include <string>
#include <system_error>
#include <vector>
#include <iostream>

static std::string scenario;
static HANDLE userToken = reinterpret_cast<HANDLE>(1);
static HANDLE adminToken = reinterpret_cast<HANDLE>(2);
static HANDLE shellProcess = reinterpret_cast<HANDLE>(3);
alignas(SID) static BYTE userSid[SECURITY_MAX_SID_SIZE];
alignas(SID) static BYTE adminSid[SECURITY_MAX_SID_SIZE];
static HANDLE expandedFor = nullptr;
static int userExpansions = 0;
static int processExpansions = 0;
static bool expansionFails = false;

static BOOL TestCloseHandle(HANDLE) { return TRUE; }
static BOOL TestOpenThreadToken(HANDLE, DWORD, BOOL, HANDLE *token)
{
    if (scenario == "impersonated") { *token = userToken; return TRUE; }
    SetLastError(ERROR_NO_TOKEN);
    return FALSE;
}
static BOOL TestOpenProcessToken(HANDLE process, DWORD, HANDLE *token)
{
    *token = process == shellProcess || scenario == "normal" ? userToken : adminToken;
    return TRUE;
}
static BOOL TestGetTokenInformation(HANDLE token, TOKEN_INFORMATION_CLASS type, LPVOID buffer, DWORD size, PDWORD required)
{
    *required = type == TokenUser ? sizeof(TOKEN_USER) : sizeof(TOKEN_ELEVATION);
    if (!buffer || size < *required) { SetLastError(ERROR_INSUFFICIENT_BUFFER); return FALSE; }
    if (type == TokenUser)
        static_cast<TOKEN_USER *>(buffer)->User.Sid = token == userToken ? userSid : adminSid;
    else
        static_cast<TOKEN_ELEVATION *>(buffer)->TokenIsElevated = token == adminToken;
    return TRUE;
}
static HWND TestGetShellWindow()
{
    return scenario == "headless" ? nullptr : reinterpret_cast<HWND>(4);
}
static DWORD TestGetWindowThreadProcessId(HWND, LPDWORD processId) { *processId = 77; return 1; }
static HANDLE TestOpenProcess(DWORD, BOOL, DWORD processId)
{
    if (scenario == "denied") { SetLastError(ERROR_ACCESS_DENIED); return nullptr; }
    return processId == 77 ? shellProcess : nullptr;
}
static BOOL TestExpandForUser(HANDLE token, LPCWSTR input, LPWSTR output, DWORD size)
{
    ++userExpansions;
    if (expansionFails) { SetLastError(ERROR_ACCESS_DENIED); return FALSE; }
    expandedFor = token;
    const std::wstring profile = token == userToken ? L"C:\\Users\\Caller" : L"C:\\Users\\Administrator";
    std::wstring value(input);
    const std::pair<std::wstring, std::wstring> substitutions[] = {
        { L"%LOCALAPPDATA%", profile + L"\\AppData\\Local" },
        { L"%APPDATA%", profile + L"\\AppData\\Roaming" },
        { L"%USERPROFILE%", profile },
        { L"%TEMP%", profile + L"\\AppData\\Local\\Temp" },
        { L"%PROGRAMFILES%", profile + L"\\UntrustedProgramFiles" }
    };
    for (const std::pair<std::wstring, std::wstring> &substitution : substitutions)
    {
        std::size_t offset;
        while ((offset = value.find(substitution.first)) != std::wstring::npos)
            value.replace(offset, substitution.first.size(), substitution.second);
    }
    if (size <= value.size()) { SetLastError(ERROR_INSUFFICIENT_BUFFER); return FALSE; }
    wcscpy_s(output, size, value.c_str());
    return TRUE;
}

static DWORD TestExpandProcessStrings(LPCWSTR input, LPWSTR output, DWORD size)
{
    ++processExpansions;
    if (expansionFails) { SetLastError(ERROR_ACCESS_DENIED); return 0; }
    std::wstring value(input);
    const std::size_t offset = value.find(L"%PROGRAMFILES%");
    if (offset != std::wstring::npos) value.replace(offset, 14, L"C:\\Program Files");
    const DWORD required = static_cast<DWORD>(value.size() + 1);
    if (output && size >= required) wcscpy_s(output, size, value.c_str());
    return required;
}

#undef ExpandEnvironmentStringsForUser
#define ExpandEnvironmentStringsForUser TestExpandForUser
#undef ExpandEnvironmentStrings
#define ExpandEnvironmentStrings TestExpandProcessStrings
#define CloseHandle TestCloseHandle
#define OpenThreadToken TestOpenThreadToken
#define OpenProcessToken TestOpenProcessToken
#define GetTokenInformation TestGetTokenInformation
#define GetShellWindow TestGetShellWindow
#define GetWindowThreadProcessId TestGetWindowThreadProcessId
#define OpenProcess TestOpenProcess
#include "../src/Tools/Paths.cpp"

TEST_CASE("User paths / " DOCTEST_TOSTR(ANYFSE_PATH_SCENARIO))
{
    scenario = DOCTEST_TOSTR(ANYFSE_PATH_SCENARIO);
    SID_IDENTIFIER_AUTHORITY authority = SECURITY_NT_AUTHORITY;
    REQUIRE_MESSAGE((InitializeSid(userSid, &authority, 2) && InitializeSid(adminSid, &authority, 2)), "Cannot initialize test SIDs");
    *GetSidSubAuthority(userSid, 0) = *GetSidSubAuthority(adminSid, 0) = 21;
    *GetSidSubAuthority(userSid, 1) = 1001;
    *GetSidSubAuthority(adminSid, 1) = 1002;
    namespace p = AnyFSE::Tools::Paths;
    if (scenario == "denied")
    {
        try { p::AppPath(); }
        catch (const std::system_error &error)
        {
            REQUIRE_MESSAGE((error.code().value() == ERROR_ACCESS_DENIED), "Wrong token-access error");
            std::cout << "Denied shell token: no silent administrator fallback\n";
            scenario = "normal";
            CHECK(p::AppPath().parent_path() == std::filesystem::path(L"C:\\Users\\Caller\\AppData\\Local\\Packages"));
            return;
        }
        throw std::runtime_error("Silently used the administrator's profile");
    }
    const bool headless = scenario == "headless";
    const std::wstring profile = headless ? L"C:\\Users\\Administrator" : L"C:\\Users\\Caller";
    const std::wstring id = p::UserId();
    REQUIRE_MESSAGE((id.substr(id.size() - 3) == (headless ? L"-za" : L"-z9")), "SID came from the wrong account");
    REQUIRE_MESSAGE((p::AppPath().parent_path() == std::filesystem::path(profile) / L"AppData\\Local\\Packages"), "Wrong package directory");
    REQUIRE_MESSAGE((p::ExpandPath(L"%APPDATA%\\Playnite") == profile + L"\\AppData\\Roaming\\Playnite"), "Wrong roaming directory");
    REQUIRE_MESSAGE((p::ExpandPath(L"%USERPROFILE%") == profile), "Wrong profile directory");
    REQUIRE_MESSAGE((p::UserTempPath() == profile + L"\\AppData\\Local\\Temp"), "Wrong temporary directory");
    REQUIRE_MESSAGE((p::InstallPath() == L"C:\\Program Files\\AnyFSE"), "Wrong machine-wide directory");
    REQUIRE_MESSAGE((expandedFor == (headless ? adminToken : userToken)), "Paths used a different token than SID");

    typedef const std::filesystem::path &(*PathGetter)();
    const PathGetter getters[] = {
        p::UserTempPath, p::PackagePath, p::ConfigPath, p::LogsPath, p::TempPath,
        p::DumpsPath, p::SplashDefaultPath, p::ExeFileName, p::ExePath, p::InstallPath,
        p::HomeAppPath, p::AppPath, p::DataPath
    };
    std::vector<const std::filesystem::path *> cached;
    for (PathGetter getter : getters)
        cached.push_back(&getter());

    const int initialUserExpansions = userExpansions;
    const int initialProcessExpansions = processExpansions;
    expansionFails = true;
    for (size_t index = 0; index < std::size(getters); ++index)
    {
        CHECK_NOTHROW(getters[index]());
        CHECK(&getters[index]() == cached[index]);
    }
    CHECK(userExpansions == initialUserExpansions);
    CHECK(processExpansions == initialProcessExpansions);
    // An arbitrary expansion still evaluates its input rather than using a fixed-path cache.
    CHECK_THROWS_AS(p::ExpandPath(L"%USERPROFILE%"), std::system_error);
}
