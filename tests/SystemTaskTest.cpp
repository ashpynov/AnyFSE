#include "doctest.h"
// Test command dispatch and executable task definitions without changing HKLM or launching registered tasks.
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
#include <fstream>
#include "Tools/Elevated.hpp"
#include "Tools/Packages.hpp"
#include "App/Constants.hpp"
#include "Logging/LogManager.hpp"
#include "Configuration/Config.hpp"
#include "Configuration/EscalationProtection.hpp"
#include "Options/Options.hpp"

namespace AnyFSE::Configuration::EscalationProtection
{
    HRESULT Revoke() { return S_OK; }
}

#define SetInjectorEnabled SetInjectorEnabledViaScheduler
#include "../src/Tools/Elevated.cpp"
#undef SetInjectorEnabled
#include "../src/App/Task/Task.cpp"

namespace TestScheduledTask
{
    static int failureKind = 0;

    static HRESULT CreateInstance(REFCLSID, LPUNKNOWN, DWORD, REFIID, LPVOID *result)
    {
        *result = nullptr;
        if (failureKind == 1) throw _com_error(E_OUTOFMEMORY);
        if (failureKind == 2) throw 42;
        return E_ACCESSDENIED;
    }
}

#define CoCreateInstance TestScheduledTask::CreateInstance
#include "../src/Installer/ScheduledTask.cpp"
#undef CoCreateInstance

#include "../src/Tools/RegistryEx.cpp"

namespace task = AnyFSE::App::Task;
namespace scheduledTask = AnyFSE::Installer::ScheduledTask;
namespace tools = AnyFSE::Tools;

namespace TestOptions
{
    static HRESULT CallHandler(std::wstring_view command) { opt::Parse(command); return task::CallHandler(); }
    static bool IsTask(std::wstring_view command) { opt::Parse(command); return task::IsTask(); }
    static HRESULT Run(std::wstring_view command) { opt::Parse(command); return task::Run(); }
}

namespace TestRegistration
{
    static bool configured = false;
    bool userRegistered = true;
    bool installForAllUsers = true;
    bool hasInstallScope = true;
    std::wstring userId = L"test-user-id";
    static bool packageInstalled = false;
    static int packageRemovals = 0;
    static bool removalSucceeds = true;
    static const std::wstring PackageFamily = L"AnyFSE.TestFamily";
    static bool waitRequested = false;
    static bool allowConfigLoad = false;
    static int configLoads = 0;
    static int launcherSettingsLoads = 0;
    bool cleanupLaunch = false;
    namespace
    {
        int filterUpdates = 0;
        DWORD filterOptions = MAXDWORD;
    }
    static std::function<void(bool)> launch;
    static std::function<DWORD(const std::wstring &)> start;
    struct Scope
    {
        Scope() { filterUpdates = 0; filterOptions = MAXDWORD; }
        ~Scope()
        {
            configured = false; packageInstalled = false; waitRequested = false; allowConfigLoad = false;
            userRegistered = true; userId = L"test-user-id";
            installForAllUsers = true; hasInstallScope = true;
            cleanupLaunch = false;
            packageRemovals = 0; removalSucceeds = true;
            configLoads = 0; launcherSettingsLoads = 0; start = {}; launch = {};
            filterUpdates = 0; filterOptions = MAXDWORD;
            AnyFSE::Configuration::Config::AllyHidEnable = false;
        }
    };
}

namespace TestInjector
{
    DWORD asusState = SERVICE_RUNNING;
    DWORD injectorState = SERVICE_RUNNING;
    bool asusPresent = true;
    bool installed = true;
    bool succeeds = true;
    int creates = 0;
    int removes = 0;
    int stops = 0;
    bool startRequested = false;
    std::vector<std::wstring> profiles;
    std::wstring profilePath;
    std::vector<bool> requests;
    struct Scope
    {
        Scope()
        {
            asusState = injectorState = SERVICE_RUNNING;
            asusPresent = installed = succeeds = true;
            creates = removes = stops = 0;
            startRequested = false;
            profiles.clear(); profilePath.clear(); requests.clear();
        }
        ~Scope() { profiles.clear(); profilePath.clear(); requests.clear(); }
    };
}

namespace AnyFSE::Tools::Elevated
{
    bool SetInjectorEnabled(bool enabled)
    {
        TestInjector::requests.push_back(enabled);
        return true;
    }
}

namespace Ally::Services
{
    bool QueryState(const wchar_t *name, DWORD &state)
    {
        const bool asus = std::wstring(name) == AnyFSE::App::Constants::AsusOptimizationService;
        state = asus ? TestInjector::asusState : TestInjector::injectorState;
        const bool exists = asus ? TestInjector::asusPresent : TestInjector::installed;
        SetLastError(asus ? ERROR_ACCESS_DENIED : ERROR_SERVICE_DOES_NOT_EXIST);
        return exists;
    }
    bool CreateInjector(bool start)
    {
        ++TestInjector::creates;
        TestInjector::startRequested = start;
        SetLastError(ERROR_ACCESS_DENIED);
        return TestInjector::succeeds;
    }
    bool RemoveInjector() { ++TestInjector::removes; SetLastError(ERROR_ACCESS_DENIED); return TestInjector::succeeds; }
    bool StopInjector() { ++TestInjector::stops; SetLastError(ERROR_ACCESS_DENIED); return TestInjector::succeeds; }
}

#include "../src/App/Task/Task.Handlers.cpp"
#include "../src/App/Task/Task.ACSEInjector.cpp"
#include "../src/App/Task/Task.Handlers.DeviceForm.cpp"

namespace AnyFSE::Configuration
{
    LauncherConfig Config::Launcher;
    bool Config::AllyHidEnable = false;
    LogLevels Config::LogLevel = LogLevels::Disabled;
    std::wstring Config::LogPath;
    bool Config::IsConfigured() { return TestRegistration::configured; }
    bool Config::IsBackgroundEnabled() { return false; }
    bool Config::LoadLauncherSettings() { ++TestRegistration::launcherSettingsLoads; return true; }

    void Config::Load()
    {
        ++TestRegistration::configLoads;
        if (TestRegistration::allowConfigLoad) return;
        throw std::runtime_error("Unexpected configuration load in the task test");
    }
}

namespace AnyFSE::Configuration::EscalationProtection
{
    DWORD Start(const std::wstring &, const std::wstring &, bool launcher)
    {
        CHECK(launcher);
        TestRegistration::launch(false);
        return ERROR_SUCCESS;
    }
}

namespace Ally
{
    bool SetACSEFilterOptions(DWORD options)
    {
        ++TestRegistration::filterUpdates;
        TestRegistration::filterOptions = options;
        return true;
    }
}

namespace AnyFSE::App::Launchers
{
    void StartLauncher(bool elevated) { TestRegistration::launch(elevated); }
    void LaunchStartupApps(bool asAdmin) { TestRegistration::launch(asAdmin); }
}

namespace AnyFSE::Tools::Paths
{
    const std::wstring &UserId() { return TestRegistration::userId; }
    const std::wstring &PackageFamilyName() { return TestRegistration::PackageFamily; }
    const std::filesystem::path &InstallPath()
    {
        if (!TestRegistration::start) throw std::runtime_error("Unexpected installation path lookup in the task test");
        static const std::filesystem::path path = L"C:\\Program Files\\AnyFSE";
        return path;
    }
    const std::filesystem::path &DataPath() { throw std::runtime_error("Unexpected data path lookup in the task test"); }
}

namespace AnyFSE::Tools::Packages
{
    bool RemovePackage(const std::wstring &family, bool preserveData)
    {
        CHECK(family == TestRegistration::PackageFamily);
        CHECK(preserveData);
        ++TestRegistration::packageRemovals;
        return TestRegistration::removalSucceeds;
    }

    bool IsPackageInstalled(const std::wstring &family, bool allUsers)
    {
        CHECK(family == TestRegistration::PackageFamily);
        CHECK_FALSE(allUsers);
        return TestRegistration::packageInstalled;
    }
}

namespace AnyFSE::Tools::Process
{
    DWORD StartProcess(const std::wstring &executable, const std::wstring &arguments, bool wait)
    {
        if (!TestRegistration::start) throw std::runtime_error("Unexpected process launch in the task test");
        const wchar_t *expected = TestRegistration::cleanupLaunch ? L"C:\\Program Files\\AnyFSE\\unins000.exe" : L"C:\\Program Files\\AnyFSE\\AnyFSE.exe";
        CHECK(executable == expected);
        TestRegistration::waitRequested = wait;
        return TestRegistration::start(arguments);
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
    bool KeyExists(const std::wstring &key)
    {
        CHECK(key == AnyFSE::App::Constants::UninstallAnyFseRegKey);
        return TestRegistration::hasInstallScope && TestRegistration::installForAllUsers;
    }
    HKEY GetRootKey(const std::wstring &, std::wstring &)
    {
        throw std::runtime_error("Unexpected registry key creation in the task test");
    }
    std::vector<std::wstring> SubKeys(const std::wstring &) { return TestInjector::profiles; }
    std::wstring ReadString(const std::wstring &, const std::wstring &, const std::wstring &) { return TestInjector::profilePath; }
    DWORD ReadDWORD(const std::wstring &key, const std::wstring &value, DWORD defaultValue)
    {
        throw std::runtime_error("Unexpected registry read in the task test");
    }
    bool ValueExists(const std::wstring &key, const std::wstring &value)
    {
        if (key == std::wstring(AnyFSE::App::Constants::AnyFseMachineRegKey) + L"\\Users")
        {
            CHECK(value == TestRegistration::userId);
            return TestRegistration::userRegistered;
        }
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
    void Logger::Info(const char *, ...) {}
    void Logger::Error(const std::exception &, const char *, ...) {}
}

TEST_CASE("Protected registry root grants users and owners inheritable read access")
{
    PSECURITY_DESCRIPTOR descriptor = nullptr;
    REQUIRE(ConvertStringSecurityDescriptorToSecurityDescriptor(
        L"O:BAG:BAD:P(A;CI;KA;;;SY)(A;CI;KA;;;BA)(A;CI;KR;;;BU)(A;CI;KR;;;OW)", SDDL_REVISION_1, &descriptor, nullptr));
    const std::unique_ptr<void, decltype(&LocalFree)> security(descriptor, LocalFree);
    PACL acl = nullptr;
    BOOL present = FALSE;
    BOOL defaulted = FALSE;
    REQUIRE(GetSecurityDescriptorDacl(descriptor, &present, &acl, &defaulted));
    REQUIRE(present);
    REQUIRE(acl != nullptr);
    bool ownerRead = false;
    bool usersRead = false;
    for (DWORD index = 0; index < acl->AceCount; ++index)
    {
        void *entry = nullptr;
        REQUIRE(GetAce(acl, index, &entry));
        const ACCESS_ALLOWED_ACE *ace = (const ACCESS_ALLOWED_ACE *)entry;
        REQUIRE(ace->Header.AceType == ACCESS_ALLOWED_ACE_TYPE);
        const bool owner = IsWellKnownSid((PSID)&ace->SidStart, WinCreatorOwnerRightsSid) != FALSE;
        const bool users = IsWellKnownSid((PSID)&ace->SidStart, WinBuiltinUsersSid) != FALSE;
        if (owner || users)
        {
            CHECK(ace->Mask == KEY_READ);
            CHECK((ace->Header.AceFlags & CONTAINER_INHERIT_ACE) != 0);
            ownerRead = ownerRead || owner;
            usersRead = usersRead || users;
        }
    }
    CHECK(ownerRead);
    CHECK(usersRead);
}

TEST_CASE("SYSTEM Developer Mode handler writes the requested state and reports write failures")
{
    namespace c = AnyFSE::App::Constants;
    const TestRegistration::Scope scope;
    TestRegistration::allowConfigLoad = true;
    TestDevModeWrite::succeeds = true;
    for (bool enable : { false, true })
    {
        CHECK((enable ? task::EnableDevMode() : task::DisableDevMode()) == S_OK);
        CHECK(TestDevModeWrite::key == c::AppModelUnlockRegKey);
        CHECK(TestDevModeWrite::valueName == c::AllowDevelopmentRegValue);
        CHECK(TestDevModeWrite::value == (enable ? 1u : 0u));
    }
    TestDevModeWrite::succeeds = false;
    SetLastError(ERROR_ACCESS_DENIED);
    CHECK(task::EnableDevMode() == HRESULT_FROM_WIN32(ERROR_ACCESS_DENIED));
    SetLastError(ERROR_ACCESS_DENIED);
    CHECK(task::DisableDevMode() == HRESULT_FROM_WIN32(ERROR_ACCESS_DENIED));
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

    std::wstring Command(const wchar_t *command) const
    {
        return std::wstring(command) + L" /event=" + id;
    }
};

TEST_CASE("Launcher and startup tasks call application methods before signaling completion")
{
    const TestRegistration::Scope scope;
    TestCompletion completion;
    TestRegistration::allowConfigLoad = true;
    int calls = 0;
    bool startup = false;
    TestRegistration::launch = [&](bool elevated)
    {
        ++calls;
        CHECK(elevated == startup);
        CHECK(TestRegistration::configLoads == 1);
        CHECK(TestRegistration::launcherSettingsLoads == (startup ? 0 : 1));
        CHECK(WaitForSingleObject(completion.event.get(), 0) == WAIT_TIMEOUT);
    };
    SUBCASE("Launcher")
    {
        CHECK(TestOptions::Run(completion.Command(L"/task=StartLauncher")) == S_OK);
    }
    SUBCASE("Startup applications")
    {
        startup = true;
        CHECK(TestOptions::Run(completion.Command(L"/task=StartupApps")) == S_OK);
    }
    CHECK(calls == 1);
    CHECK(WaitForSingleObject(completion.event.get(), 0) == WAIT_OBJECT_0);
}

static bool Dispatch(const wchar_t *command)
{
    if (!command) return SUCCEEDED(TestOptions::CallHandler(std::wstring(L"")));
    TestCompletion completion;
    const bool success = SUCCEEDED(TestOptions::CallHandler(completion.Command(command)));
    if (success) REQUIRE_MESSAGE((WaitForSingleObject(completion.event.get(), 0) == WAIT_OBJECT_0), "Handler did not signal completion");
    return success;
}

TEST_CASE("Completion events belong to individual calls")
{
    TestCompletion first, second;
    int calls = 0;
    task::Register(L"Complete", [&]() { ++calls; return S_OK; });
    REQUIRE_MESSAGE((FAILED(TestOptions::CallHandler(std::wstring(L"/task=Complete"))) && calls == 0), "Handler executed without an event argument");
    REQUIRE_MESSAGE((WaitForSingleObject(first.event.get(), 0) == WAIT_TIMEOUT), "Completion event was initially signaled");
    REQUIRE_MESSAGE((TestOptions::CallHandler(first.Command(L"/task=Complete")) == S_OK && calls == 1), "Handler failed with an existing event");
    REQUIRE_MESSAGE((WaitForSingleObject(first.event.get(), 0) == WAIT_OBJECT_0), "First completion was not signaled");
    REQUIRE_MESSAGE((WaitForSingleObject(second.event.get(), 0) == WAIT_TIMEOUT), "Different call's event was signaled");
    task::Register(L"Complete", [&]() -> HRESULT { ++calls; throw std::runtime_error("Expected failure"); });
    REQUIRE_MESSAGE((FAILED(TestOptions::CallHandler(second.Command(L"/task=Complete"))) && calls == 2), "Handler failure was not reported");
    REQUIRE_MESSAGE((WaitForSingleObject(second.event.get(), 0) == WAIT_OBJECT_0), "Failed handler did not signal completion");
    task::Register(L"\u0417\u0430\u0434\u0430\u0447\u0430", [&]() { ++calls; return S_OK; });
    REQUIRE_MESSAGE((Dispatch(L"/task=\u0417\u0430\u0434\u0430\u0447\u0430") && calls == 3), "Wide command did not preserve its Unicode handler name");
    first.event.reset();
    REQUIRE_MESSAGE((FAILED(TestOptions::CallHandler(first.Command(L"/task=Complete"))) && calls == 3), "Handler executed after its event was closed");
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
        *result = (IUnknown *)this;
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

TEST_CASE("HRESULT checks evaluate once and report the error code")
{
    int evaluations = 0;
    if (true)
        TRY((++evaluations, S_FALSE));
    else
        REQUIRE_MESSAGE((false), "TRY breaks if/else");
    REQUIRE_MESSAGE((evaluations == 1), "TRY evaluated its argument more than once");
    bool failureReported = false;
    try
    {
        TRY((++evaluations, E_FAIL));
    }
    catch (const std::runtime_error &error)
    {
        const std::string message(error.what());
        CHECK(message == "HRESULT error: " + std::to_string((unsigned long)E_FAIL));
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
    try
    {
        TRY_IGNORE((++evaluations, E_ACCESSDENIED), ERROR_FILE_NOT_FOUND);
    }
    catch (const std::runtime_error &error)
    {
        const std::string message(error.what());
        CHECK(message == "HRESULT error: " + std::to_string((unsigned long)E_ACCESSDENIED));
        failureReported = true;
    }
    REQUIRE_MESSAGE((failureReported && evaluations == 3), "TRY_IGNORE suppressed another failure or repeated its command");
}

TEST_CASE("Task commands share one dispatcher and reject malformed input")
{
    namespace c = AnyFSE::App::Constants;
    int state = -1;
    int calls = 0;
    int launcherCalls = 0;
    task::Register(c::SystemDevModeEnable, [&]() { state = 1; ++calls; return S_OK; });
    task::Register(c::SystemDevModeDisable, [&]() { state = 0; ++calls; return S_OK; });
    task::Register(c::ElevatedStartLauncher, [&]() { ++launcherCalls; return S_OK; });
    REQUIRE(TestOptions::IsTask(std::wstring(L"/task=StartLauncher /event=request")));
    REQUIRE(TestOptions::IsTask(std::wstring(L"/task=devmode-enable /event=request")));
    REQUIRE(Dispatch(L"/task=StartLauncher"));
    CHECK(launcherCalls == 1);
    REQUIRE(Dispatch(L"/task=devmode-enable"));
    CHECK(state == 1);
    REQUIRE(Dispatch(L"/task=devmode-disable"));
    CHECK(state == 0);
    CHECK(calls == 2);

    const wchar_t *invalidArguments[] = { L"/systemtask-devmode-enable", L"/task-StartLauncher", L"/task=unknown",
        L"/task", L"/task=", L"/task StartLauncher", L"/task={StartLauncher}", L"", nullptr };
    for (const wchar_t *argument : invalidArguments)
    {
        CHECK_FALSE(Dispatch(argument));
        CHECK(calls == 2);
        CHECK(launcherCalls == 1);
    }
    task::Register(L"failure", []() -> HRESULT { throw std::runtime_error("Expected handler failure"); });
    CHECK_FALSE(Dispatch(L"/task=failure"));
}

TEST_CASE("Task handlers accept protocol parameters in either order and preserve completion results")
{
    TestCompletion completion;
    int calls = 0;
    task::Register(L"Parsed", [&]() { ++calls; return S_FALSE; });
    std::wstring text;
    SUBCASE("Protocol and event before task")
    {
        text = L"anyfse:///? EVENT = " + completion.id + L" & TASK = Parsed /unrelated=value";
    }
    SUBCASE("Additional parameters and repeated task")
    {
        text = L"/task=unknown&task=Parsed?event=" + completion.id + L" /Settings";
    }
    const std::wstring command(text);
    CHECK(TestOptions::IsTask(command));
    CHECK(TestOptions::CallHandler(command) == S_FALSE);
    CHECK(calls == 1);
    CHECK(WaitForSingleObject(completion.event.get(), 0) == WAIT_OBJECT_0);
}

TEST_CASE("Empty event values do not execute task handlers")
{
    int calls = 0;
    task::Register(L"EmptyEvent", [&]() { ++calls; return S_OK; });
    CHECK_FALSE(TestOptions::IsTask(std::wstring(L"/task=EmptyEvent /event=")));
    CHECK_FALSE(TestOptions::IsTask(std::wstring(L"/task=EmptyEvent /event")));
    CHECK_FALSE(TestOptions::IsTask(std::wstring(L"/task=EmptyEvent")));
    CHECK_FALSE(TestOptions::IsTask(std::wstring(L"/event=request")));
    CHECK_FALSE(TestOptions::IsTask(std::wstring(L"/task= /event=request")));
    CHECK_FALSE(TestOptions::IsTask(std::wstring(L"/task=RegisterDialog")));
    CHECK(calls == 0);
}

TEST_CASE("Task registration catches failures and sets a Win32 error without registering a task")
{
    SUBCASE("HRESULT failure") { TestScheduledTask::failureKind = 0; }
    SUBCASE("COM wrapper exception") { TestScheduledTask::failureKind = 1; }
    SUBCASE("Unknown exception") { TestScheduledTask::failureKind = 2; }
    for (const bool runAsSystem : {false, true})
    {
        SetLastError(ERROR_SUCCESS);
        CHECK_FALSE(AnyFSE::Installer::ScheduledTask::Register(L"TestTask", L"C:\\AnyFSE", runAsSystem));
        CHECK(GetLastError() == ERROR_INSTALL_FAILURE);
    }
}

TEST_CASE("Executable tasks share the commands while preserving queued execution and different principals")
{
    namespace c = AnyFSE::App::Constants;

    for (const bool runAsSystem : {false, true})
    {
        Com::Scope com;
        Com::Ptr<ITaskService> scheduler;
        Com::Ptr<ITaskDefinition> definition;
        Com::Ptr<ITaskSettings> settings;
        Com::Ptr<IPrincipal> principal;
        Com::Ptr<IActionCollection> actions;
        Com::Ptr<IAction> action;
        Com::Ptr<IExecAction> executableAction;
        Com::Ptr<ITriggerCollection> triggers;
        _bstr_t executable;
        _bstr_t data;
        _bstr_t directory;
        _bstr_t identity;
        alignas(SID) BYTE principalSid[SECURITY_MAX_SID_SIZE]{};
        wchar_t principalDomain[256]{};
        DWORD principalSidSize = sizeof(principalSid);
        DWORD principalDomainSize = sizeof(principalDomain) / sizeof(principalDomain[0]);
        SID_NAME_USE principalType{};
        TASK_INSTANCES_POLICY policy = TASK_INSTANCES_PARALLEL;
        TASK_ACTION_TYPE actionType = TASK_ACTION_EXEC;
        TASK_RUNLEVEL_TYPE runLevel = TASK_RUNLEVEL_LUA;
        LONG actionCount = 0;
        LONG triggerCount = 0;
        const wchar_t *arguments = scheduledTask::AnyFseTaskArgument;

        TRY(CoCreateInstance(CLSID_TaskScheduler, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&scheduler)));
        TRY(scheduler->NewTask(0, &definition));
        AnyFSE::Installer::ScheduledTask::ConfigureDefinition(definition.Get(), L"C:\\Program Files\\AnyFSE", runAsSystem);
        TRY(definition->get_Settings(&settings));
        TRY(settings->get_MultipleInstances(&policy));
        TRY(definition->get_Principal(&principal));
        TRY(principal->get_RunLevel(&runLevel));
        if (runAsSystem) TRY(principal->get_UserId(identity.GetAddress()));
        else TRY(principal->get_GroupId(identity.GetAddress()));
        TRY(LookupAccountName(nullptr, identity, principalSid, &principalSidSize, principalDomain, &principalDomainSize, &principalType)
            ? S_OK : HRESULT_FROM_WIN32(GetLastError()));
        TRY(definition->get_Actions(&actions));
        TRY(actions->get_Count(&actionCount));
        TRY(actions->get_Item(1, &action));
        TRY(action->get_Type(&actionType));
        TRY(action.As(&executableAction));
        TRY(executableAction->get_Path(executable.GetAddress()));
        TRY(executableAction->get_Arguments(data.GetAddress()));
        TRY(executableAction->get_WorkingDirectory(directory.GetAddress()));
        TRY(definition->get_Triggers(&triggers));
        TRY(triggers->get_Count(&triggerCount));

        CHECK(policy == TASK_INSTANCES_QUEUE);
        CHECK(runLevel == TASK_RUNLEVEL_HIGHEST);
        CHECK(IsWellKnownSid(principalSid, runAsSystem ? WinLocalSystemSid : WinBuiltinUsersSid));
        CHECK(actionCount == 1);
        CHECK(actionType == TASK_ACTION_EXEC);
        CHECK(std::wstring((const wchar_t *)executable) == L"C:\\Program Files\\AnyFSE\\AnyFSE.exe");
        CHECK(std::wstring((const wchar_t *)directory) == L"C:\\Program Files\\AnyFSE");
        CHECK(std::wstring((const wchar_t *)data) == arguments);
        CHECK(triggerCount == (runAsSystem ? 0 : 2));
    }
}

TEST_CASE("Task dispatcher parses task parameters and automatic startup")
{
    CHECK(TestOptions::Run(std::wstring(scheduledTask::AnyFseTaskArgument)) == S_OK);
    CHECK(TestOptions::IsTask(std::wstring(scheduledTask::AnyFseTaskArgument)));
    CHECK_FALSE(TestOptions::IsTask(std::wstring(L"/task= /event=")));
    CHECK_FALSE(TestOptions::IsTask(std::wstring(L"anyfse:///? EVENT = & TASK = ")));
    CHECK_FALSE(TestOptions::IsTask(std::wstring(L"/task=")));
    CHECK_FALSE(TestOptions::IsTask(std::wstring(L"")));
    CHECK_FALSE(TestOptions::IsTask(std::wstring(L"/systemtask-devmode-enable")));
}

TEST_CASE("Background handler loads configuration itself and task dispatch does not load it twice")
{
    const TestRegistration::Scope scope;
    const TestInjector::Scope injector;
    TestRegistration::allowConfigLoad = true;
    TestRegistration::configured = true;
    SUBCASE("Direct handler")
    {
        CHECK(task::StartBackground() == S_OK);
        CHECK(TestRegistration::configLoads == 1);
    }
    SUBCASE("Automatic startup")
    {
        CHECK(TestOptions::Run(std::wstring(scheduledTask::AnyFseTaskArgument)) == S_OK);
        CHECK(TestRegistration::configLoads == 1);
    }
    SUBCASE("Explicit background task")
    {
        TestCompletion completion;
        CHECK(TestOptions::Run(completion.Command(L"/task=Background")) == S_OK);
        CHECK(TestRegistration::configLoads == 1);
        CHECK(WaitForSingleObject(completion.event.get(), 0) == WAIT_OBJECT_0);
    }
    SUBCASE("No configuration")
    {
        TestRegistration::configured = false;
        CHECK(task::StartBackground() == S_OK);
        CHECK(TestRegistration::configLoads == 0);
    }
    CHECK(TestRegistration::filterUpdates == 1);
    CHECK(TestRegistration::filterOptions == 0);
    REQUIRE(TestInjector::requests.size() == 1);
    CHECK_FALSE(TestInjector::requests.front());
}

TEST_CASE("Automatic background startup silently registers a new user before checking configuration")
{
    const TestRegistration::Scope scope;
    const TestInjector::Scope injector;
    TestRegistration::userRegistered = false;
    int registrations = 0;
    DWORD registrationError = ERROR_SUCCESS;
    SUBCASE("Registration succeeds without an existing configuration") {}
    SUBCASE("Registration fails") { registrationError = ERROR_INSTALL_FAILURE; }
    SUBCASE("An existing value with an empty path disables automatic registration") { TestRegistration::userRegistered = true; }
    SUBCASE("Only-for-me mode disables automatic registration") { TestRegistration::installForAllUsers = false; }
    SUBCASE("No common uninstall entry disables automatic registration") { TestRegistration::hasInstallScope = false; }
    const bool shouldRegister = !TestRegistration::userRegistered && TestRegistration::installForAllUsers && TestRegistration::hasInstallScope;
    TestRegistration::start = [&](const std::wstring &arguments)
    {
        ++registrations;
        CHECK(arguments == AnyFSE::App::Constants::RegisterSilentArguments);
        CHECK(TestRegistration::waitRequested);
        CHECK(TestRegistration::configLoads == 0);
        CHECK(TestRegistration::packageRemovals == 0);
        if (registrationError == ERROR_SUCCESS) TestRegistration::userRegistered = true;
        return registrationError;
    };
    const HRESULT result = TestOptions::Run(std::wstring(scheduledTask::AnyFseTaskArgument));
    CHECK(result == S_OK);
    CHECK(TestRegistration::filterUpdates == 1);
    if (!shouldRegister)
    {
        CHECK(registrations == 0);
    }
    else
    {
        CHECK(registrations == 1);
        CHECK(task::StartBackground() == S_OK);
        if (registrationError == ERROR_SUCCESS)
            CHECK(registrations == 1);
        else
            CHECK(registrations == 2);
    }
}

TEST_CASE("Shared user registry key grants everyone read and write without permission or ownership control")
{
    PSECURITY_DESCRIPTOR descriptor = nullptr;
    REQUIRE(ConvertStringSecurityDescriptorToSecurityDescriptor(
        L"D:P(A;;KA;;;SY)(A;;KA;;;BA)(A;;KRKW;;;WD)", SDDL_REVISION_1, &descriptor, nullptr));
    const std::unique_ptr<void, decltype(&LocalFree)> security(descriptor, LocalFree);
    PACL acl = nullptr;
    BOOL present = FALSE;
    BOOL defaulted = FALSE;
    REQUIRE(GetSecurityDescriptorDacl(descriptor, &present, &acl, &defaulted));
    REQUIRE(present);
    REQUIRE(acl != nullptr);
    bool everyoneWrite = false;
    for (DWORD index = 0; index < acl->AceCount; ++index)
    {
        void *entry = nullptr;
        REQUIRE(GetAce(acl, index, &entry));
        const ACCESS_ALLOWED_ACE *ace = (const ACCESS_ALLOWED_ACE *)entry;
        if (IsWellKnownSid((PSID)&ace->SidStart, WinWorldSid))
        {
            CHECK(ace->Mask == (KEY_READ | KEY_WRITE));
            CHECK((ace->Mask & (WRITE_DAC | WRITE_OWNER | DELETE)) == 0);
            everyoneWrite = true;
        }
    }
    CHECK(everyoneWrite);
}

TEST_CASE("Background activation applies the user's suppression mask even without a listener")
{
    const TestRegistration::Scope scope;
    const TestInjector::Scope injector;
    TestRegistration::allowConfigLoad = true;
    TestRegistration::configured = true;
    AnyFSE::Configuration::Config::AllyHidEnable = true;
    CHECK(task::StartBackground() == S_OK);
    CHECK(TestRegistration::filterOptions == ACSEFilter::Config::AllSuppressionOptions);
    AnyFSE::Configuration::Config::AllyHidEnable = false;
    CHECK(task::StartBackground() == S_OK);
    CHECK(TestRegistration::filterOptions == 0);
    CHECK(TestRegistration::filterUpdates == 2);
    CHECK(TestInjector::requests == std::vector<bool>{true, false});
}

TEST_CASE("Injector requests reconcile installed and running service states")
{
    const TestInjector::Scope scope;
    SUBCASE("Already running") { CHECK(task::EnableInjector() == S_OK); }
    SUBCASE("Missing ASUS or access failure removes injector")
    {
        TestInjector::asusPresent = false;
        CHECK(task::EnableInjector() == S_OK);
        CHECK(TestInjector::removes == 1);
    }
    SUBCASE("Install and start")
    {
        TestInjector::installed = false;
        CHECK(task::EnableInjector() == S_OK);
        CHECK(TestInjector::creates == 1);
        CHECK(TestInjector::startRequested);
    }
    SUBCASE("Start installed service")
    {
        TestInjector::injectorState = SERVICE_STOPPED;
        CHECK(task::EnableInjector() == S_OK);
        CHECK(TestInjector::creates == 1);
        CHECK(TestInjector::startRequested);
    }
    SUBCASE("Install without starting when ASUS is stopped")
    {
        TestInjector::installed = false;
        TestInjector::asusState = SERVICE_STOPPED;
        CHECK(task::EnableInjector() == S_OK);
        CHECK(TestInjector::creates == 1);
        CHECK_FALSE(TestInjector::startRequested);
    }
    SUBCASE("Stop without deleting when ASUS is stopping")
    {
        TestInjector::asusState = SERVICE_STOP_PENDING;
        CHECK(task::EnableInjector() == S_OK);
        CHECK(TestInjector::stops == 1);
        CHECK(TestInjector::removes == 0);
    }
    SUBCASE("Disable absent injector")
    {
        TestInjector::installed = false;
        CHECK(task::DisableInjector() == S_OK);
        CHECK(TestInjector::removes == 0);
    }
    SUBCASE("Disable without demand")
    {
        CHECK(task::DisableInjector() == S_OK);
        CHECK(TestInjector::removes == 1);
    }
    SUBCASE("Service operation failures propagate")
    {
        TestInjector::succeeds = false;
        CHECK(task::DisableInjector() == HRESULT_FROM_WIN32(ERROR_ACCESS_DENIED));
    }
}

TEST_CASE("Injector search accepts only exact package names and a boolean true")
{
    namespace fs = std::filesystem;
    namespace c = AnyFSE::App::Constants;
    const TestInjector::Scope scope;
    const fs::path root = fs::path(__FILE__).parent_path().parent_path() / L"build/tests/injector-profiles";
    fs::remove_all(root);
    fs::create_directories(root);
    const fs::path packages = root / task::ProfilePackagesPath;
    const std::wstring prefix(c::PackageNamePrefix);
    const std::wstring suffix = std::wstring(L"_") + c::PackagePublisherId;
    const std::wstring valid = prefix + L"0000000000000001" + suffix;
    const auto write = [&](const std::wstring &name, const std::string &content)
    {
        const fs::path directory = packages / name / c::AppLocalStateDirectory;
        fs::create_directories(directory);
        std::ofstream(directory / c::AnyFseConfigFile) << content;
    };
    CHECK_FALSE(task::HasInjectorConfig(packages));
    for (const std::wstring &name : {prefix + L"1" + suffix, prefix + L"000000000000000g" + suffix,
        prefix + L"0000000000000001" + suffix + L"x", std::wstring(c::HomeAppPackageNamePrefix) + L"0000000000000001" + suffix})
        write(name, R"({"AllyHid":{"Enable":true}})");
    CHECK_FALSE(task::HasInjectorConfig(packages));
    for (const std::string &content : {std::string("{"), std::string("{}"), std::string(R"({"AllyHid":{"Enable":false}})"),
        std::string(R"({"AllyHid":{"Enable":1}})"), std::string(R"({"AllyHid":{"Enable":"true"}})")})
    {
        write(valid, content);
        CHECK_FALSE(task::HasInjectorConfig(packages));
    }
    write(valid, R"({"AllyHid":{"Enable":true}})");
    CHECK(task::HasInjectorConfig(packages));
    TestInjector::profiles = {L"other-user"};
    TestInjector::profilePath = root.wstring();
    TestInjector::injectorState = SERVICE_STOPPED;
    CHECK(task::DisableInjector() == S_OK);
    CHECK(TestInjector::creates == 1);
    CHECK(TestInjector::startRequested);
    CHECK(TestInjector::removes == 0);
    fs::remove_all(root);
}

TEST_CASE("Silent registration waits for AnyFSE and uses dispatcher completion notification")
{
    const TestRegistration::Scope scope;
    TestCompletion completion;
    std::wstring arguments;
    bool launchSucceeds = true;
    bool launched = false;
    bool completionExpected = false;
    TestRegistration::start = [&](const std::wstring &value)
    {
        launched = true;
        CHECK(WaitForSingleObject(completion.event.get(), 0) == WAIT_TIMEOUT);
        arguments = value;
        if (!launchSucceeds) return DWORD{ERROR_ACCESS_DENIED};
        return DWORD{ERROR_SUCCESS};
    };
    SUBCASE("Dialog")
    {
        completionExpected = true;
        CHECK(TestOptions::Run(completion.Command(L"/task=RegisterDialog")) == S_OK);
        CHECK(arguments == AnyFSE::App::Constants::RegisterArgument);
        CHECK_FALSE(TestRegistration::waitRequested);
    }
    SUBCASE("Existing configuration")
    {
        TestRegistration::configured = true;
        completionExpected = true;
        CHECK(TestOptions::Run(completion.Command(L"/task=RegisterDialog")) == S_OK);
        CHECK(launched);
        CHECK(arguments == AnyFSE::App::Constants::RegisterArgument);
    }
    SUBCASE("Silent")
    {
        completionExpected = true;
        TestRegistration::start = [&](const std::wstring &value)
        {
            CHECK(TestRegistration::packageRemovals == 1);
            CHECK(WaitForSingleObject(completion.event.get(), 0) == WAIT_TIMEOUT);
            arguments = value;
            return DWORD{ERROR_SUCCESS};
        };
        CHECK(TestOptions::Run(completion.Command(L"/task=RegisterSilent")) == S_OK);
        CHECK(arguments == L"/register /silent");
        CHECK(TestRegistration::waitRequested);
    }
    SUBCASE("Package removal failure")
    {
        completionExpected = true;
        TestRegistration::removalSucceeds = false;
        CHECK(TestOptions::Run(completion.Command(L"/task=RegisterSilent")) == E_FAIL);
        CHECK(TestRegistration::packageRemovals == 1);
        CHECK_FALSE(launched);
    }
    SUBCASE("Child process failure")
    {
        completionExpected = true;
        TestRegistration::start = [&](const std::wstring &)
        {
            CHECK(TestRegistration::waitRequested);
            CHECK(WaitForSingleObject(completion.event.get(), 0) == WAIT_TIMEOUT);
            return DWORD{ERROR_INSTALL_FAILURE};
        };
        CHECK(TestOptions::Run(completion.Command(L"/task=RegisterSilent")) == HRESULT_FROM_WIN32(ERROR_INSTALL_FAILURE));
    }
    SUBCASE("Launch failure")
    {
        completionExpected = true;
        launchSucceeds = false;
        CHECK(TestOptions::Run(completion.Command(L"/task=RegisterSilent")) == HRESULT_FROM_WIN32(ERROR_ACCESS_DENIED));
        CHECK(TestRegistration::waitRequested);
    }
    SUBCASE("Missing event")
    {
        CHECK(FAILED(TestOptions::Run(std::wstring(L"/task=RegisterSilent"))));
        CHECK(arguments.empty());
    }
    CHECK(WaitForSingleObject(completion.event.get(), 0) == (completionExpected ? WAIT_OBJECT_0 : WAIT_TIMEOUT));
}

TEST_CASE("Shared cleanup starts full silent removal without checking installation state")
{
    const TestRegistration::Scope scope;
    TestRegistration::cleanupLaunch = true;
    HRESULT expected = S_OK;
    DWORD launchError = ERROR_SUCCESS;
    bool launched = false;
    SUBCASE("Start succeeds") {}
    SUBCASE("Cannot launch the uninstaller")
    {
        launchError = ERROR_FILE_NOT_FOUND;
        expected = HRESULT_FROM_WIN32(launchError);
    }
    TestRegistration::start = [&](const std::wstring &arguments)
    {
        launched = true;
        CHECK(arguments == L"/s /removeall");
        CHECK_FALSE(TestRegistration::waitRequested);
        return launchError;
    };
    CHECK(TestOptions::IsTask(L"/task=cleanup-shared /event="));
    CHECK(TestOptions::Run(L"/task=cleanup-shared /event=") == expected);
    CHECK(launched);
}

TEST_CASE("HasRegistration checks the user package independently of configuration")
{
    const TestRegistration::Scope scope;
    TestCompletion completion;
    SUBCASE("Package and configuration missing") {}
    SUBCASE("Configuration present, package missing") { TestRegistration::configured = true; }
    SUBCASE("Package present, configuration missing") { TestRegistration::packageInstalled = true; }
    SUBCASE("Package and configuration present")
    {
        TestRegistration::configured = true;
        TestRegistration::packageInstalled = true;
    }
    const HRESULT expected = TestRegistration::packageInstalled ? S_OK : S_FALSE;
    CHECK(TestOptions::Run(completion.Command(L"/task=HasRegistration")) == expected);
    CHECK(WaitForSingleObject(completion.event.get(), 0) == WAIT_OBJECT_0);
}

TEST_CASE("Run uses parsed task and event values with protocol arguments")
{
    const TestRegistration::Scope scope;
    TestCompletion completion;
    const std::wstring command(L"anyfse:///? EVENT = " + completion.id + L" & TASK = HasRegistration ");
    CHECK(TestOptions::IsTask(command));
    CHECK(TestOptions::Run(command) == S_FALSE);
    CHECK(WaitForSingleObject(completion.event.get(), 0) == WAIT_OBJECT_0);
}
