#include "doctest.h"
// Test command dispatch and SYSTEM-only execution without changing HKLM or launching tasks.
#include <windows.h>
#include <taskschd.h>
#include <sddl.h>
#include <comdef.h>
#include <cstring>
#include <map>
#include <memory>
#include <stdexcept>
#include <utility>
#include <iostream>
#include "Tools/Elevated.hpp"
#include "App/Constants.hpp"
#include "Logging/LogManager.hpp"

static bool systemAccount = true;
static bool tokenAccessible = true;
alignas(SID) static BYTE systemSid[SECURITY_MAX_SID_SIZE];
alignas(SID) static BYTE userSid[SECURITY_MAX_SID_SIZE];

static BOOL TestOpenToken(HANDLE, DWORD, PHANDLE token)
{
    if (!tokenAccessible) { SetLastError(ERROR_ACCESS_DENIED); return FALSE; }
    *token = reinterpret_cast<HANDLE>(42);
    return TRUE;
}
static BOOL TestTokenInformation(HANDLE, TOKEN_INFORMATION_CLASS, LPVOID buffer, DWORD, PDWORD required)
{
    *required = sizeof(TOKEN_USER);
    static_cast<TOKEN_USER *>(buffer)->User.Sid = systemAccount ? systemSid : userSid;
    return TRUE;
}
static BOOL TestClose(HANDLE handle) { return handle == reinterpret_cast<HANDLE>(42) ? TRUE : CloseHandle(handle); }

#define OpenProcessToken TestOpenToken
#define GetTokenInformation TestTokenInformation
#define CloseHandle TestClose
#include "../src/Tools/Elevated.cpp"
#include "../src/AppElevated/AppElevated.cpp"
#include "../src/AppElevated/AppElevated.Handlers.cpp"

namespace task = AnyFSE::AppElevated;

namespace AnyFSE::Configuration
{
    LogLevels Config::LogLevel = LogLevels::Disabled;
    std::wstring Config::LogPath;
    bool Config::IsConfigured() { return false; }
    bool Config::IsBackgroundEnabled() { return false; }

    void Config::Load()
    {
        throw std::runtime_error("Unexpected configuration load in the task test");
    }
}

namespace AnyFSE::Tools::Paths
{
    const std::filesystem::path &InstallPath() { throw std::runtime_error("Unexpected installation path lookup in the task test"); }
    const std::filesystem::path &DataPath() { throw std::runtime_error("Unexpected data path lookup in the task test"); }
}

namespace AnyFSE::Tools::Process
{
    DWORD StartProcess(const std::wstring &, const std::wstring &)
    {
        throw std::runtime_error("Unexpected process launch in the task test");
    }
}

namespace TestDevModeWrite
{
    static bool succeeds = true;
    static DWORD value = 0;
    static std::wstring key;
    static std::wstring valueName;
}

namespace AnyFSE::Tools::Registry
{
    DWORD ReadDWORD(const std::wstring &, const std::wstring &, DWORD)
    {
        throw std::runtime_error("Unexpected registry read in the task test");
    }
    bool ValueExists(const std::wstring &, const std::wstring &)
    {
        throw std::runtime_error("Unexpected registry query in the task test");
    }
    bool DeleteValue(const std::wstring &, const std::wstring &)
    {
        throw std::runtime_error("Unexpected registry deletion in the task test");
    }
    bool WriteDWORD(const std::wstring &key, const std::wstring &valueName, DWORD value, DWORD)
    {
        TestDevModeWrite::key = key;
        TestDevModeWrite::valueName = valueName;
        TestDevModeWrite::value = value;
        return TestDevModeWrite::succeeds;
    }
}

namespace AnyFSE::Logging
{
    Logger::Logger(const std::string &name) : m_loggerName(name) {}
    Logger LogManager::GetLogger(const std::string &name) { return Logger(name); }
    void LogManager::Initialize(const std::string &, LogLevels, const std::wstring &)
    {
        throw std::runtime_error("Unexpected log initialization in the task test");
    }
    void Logger::Error(const char *, ...) {}
    void Logger::Error(const std::exception &, const char *, ...) {}
}

TEST_CASE("SYSTEM Developer Mode handler writes the requested state and reports write failures")
{
    namespace c = AnyFSE::App::Constants;
    TestDevModeWrite::succeeds = true;
    for (bool enable : { false, true })
    {
        AnyFSE::AppElevated::SystemSetDevMode(enable);
        CHECK(TestDevModeWrite::key == c::AppModelUnlockRegKey);
        CHECK(TestDevModeWrite::valueName == c::AllowDevelopmentRegValue);
        CHECK(TestDevModeWrite::value == (enable ? 1u : 0u));
    }
    TestDevModeWrite::succeeds = false;
    CHECK_THROWS_AS(AnyFSE::AppElevated::SystemSetDevMode(true), std::runtime_error);
    TestDevModeWrite::succeeds = true;
}

struct TestCompletion
{
    std::wstring id;
    AnyFSE::Tools::Elevated::Handle event{ nullptr, CloseHandle };

    TestCompletion()
    {
        GUID request{};
        wchar_t text[39]{};
        TRY(CoCreateGuid(&request));
        REQUIRE_MESSAGE((StringFromGUID2(request, text, 39) != 0), "Cannot format test GUID");
        id.assign(text + 1, 36);
        event = AnyFSE::Tools::Elevated::CreateCompletionEvent(std::wstring(AnyFSE::App::Constants::EventPrefix) + id);
    }

    std::string Command(const char *command) const
    {
        return std::string(command) + " /event-" + Unicode::to_string(id);
    }
};

static bool Dispatch(const char *command)
{
    if (!command) return task::CallHandler(nullptr);
    TestCompletion completion;
    const bool success = task::CallHandler(completion.Command(command).c_str());
    if (success) REQUIRE_MESSAGE((WaitForSingleObject(completion.event.get(), 0) == WAIT_OBJECT_0), "Handler did not signal completion");
    return success;
}

TEST_CASE("Completion events belong to individual calls")
{
    TestCompletion first, second;
    int calls = 0;
    task::Register(L"Complete", [&]() { ++calls; });
    REQUIRE_MESSAGE((!task::CallHandler("/task-Complete") && calls == 0), "Handler executed without an event argument");
    REQUIRE_MESSAGE((WaitForSingleObject(first.event.get(), 0) == WAIT_TIMEOUT), "Completion event was initially signaled");
    REQUIRE_MESSAGE((task::CallHandler(first.Command("/task-Complete").c_str()) && calls == 1), "Handler failed with an existing event");
    REQUIRE_MESSAGE((WaitForSingleObject(first.event.get(), 0) == WAIT_OBJECT_0), "First completion was not signaled");
    REQUIRE_MESSAGE((WaitForSingleObject(second.event.get(), 0) == WAIT_TIMEOUT), "Different call's event was signaled");
    task::Register(L"Complete", [&]() { ++calls; throw std::runtime_error("Expected failure"); });
    REQUIRE_MESSAGE((!task::CallHandler(second.Command("/task-Complete").c_str()) && calls == 2), "Handler failure was not logged as failure");
    REQUIRE_MESSAGE((WaitForSingleObject(second.event.get(), 0) == WAIT_OBJECT_0), "Failed handler did not signal completion");
    task::Register(L"\u0417\u0430\u0434\u0430\u0447\u0430", [&]() { ++calls; });
    REQUIRE_MESSAGE((Dispatch(u8"/task-\u0417\u0430\u0434\u0430\u0447\u0430") && calls == 3), "UTF-8 command was not decoded to its wide handler name");
    first.event.reset();
    REQUIRE_MESSAGE((!task::CallHandler(first.Command("/task-Complete").c_str()) && calls == 3), "Handler executed after its event was closed");
}

struct ComCounts
{
    ULONG references = 0;
    int destroyed = 0;
};

class TestUnknown : public IUnknown
{
    ComCounts &m_counts;

public:
    explicit TestUnknown(ComCounts &counts) : m_counts(counts) { ++m_counts.references; }
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid, void **result) override
    {
        if (!result) return E_POINTER;
        *result = nullptr;
        if (iid != __uuidof(IUnknown)) return E_NOINTERFACE;
        *result = static_cast<IUnknown *>(this);
        AddRef();
        return S_OK;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return ++m_counts.references; }
    ULONG STDMETHODCALLTYPE Release() override
    {
        const ULONG references = --m_counts.references;
        if (!references)
        {
            ++m_counts.destroyed;
            delete this;
        }
        return references;
    }
};

static HRESULT CreateTestUnknown(REFIID iid, void **result, ComCounts &counts)
{
    TestUnknown *object = new TestUnknown(counts);
    const HRESULT status = object->QueryInterface(iid, result);
    object->Release();
    return status;
}

TEST_CASE("COM pointers manage interface ownership")
{
    ComCounts first, second;
    {
        Com::Ptr<IUnknown> pointer;
        REQUIRE_MESSAGE((!pointer && pointer.Get() == nullptr), "COM pointer is not initially empty");
        TRY(CreateTestUnknown(IID_PPV_ARGS(&pointer), first));
        REQUIRE_MESSAGE((pointer && first.references == 1), "COM output parameter did not transfer ownership");
        pointer->AddRef();
        pointer->Release();
        Com::Ptr<IUnknown> queried;
        TRY(pointer.As(&queried));
        REQUIRE_MESSAGE((queried.Get() == pointer.Get() && first.references == 2), "As did not acquire an interface reference");
        Com::Ptr<IUnknown> moved(std::move(pointer));
        REQUIRE_MESSAGE((!pointer && moved.Get() == queried.Get() && first.references == 2), "Move construction changed ownership");
        TRY(CreateTestUnknown(IID_PPV_ARGS(&pointer), second));
        pointer = std::move(moved);
        REQUIRE_MESSAGE((!moved && second.destroyed == 1 && first.references == 2), "Move assignment leaked or lost a reference");
        pointer = std::move(pointer);
        REQUIRE_MESSAGE((pointer && first.references == 2), "Self move lost a reference");
        Com::Ptr<IClassFactory> unsupported;
        REQUIRE_MESSAGE((pointer.As(&unsupported) == E_NOINTERFACE && !unsupported), "As accepted an unsupported interface");
        REQUIRE_MESSAGE((moved.As(&unsupported) == E_POINTER && !unsupported), "As accepted an empty source");
        TRY(CreateTestUnknown(IID_PPV_ARGS(&queried), second));
        REQUIRE_MESSAGE((first.references == 1 && second.references == 1), "Output parameter did not release its previous interface");
    }
    REQUIRE_MESSAGE((first.references == 0 && first.destroyed == 1 && second.references == 0 && second.destroyed == 2),
        "COM pointer destruction leaked or released an interface twice");
}

TEST_CASE("HRESULT macros evaluate once and report the call site")
{
    int evaluations = 0;
    if (true)
        TRY((++evaluations, S_FALSE));
    else
        REQUIRE_MESSAGE((false), "TRY breaks if/else");
    REQUIRE_MESSAGE((evaluations == 1), "TRY evaluated its argument more than once");
    bool failureReported = false;
    const int failureLine = __LINE__ + 3;
    try
    {
        TRY((++evaluations, E_FAIL));
    }
    catch (const std::runtime_error &error)
    {
        const std::string message(error.what());
        REQUIRE_MESSAGE((message.find(std::string(__FILE__) + ":" + std::to_string(failureLine) + ":") != std::string::npos),
            "TRY did not report its call site");
        REQUIRE_MESSAGE((message.find(std::to_string(static_cast<unsigned long>(E_FAIL))) != std::string::npos), "TRY did not report HRESULT");
        failureReported = true;
    }
    REQUIRE_MESSAGE((failureReported && evaluations == 2), "TRY did not throw or evaluated a failure more than once");

    evaluations = 0;
    if (true)
        TRY_IGNORE((++evaluations, HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND)), ERROR_FILE_NOT_FOUND);
    else
        REQUIRE_MESSAGE((false), "TRY_IGNORE breaks if/else");
    TRY_IGNORE((++evaluations, S_FALSE), ERROR_FILE_NOT_FOUND);
    REQUIRE_MESSAGE((evaluations == 2), "TRY_IGNORE evaluated its command more than once");
    failureReported = false;
    const int ignoredFailureLine = __LINE__ + 3;
    try
    {
        TRY_IGNORE((++evaluations, E_ACCESSDENIED), ERROR_FILE_NOT_FOUND);
    }
    catch (const std::runtime_error &error)
    {
        const std::string message(error.what());
        REQUIRE_MESSAGE((message.find(std::string(__FILE__) + ":" + std::to_string(ignoredFailureLine) + ":") != std::string::npos),
            "TRY_IGNORE did not report its call site");
        REQUIRE_MESSAGE((message.find(std::to_string(static_cast<unsigned long>(E_ACCESSDENIED))) != std::string::npos), "TRY_IGNORE did not report HRESULT");
        failureReported = true;
    }
    REQUIRE_MESSAGE((failureReported && evaluations == 3), "TRY_IGNORE suppressed another failure or repeated its command");
}

TEST_CASE("Elevated and SYSTEM commands use separate handlers")
{
    systemAccount = tokenAccessible = true;
    DWORD size = sizeof(systemSid);
    REQUIRE_MESSAGE((CreateWellKnownSid(WinLocalSystemSid, nullptr, systemSid, &size)), "Cannot create SYSTEM test SID");
    size = sizeof(userSid);
    REQUIRE_MESSAGE((CreateWellKnownSid(WinBuiltinUsersSid, nullptr, userSid, &size)), "Cannot create user test SID");
    namespace c = AnyFSE::App::Constants;
    int state = -1;
    int calls = 0;
    task::Register(c::SystemDevModeEnable, [&]() { state = 1; ++calls; }, true);
    task::Register(c::SystemDevModeDisable, [&]() { state = 0; ++calls; }, true);
    int elevatedCalls = 0;
    task::Register(c::ElevatedStartLauncher, [&]() { ++elevatedCalls; });
    task::Register(c::SystemDevModeEnable, [&]() { ++elevatedCalls; });
    REQUIRE_MESSAGE((task::IsTask("/task-StartLauncher") && !task::IsSystemTask("/task-StartLauncher")), "Wrong elevated prefix");
    REQUIRE_MESSAGE((task::IsSystemTask("/systemtask-devmode-enable") && !task::IsTask("/systemtask-devmode-enable")), "Wrong SYSTEM prefix");
    REQUIRE_MESSAGE((Dispatch("/task-StartLauncher") && elevatedCalls == 1), "Elevated command was not dispatched");
    REQUIRE_MESSAGE((Dispatch("/task-devmode-enable") && elevatedCalls == 2 && calls == 0), "Handler principal was not isolated");
    REQUIRE_MESSAGE((!Dispatch("/systemtask-StartLauncher")), "SYSTEM prefix executed an ordinary handler");
    REQUIRE_MESSAGE((!Dispatch("/task-devmode-disable") && calls == 0), "Ordinary prefix executed a SYSTEM handler");
    REQUIRE_MESSAGE((std::wstring(c::AnyFseTaskArgument) == L"/task-$(Arg0) /event-$(Arg1)"
        && std::wstring(c::SystemHelperTaskArguments) == L"/systemtask-$(Arg0) /event-$(Arg1)"), "Task actions do not substitute command arguments");

    REQUIRE_MESSAGE((Dispatch("/systemtask-devmode-enable") && state == 1), "Enable command was not dispatched");
    REQUIRE_MESSAGE((Dispatch("/systemtask-devmode-disable") && state == 0), "Disable command was not dispatched");
    REQUIRE_MESSAGE((calls == 2), "Wrong handler call count");
    const char *invalidArguments[] = { "/systemtask", "/systemtask{-devmode-enable}", "/systemtask -devmode-enable",
        "/systemtask-unknown", "/systemtask-devmode-enable /Settings", "/task", "/task-", "/task StartLauncher",
        "/task-{StartLauncher}", "/task-StartLauncher /Settings", "", nullptr };
    for (const char *argument : invalidArguments)
    {
        REQUIRE_MESSAGE((!Dispatch(argument)), "Malformed command was accepted");
        REQUIRE_MESSAGE((calls == 2), "Malformed command executed a handler");
    }
    systemAccount = false;
    REQUIRE_MESSAGE((!Dispatch("/systemtask-devmode-enable") && calls == 2), "Non-SYSTEM caller executed a handler");
    REQUIRE_MESSAGE((Dispatch("/task-StartLauncher") && elevatedCalls == 3), "Ordinary handler incorrectly required SYSTEM");
    systemAccount = true;
    tokenAccessible = false;
    REQUIRE_MESSAGE((!Dispatch("/systemtask-devmode-enable") && calls == 2), "Unverified caller executed a handler");
    tokenAccessible = true;
    task::Register(L"failure", []() { throw std::runtime_error("Expected handler failure"); }, true);
    REQUIRE_MESSAGE((!Dispatch("/systemtask-failure")), "Handler failure was ignored");
}
