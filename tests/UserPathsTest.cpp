#include "doctest.h"
// Exercise process environment expansion and effective-user package identities without changing user profiles.
#include <windows.h>
#include <filesystem>
#include <string>
#include <utility>
#include <vector>

#ifndef ANYFSE_PATH_SCENARIO
#define ANYFSE_PATH_SCENARIO normal
#endif

static std::string scenario;
static HANDLE userToken = (HANDLE)1;
static HANDLE adminToken = (HANDLE)2;
alignas(SID) static BYTE userSid[SECURITY_MAX_SID_SIZE];
alignas(SID) static BYTE adminSid[SECURITY_MAX_SID_SIZE];
static int tokenQueries = 0;
static int processExpansions = 0;

static HANDLE TestGetCurrentThreadEffectiveToken()
{
    return scenario == "normal" || scenario == "impersonated" ? userToken : adminToken;
}

static BOOL TestGetTokenInformation(HANDLE token, TOKEN_INFORMATION_CLASS type, LPVOID buffer, DWORD size, PDWORD required)
{
    ++tokenQueries;
    CHECK(type == TokenUser);
    if (scenario == "denied") { SetLastError(ERROR_ACCESS_DENIED); return FALSE; }
    *required = sizeof(TOKEN_USER);
    if (!buffer || size < *required) { SetLastError(ERROR_INSUFFICIENT_BUFFER); return FALSE; }
    ((TOKEN_USER *)buffer)->User.Sid = token == userToken ? userSid : adminSid;
    return TRUE;
}

static DWORD TestExpandProcessStrings(LPCWSTR input, LPWSTR output, DWORD size)
{
    ++processExpansions;
    const std::wstring profile = scenario == "normal" ? L"C:\\Users\\Caller" : L"C:\\Users\\Administrator";
    std::wstring value(input);
    const std::pair<std::wstring, std::wstring> substitutions[] = {
        { L"%LOCALAPPDATA%", profile + L"\\AppData\\Local" },
        { L"%APPDATA%", profile + L"\\AppData\\Roaming" },
        { L"%USERPROFILE%", profile },
        { L"%TEMP%", profile + L"\\AppData\\Local\\Temp" },
        { L"%PROGRAMFILES%", L"C:\\Program Files" },
        { L"%PROGRAMDATA%", L"C:\\ProgramData" }
    };
    for (const std::pair<std::wstring, std::wstring> &substitution : substitutions)
    {
        std::size_t offset;
        while ((offset = value.find(substitution.first)) != std::wstring::npos)
            value.replace(offset, substitution.first.size(), substitution.second);
    }
    const DWORD required = (DWORD)(value.size() + 1);
    if (output && size >= required) wcscpy_s(output, size, value.c_str());
    return required;
}

#undef ExpandEnvironmentStrings
#define ExpandEnvironmentStrings TestExpandProcessStrings
#undef GetCurrentThreadEffectiveToken
#define GetCurrentThreadEffectiveToken TestGetCurrentThreadEffectiveToken
#define GetTokenInformation TestGetTokenInformation
#include "../src/Tools/Paths.cpp"

TEST_CASE("Paths use the process environment and effective user identity")
{
    scenario = DOCTEST_TOSTR(ANYFSE_PATH_SCENARIO);
    SID_IDENTIFIER_AUTHORITY authority = SECURITY_NT_AUTHORITY;
    REQUIRE(InitializeSid(userSid, &authority, 2));
    REQUIRE(InitializeSid(adminSid, &authority, 2));
    *GetSidSubAuthority(userSid, 0) = *GetSidSubAuthority(adminSid, 0) = 21;
    *GetSidSubAuthority(userSid, 1) = 1664; // This SID's hash starts with zero bits, exercising 16-digit hex padding.
    *GetSidSubAuthority(adminSid, 1) = 1002;
    namespace p = AnyFSE::Tools::Paths;
    const std::wstring profile = scenario == "normal" ? L"C:\\Users\\Caller" : L"C:\\Users\\Administrator";
    CHECK(p::AppDataPath() == profile + L"\\AppData\\Roaming");
    CHECK(p::AllyProfileRootPath() == std::filesystem::path(profile)
        / L"AppData\\Local\\Packages\\B9ECED6F.ArmouryCrateSE_qmba6cd70vzyy\\LocalState\\GamepadCustomize");
    CHECK(p::ExpandPath(L"%USERPROFILE%") == profile);
    CHECK(p::UserTempPath() == profile + L"\\AppData\\Local\\Temp");
    CHECK(p::InstallPath() == L"C:\\Program Files\\AnyFSE");
    CHECK(p::DataPath() == L"C:\\ProgramData\\AnyFSE");
    CHECK(p::ExpandPath(L"%UNKNOWN_VARIABLE%") == L"%UNKNOWN_VARIABLE%");
    CHECK(tokenQueries == 0);
    if (scenario == "denied")
    {
        CHECK(p::UserId().empty());
        CHECK(p::ExpandPath(L"%USERPROFILE%") == profile);
        return;
    }
    const std::wstring id = p::UserId();
    CHECK(id == (scenario == "normal" || scenario == "impersonated" ? L"00a149b39a9a9cfe" : L"4716002751c2afb3"));
    CHECK(p::HomeAppPackageFamilyName() == L"ArtemShpynov.AnyFSE.HomeApp." + id + L"_by4wjhxmygwn4");
    CHECK(p::PackageFamilyName() == L"ArtemShpynov.AnyFSE." + id + L"_by4wjhxmygwn4");
    CHECK(p::AppPath().parent_path() == std::filesystem::path(profile) / L"AppData\\Local\\Packages");

    typedef const std::filesystem::path &(*PathGetter)();
    const PathGetter getters[] = {
        p::UserTempPath, p::PackagePath, p::ConfigPath, p::LogsPath, p::TempPath,
        p::DumpsPath, p::SplashDefaultPath, p::ExeFileName, p::ExePath, p::InstallPath,
        p::HomeAppPath, p::AppPath, p::DataPath, p::AppDataPath, p::AllyProfileRootPath
    };
    std::vector<const std::filesystem::path *> cached;
    for (PathGetter getter : getters)
        cached.push_back(&getter());

    const int initialExpansions = processExpansions;
    const int initialQueries = tokenQueries;
    for (size_t index = 0; index < std::size(getters); ++index)
    {
        CHECK_NOTHROW(getters[index]());
        CHECK(&getters[index]() == cached[index]);
    }
    CHECK(processExpansions == initialExpansions);
    CHECK(p::UserId() == id);
    CHECK(tokenQueries == initialQueries);
    CHECK(p::ExpandPath(L"%USERPROFILE%") == profile);
    CHECK(processExpansions > initialExpansions);
}
