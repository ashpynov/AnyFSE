#include "doctest.h"
// Test cross-user cleanup failures and privilege restoration without terminating real processes.
#include <windows.h>
#include <shellapi.h>
#include <tlhelp32.h>
#include <psapi.h>
#include <string>
#include <vector>
#include <algorithm>
#include <set>
#include <sstream>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include "Logging/LogManager.hpp"
#include "Tools/Unicode.hpp"
#include "Tools/Process.hpp"

static std::string scenario;
static std::set<DWORD> alive{ 11, 22 }; // Two different users/sessions in the simulated machine-wide snapshot.
static std::vector<DWORD> snapshot;
static std::size_t nextEntry;
static std::set<DWORD> attempted;
static bool debugEnabled = false;
static bool restored = false;
static int tokenOpens = 0;
static bool backgroundStopped = false;

static BOOL TestClose(HANDLE) { SetLastError(ERROR_INVALID_HANDLE); return TRUE; }
static BOOL TestOpenToken(HANDLE, DWORD, PHANDLE token) { ++tokenOpens; *token = reinterpret_cast<HANDLE>(500); return TRUE; }
static BOOL TestLookupPrivilege(LPCWSTR, LPCWSTR, PLUID luid) { luid->LowPart = 1; luid->HighPart = 0; return TRUE; }
static BOOL TestAdjustPrivileges(HANDLE, BOOL, PTOKEN_PRIVILEGES state, DWORD, PTOKEN_PRIVILEGES previous, PDWORD)
{
    if (previous)
    {
        previous->PrivilegeCount = scenario == "no-privilege" ? 0 : 1;
        previous->Privileges[0].Luid = state->Privileges[0].Luid;
        previous->Privileges[0].Attributes = 0;
        debugEnabled = scenario != "no-privilege";
        SetLastError(debugEnabled ? ERROR_SUCCESS : ERROR_NOT_ALL_ASSIGNED);
    }
    else { debugEnabled = false; restored = true; }
    return TRUE;
}
static HANDLE TestSnapshot(DWORD flags, DWORD)
{
    if (flags != TH32CS_SNAPPROCESS || scenario == "snapshot-failed")
    {
        SetLastError(ERROR_ACCESS_DENIED);
        return INVALID_HANDLE_VALUE;
    }
    snapshot.assign(alive.begin(), alive.end());
    nextEntry = 0;
    return reinterpret_cast<HANDLE>(1000);
}
static BOOL TestNext(HANDLE, LPPROCESSENTRY32 entry)
{
    if (scenario == "enumeration-failed" && nextEntry == 1) { SetLastError(ERROR_ACCESS_DENIED); return FALSE; }
    if (nextEntry >= snapshot.size()) { SetLastError(ERROR_NO_MORE_FILES); return FALSE; }
    entry->th32ProcessID = snapshot[nextEntry++];
    wcscpy_s(entry->szExeFile, L"AnyFSE.exe");
    return TRUE;
}
static BOOL TestFirst(HANDLE handle, LPPROCESSENTRY32 entry) { return TestNext(handle, entry); }
static HANDLE TestOpenProcess(DWORD access, BOOL, DWORD id)
{
    if (access == SYNCHRONIZE) return reinterpret_cast<HANDLE>(static_cast<ULONG_PTR>(id));
    if (access != (PROCESS_TERMINATE | SYNCHRONIZE)) { SetLastError(ERROR_ACCESS_DENIED); return nullptr; }
    if (id == 22 && scenario == "denied") { SetLastError(ERROR_ACCESS_DENIED); return nullptr; }
    if (id == 22 && scenario == "gone") { alive.erase(id); SetLastError(ERROR_INVALID_PARAMETER); return nullptr; }
    return reinterpret_cast<HANDLE>(static_cast<ULONG_PTR>(id));
}
static BOOL TestTerminate(HANDLE process, UINT)
{
    const DWORD id = static_cast<DWORD>(reinterpret_cast<ULONG_PTR>(process));
    attempted.insert(id);
    if (id == 22 && scenario == "terminate-denied") { SetLastError(ERROR_ACCESS_DENIED); return FALSE; }
    if (!(id == 22 && scenario == "timeout")) alive.erase(id);
    return TRUE;
}
static DWORD TestWait(HANDLE process, DWORD)
{
    // Deliberately clobber LastError: the termination error must have been captured already.
    SetLastError(ERROR_INVALID_FUNCTION);
    return alive.count(static_cast<DWORD>(reinterpret_cast<ULONG_PTR>(process))) ? WAIT_TIMEOUT : WAIT_OBJECT_0;
}

static HWND TestFindWindow(LPCWSTR, LPCWSTR) { return scenario == "background" ? reinterpret_cast<HWND>(1) : nullptr; }
static DWORD TestWindowThread(HWND, LPDWORD processId) { *processId = 11; return 100; }
static BOOL TestPostThread(DWORD thread, UINT message, WPARAM, LPARAM)
{
    CHECK(thread == 100);
    CHECK(message == WM_QUIT);
    backgroundStopped = true;
    alive.erase(11);
    return TRUE;
}

#define CloseHandle TestClose
#define OpenProcessToken TestOpenToken
#undef LookupPrivilegeValue
#define LookupPrivilegeValue TestLookupPrivilege
#define AdjustTokenPrivileges TestAdjustPrivileges
#define CreateToolhelp32Snapshot TestSnapshot
#undef Process32First
#define Process32First TestFirst
#undef Process32Next
#define Process32Next TestNext
#define OpenProcess TestOpenProcess
#define TerminateProcess TestTerminate
#define WaitForSingleObject TestWait
#undef FindWindow
#define FindWindow TestFindWindow
#define GetWindowThreadProcessId TestWindowThread
#undef PostThreadMessage
#define PostThreadMessage TestPostThread
#include "../src/Tools/Process.cpp"
#include "../src/AppInstaller/UninstallCleanup.cpp"

namespace Ally::Services
{
    bool DisableInjectorService()
    {
        if (scenario != "service-failed") return true;
        SetLastError(ERROR_SERVICE_REQUEST_TIMEOUT);
        return false;
    }
}

// Logging is inert so that tests neither create log files nor alter the mocked Win32 error state.
namespace AnyFSE::Logging
{
    Logger::Logger(const std::string &name) : m_loggerName(name) {}
    Logger LogManager::GetLogger(const std::string &name) { return Logger(name); }
    std::exception Logger::APIError(DWORD, const char *) { return std::runtime_error("mock Win32 error"); }
    void Logger::Debug(const char *, ...) {}
    void Logger::Info(const char *, ...) {}
    void Logger::Error(const char *, ...) {}
    void Logger::Error(const std::exception &, const char *, ...) {}
    void Logger::Warn(const std::exception &, const char *, ...) {}
}

static void CheckCleanup(const std::string &name)
{
    scenario = name;
    alive = { 11, 22 };
    attempted.clear();
    debugEnabled = restored = false;
    tokenOpens = 0;
    backgroundStopped = false;
    if (scenario == "empty") alive.clear();
    const bool succeeded = AnyFSE::Installer::UninstallCleanup::StopApplications();
    const DWORD error = GetLastError();
    const bool denied = scenario == "denied" || scenario == "terminate-denied";
    const bool enumerationFailed = scenario == "snapshot-failed" || scenario == "enumeration-failed";
    const bool expectedFailure = denied || enumerationFailed || scenario == "timeout" || scenario == "service-failed";
    REQUIRE_MESSAGE((succeeded != expectedFailure), "Wrong cleanup result");
    const DWORD expectedError = denied || enumerationFailed ? ERROR_ACCESS_DENIED : scenario == "timeout" ? ERROR_TIMEOUT
        : scenario == "service-failed" ? ERROR_SERVICE_REQUEST_TIMEOUT : ERROR_SUCCESS;
    REQUIRE_MESSAGE((error == expectedError),
        "Wrong cleanup error code");
    REQUIRE_MESSAGE((!debugEnabled && (restored || scenario == "no-privilege")), "Debug privilege was not restored");
    CHECK(tokenOpens == 1);
    CHECK(backgroundStopped == (scenario == "background"));
    if (enumerationFailed) REQUIRE_MESSAGE((attempted.empty()), "Used an incomplete process snapshot");
    else if (denied || scenario == "timeout") REQUIRE_MESSAGE((attempted.count(11) && alive.count(22)), "Did not try the other user's process");
    else REQUIRE_MESSAGE((alive.empty()), "A user's process remained running");
}

TEST_CASE("Process cleanup / success") { CheckCleanup("success"); }
TEST_CASE("Process cleanup / denied") { CheckCleanup("denied"); }
TEST_CASE("Process cleanup / terminate-denied") { CheckCleanup("terminate-denied"); }
TEST_CASE("Process cleanup / timeout") { CheckCleanup("timeout"); }
TEST_CASE("Process cleanup / gone") { CheckCleanup("gone"); }
TEST_CASE("Process cleanup / snapshot-failed") { CheckCleanup("snapshot-failed"); }
TEST_CASE("Process cleanup / enumeration-failed") { CheckCleanup("enumeration-failed"); }
TEST_CASE("Process cleanup / no-privilege") { CheckCleanup("no-privilege"); }
TEST_CASE("Process cleanup / empty") { CheckCleanup("empty"); }
TEST_CASE("Process cleanup / graceful background shutdown") { CheckCleanup("background"); }
TEST_CASE("Process cleanup / service failure is preserved") { CheckCleanup("service-failed"); }

TEST_CASE("Shared process cleanup does not request debug privilege")
{
    scenario = "success";
    alive = {11, 22};
    tokenOpens = 0;
    debugEnabled = restored = false;
    CHECK(AnyFSE::Tools::Process::KillAllByName(L"anyfse.EXE"));
    CHECK(tokenOpens == 0);
    CHECK_FALSE(debugEnabled);
    CHECK_FALSE(restored);
    CHECK(alive.empty());
}
