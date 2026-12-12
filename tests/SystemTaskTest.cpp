#include "doctest.h"
// Test command dispatch and COM task handlers without changing HKLM or launching registered tasks.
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
#include <atomic>
#include <vector>
#include "Tools/Elevated.hpp"
#include "App/Constants.hpp"
#include "Logging/LogManager.hpp"

#include "../src/Tools/Elevated.cpp"
#include "../src/AppTask/AppTask.cpp"
#include "../src/AppTask/AppTask.Com.cpp"
#include "../src/AppInstaller/ScheduledTask.cpp"

namespace task = AnyFSE::AppTask;

namespace TestRegistration
{
    static bool configured = false;
    static bool waitRequested = false;
    static std::function<DWORD(const std::wstring &)> start;
    struct Scope { ~Scope() { configured = false; waitRequested = false; start = {}; } };
}

#include "../src/AppTask/AppTask.Handlers.cpp"
#include "../src/AppTask/AppTask.Handlers.DeviceForm.cpp"

namespace AnyFSE::Configuration
{
    LogLevels Config::LogLevel = LogLevels::Disabled;
    std::wstring Config::LogPath;
    bool Config::IsConfigured() { return TestRegistration::configured; }
    bool Config::IsBackgroundEnabled() { return false; }

    void Config::Load()
    {
        throw std::runtime_error("Unexpected configuration load in the task test");
    }
}

namespace AnyFSE::Tools::Paths
{
    const std::filesystem::path &InstallPath()
    {
        if (!TestRegistration::start) throw std::runtime_error("Unexpected installation path lookup in the task test");
        static const std::filesystem::path path = L"C:\\Program Files\\AnyFSE";
        return path;
    }
    const std::filesystem::path &DataPath() { throw std::runtime_error("Unexpected data path lookup in the task test"); }
}

namespace AnyFSE::Tools::Process
{
    DWORD StartProcess(const std::wstring &executable, const std::wstring &arguments, bool wait)
    {
        if (!TestRegistration::start) throw std::runtime_error("Unexpected process launch in the task test");
        CHECK(executable == L"C:\\Program Files\\AnyFSE\\AnyFSE.exe");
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

namespace TestTaskRegistry
{
    static std::function<bool(const std::wstring &, const std::wstring &, const std::wstring &)> write;
    static std::function<bool(const std::wstring &)> remove;
    struct Scope { ~Scope() { write = {}; remove = {}; } };
}

namespace AnyFSE::Tools::Registry
{
    bool WriteString(const std::wstring &key, const std::wstring &name, const std::wstring &value)
    {
        if (TestTaskRegistry::write) return TestTaskRegistry::write(key, name, value);
        throw std::runtime_error("Unexpected COM registration in the task definition test");
    }
    bool DeleteKey(const std::wstring &key)
    {
        if (TestTaskRegistry::remove) return TestTaskRegistry::remove(key);
        throw std::runtime_error("Unexpected COM unregistration in the task definition test");
    }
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
    void Logger::Info(const char *, ...) {}
    void Logger::Error(const std::exception &, const char *, ...) {}
}

TEST_CASE("SYSTEM Developer Mode handler writes the requested state and reports write failures")
{
    namespace c = AnyFSE::App::Constants;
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

    std::string Command(const char *command) const
    {
        return std::string(command) + " /event-" + Unicode::to_string(id);
    }
};

static bool Dispatch(const char *command)
{
    if (!command) return SUCCEEDED(task::CallHandler(nullptr));
    TestCompletion completion;
    const bool success = SUCCEEDED(task::CallHandler(completion.Command(command).c_str()));
    if (success) REQUIRE_MESSAGE((WaitForSingleObject(completion.event.get(), 0) == WAIT_OBJECT_0), "Handler did not signal completion");
    return success;
}

TEST_CASE("Completion events belong to individual calls")
{
    TestCompletion first, second;
    int calls = 0;
    task::Register(L"Complete", [&]() { ++calls; return S_OK; });
    REQUIRE_MESSAGE((FAILED(task::CallHandler("/task-Complete")) && calls == 0), "Handler executed without an event argument");
    REQUIRE_MESSAGE((WaitForSingleObject(first.event.get(), 0) == WAIT_TIMEOUT), "Completion event was initially signaled");
    REQUIRE_MESSAGE((task::CallHandler(first.Command("/task-Complete").c_str()) == S_OK && calls == 1), "Handler failed with an existing event");
    REQUIRE_MESSAGE((WaitForSingleObject(first.event.get(), 0) == WAIT_OBJECT_0), "First completion was not signaled");
    REQUIRE_MESSAGE((WaitForSingleObject(second.event.get(), 0) == WAIT_TIMEOUT), "Different call's event was signaled");
    task::Register(L"Complete", [&]() -> HRESULT { ++calls; throw std::runtime_error("Expected failure"); });
    REQUIRE_MESSAGE((FAILED(task::CallHandler(second.Command("/task-Complete").c_str())) && calls == 2), "Handler failure was not reported");
    REQUIRE_MESSAGE((WaitForSingleObject(second.event.get(), 0) == WAIT_OBJECT_0), "Failed handler did not signal completion");
    task::Register(L"\u0417\u0430\u0434\u0430\u0447\u0430", [&]() { ++calls; return S_OK; });
    REQUIRE_MESSAGE((Dispatch(u8"/task-\u0417\u0430\u0434\u0430\u0447\u0430") && calls == 3), "UTF-8 command was not decoded to its wide handler name");
    first.event.reset();
    REQUIRE_MESSAGE((FAILED(task::CallHandler(first.Command("/task-Complete").c_str())) && calls == 3), "Handler executed after its event was closed");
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
        CHECK(message == "HRESULT error: " + std::to_string(static_cast<unsigned long>(E_FAIL)));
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
        CHECK(message == "HRESULT error: " + std::to_string(static_cast<unsigned long>(E_ACCESSDENIED)));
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
    REQUIRE(task::IsTask("/task-StartLauncher"));
    REQUIRE(task::IsTask("/task-devmode-enable"));
    REQUIRE(Dispatch("/task-StartLauncher"));
    CHECK(launcherCalls == 1);
    REQUIRE(Dispatch("/task-devmode-enable"));
    CHECK(state == 1);
    REQUIRE(Dispatch("/task-devmode-disable"));
    CHECK(state == 0);
    CHECK(calls == 2);

    const char *invalidArguments[] = { "/systemtask-devmode-enable", "/task-unknown", "/task-devmode-enable /Settings",
        "/task", "/task-", "/task StartLauncher", "/task-{StartLauncher}", "/task-StartLauncher /Settings", "", nullptr };
    for (const char *argument : invalidArguments)
    {
        CHECK_FALSE(Dispatch(argument));
        CHECK(calls == 2);
        CHECK(launcherCalls == 1);
    }
    task::Register(L"failure", []() -> HRESULT { throw std::runtime_error("Expected handler failure"); });
    CHECK_FALSE(Dispatch("/task-failure"));
}

TEST_CASE("COM tasks share the handler and commands while preserving queued execution and different principals")
{
    namespace c = AnyFSE::App::Constants;
    namespace tc = AnyFSE::AppTask::Constants;
    for (const bool runAsSystem : {false, true})
    {
        Com::Scope com;
        Com::Ptr<ITaskService> scheduler;
        Com::Ptr<ITaskDefinition> definition;
        Com::Ptr<ITaskSettings> settings;
        Com::Ptr<IPrincipal> principal;
        Com::Ptr<IActionCollection> actions;
        Com::Ptr<IAction> action;
        Com::Ptr<IComHandlerAction> handler;
        Com::Ptr<ITriggerCollection> triggers;
        _bstr_t classId;
        _bstr_t data;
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
        const wchar_t *arguments = c::AnyFseTaskArgument;

        TRY(CoCreateInstance(CLSID_TaskScheduler, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&scheduler)));
        TRY(scheduler->NewTask(0, &definition));
        AnyFSE::ToolsEx::ScheduledTask::ConfigureDefinition(definition.Get(), runAsSystem);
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
        TRY(action.As(&handler));
        TRY(handler->get_ClassId(classId.GetAddress()));
        TRY(handler->get_Data(data.GetAddress()));
        TRY(definition->get_Triggers(&triggers));
        TRY(triggers->get_Count(&triggerCount));

        CHECK(policy == TASK_INSTANCES_QUEUE);
        CHECK(runLevel == TASK_RUNLEVEL_HIGHEST);
        CHECK(IsWellKnownSid(principalSid, runAsSystem ? WinLocalSystemSid : WinBuiltinUsersSid));
        CHECK(actionCount == 1);
        CHECK(actionType == TASK_ACTION_COM_HANDLER);
        CHECK(std::wstring(static_cast<const wchar_t *>(classId)) == tc::TaskHandlerClassIdText);
        CHECK(std::wstring(static_cast<const wchar_t *>(data)) == arguments);
        CHECK(triggerCount == (runAsSystem ? 0 : 2));
    }
}

TEST_CASE("COM handler registration enables surrogate activation and removes both registration keys")
{
    namespace tc = AnyFSE::AppTask::Constants;
    const TestTaskRegistry::Scope scope;
    std::map<std::pair<std::wstring, std::wstring>, std::wstring> values;
    std::vector<std::wstring> removed;
    bool failSurrogate = false;
    TestTaskRegistry::write = [&](const std::wstring &key, const std::wstring &name, const std::wstring &value)
    {
        values.insert_or_assign(std::make_pair(key, name), value);
        return !(failSurrogate && key == tc::TaskHandlerAppIdRegKey);
    };
    TestTaskRegistry::remove = [&](const std::wstring &key) { removed.push_back(key); return true; };
    SUBCASE("Registration and cleanup")
    {
        AnyFSE::ToolsEx::ScheduledTask::RegisterHandler(L"C:\\AnyFSE");
        AnyFSE::ToolsEx::ScheduledTask::UnregisterHandler();
        REQUIRE(removed.size() == 2);
        CHECK(removed[0] == tc::TaskHandlerRegKey);
        CHECK(removed[1] == tc::TaskHandlerAppIdRegKey);
    }
    SUBCASE("Surrogate registration failure is reported")
    {
        failSurrogate = true;
        CHECK_THROWS_AS(AnyFSE::ToolsEx::ScheduledTask::RegisterHandler(L"C:\\AnyFSE"), std::runtime_error);
    }
    REQUIRE(values.size() == 4);
    const std::wstring serverKey = std::wstring(tc::TaskHandlerRegKey) + tc::InprocServerSubKey;
    CHECK(values.at(std::make_pair(serverKey, L"")) == L"C:\\AnyFSE\\AnyFSE.Task.dll");
    CHECK(values.at(std::make_pair(serverKey, tc::ThreadingModelRegValue)) == tc::ThreadingModel);
    CHECK(values.at(std::make_pair(std::wstring(tc::TaskHandlerRegKey), tc::AppIdRegValue)) == tc::TaskHandlerClassIdText);
    CHECK(values.at(std::make_pair(std::wstring(tc::TaskHandlerAppIdRegKey), tc::DllSurrogateRegValue)).empty());
}

TEST_CASE("Task DLL uses the shared prefix for commands and automatic startup")
{
    namespace c = AnyFSE::App::Constants;
    CHECK(task::Run(c::AnyFseTaskArgument) == S_OK);
    CHECK(task::Run(L"/task- /event-") == S_OK);
    CHECK(task::Run(L"") == E_INVALIDARG);
    CHECK(task::Run(L"/systemtask-devmode-enable") == E_INVALIDARG);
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
        CHECK(task::Run(Unicode::to_wstring(completion.Command("/task-RegisterDialog"))) == S_OK);
        CHECK(arguments.empty());
        CHECK_FALSE(TestRegistration::waitRequested);
    }
    SUBCASE("Existing configuration")
    {
        TestRegistration::configured = true;
        CHECK(task::Run(L"/task-RegisterDialog") == S_OK);
        CHECK(launched);
        CHECK(arguments.empty());
    }
    SUBCASE("Silent")
    {
        completionExpected = true;
        CHECK(task::Run(Unicode::to_wstring(completion.Command("/task-RegisterSilent"))) == S_OK);
        CHECK(arguments == L"/register /silent");
        CHECK(TestRegistration::waitRequested);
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
        CHECK(task::Run(Unicode::to_wstring(completion.Command("/task-RegisterSilent"))) == HRESULT_FROM_WIN32(ERROR_INSTALL_FAILURE));
    }
    SUBCASE("Launch failure")
    {
        completionExpected = true;
        launchSucceeds = false;
        CHECK(task::Run(Unicode::to_wstring(completion.Command("/task-RegisterSilent"))) == HRESULT_FROM_WIN32(ERROR_ACCESS_DENIED));
        CHECK(TestRegistration::waitRequested);
    }
    SUBCASE("Missing event")
    {
        CHECK(FAILED(task::Run(L"/task-RegisterSilent")));
        CHECK(arguments.empty());
    }
    CHECK(WaitForSingleObject(completion.event.get(), 0) == (completionExpected ? WAIT_OBJECT_0 : WAIT_TIMEOUT));
}

TEST_CASE("HasRegistration checks the user profile and returns S_FALSE through the task result")
{
    const TestRegistration::Scope scope;
    TestCompletion completion;
    SUBCASE("Profile missing") { TestRegistration::configured = false; }
    SUBCASE("Profile present") { TestRegistration::configured = true; }
    const HRESULT expected = TestRegistration::configured ? S_OK : S_FALSE;
    CHECK(task::Run(Unicode::to_wstring(completion.Command("/task-HasRegistration"))) == expected);
    CHECK(WaitForSingleObject(completion.event.get(), 0) == WAIT_OBJECT_0);
}

class TestTaskStatus final : public ITaskHandlerStatus
{
    std::atomic<ULONG> m_references{1};
    Com::Ptr<IUnknown> m_marshaler;

public:
    HANDLE completed = CreateEvent(nullptr, TRUE, FALSE, nullptr);
    std::atomic<HRESULT> result{E_PENDING};

    TestTaskStatus() { TRY(CoCreateFreeThreadedMarshaler(static_cast<ITaskHandlerStatus *>(this), &m_marshaler)); }
    ~TestTaskStatus() { CloseHandle(completed); }

    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid, void **output) override
    {
        if (!output) return E_POINTER;
        *output = nullptr;
        if (iid == IID_IMarshal) return m_marshaler->QueryInterface(iid, output);
        if (iid != IID_IUnknown && iid != __uuidof(ITaskHandlerStatus)) return E_NOINTERFACE;
        *output = static_cast<ITaskHandlerStatus *>(this);
        AddRef();
        return S_OK;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return ++m_references; }
    ULONG STDMETHODCALLTYPE Release() override
    {
        const ULONG references = --m_references;
        if (!references) delete this;
        return references;
    }
    HRESULT STDMETHODCALLTYPE UpdateStatus(short, BSTR) override { return S_OK; }
    HRESULT STDMETHODCALLTYPE TaskCompleted(HRESULT status) override
    {
        result = status;
        SetEvent(completed);
        return S_OK;
    }
};

TEST_CASE("Task DLL exposes its COM class and tracks factory and handler lifetimes")
{
    namespace tc = AnyFSE::AppTask::Constants;
    CHECK(DllCanUnloadNow() == S_OK);
    {
        Com::Scope com;
        Com::Ptr<IClassFactory> factory;
        Com::Ptr<ITaskHandler> handler;

        CHECK(DllGetClassObject(GUID_NULL, IID_PPV_ARGS(&factory)) == CLASS_E_CLASSNOTAVAILABLE);
        CHECK_FALSE(factory);
        TRY(DllGetClassObject(tc::TaskHandlerClassId, IID_PPV_ARGS(&factory)));
        CHECK(DllCanUnloadNow() == S_FALSE);
        CHECK(factory->CreateInstance(factory.Get(), IID_PPV_ARGS(&handler)) == CLASS_E_NOAGGREGATION);
        TRY(factory->CreateInstance(nullptr, IID_PPV_ARGS(&handler)));
        CHECK(handler->Start(nullptr, nullptr) == E_POINTER);
        CHECK(handler->Pause() == E_NOTIMPL);
        CHECK(handler->Resume() == E_NOTIMPL);
        CHECK(handler->Stop(nullptr) == E_POINTER);
        TRY(factory->LockServer(TRUE));
        handler = Com::Ptr<ITaskHandler>();
        factory = Com::Ptr<IClassFactory>();
        CHECK(DllCanUnloadNow() == S_FALSE);
        TRY(DllGetClassObject(tc::TaskHandlerClassId, IID_PPV_ARGS(&factory)));
        TRY(factory->LockServer(FALSE));
    }
    CHECK(DllCanUnloadNow() == S_OK);
}

TEST_CASE("Task DLL runs asynchronously and reports completion through ITaskHandlerStatus")
{
    namespace tc = AnyFSE::AppTask::Constants;
    for (const HRESULT expected : {S_OK, S_FALSE, E_INVALIDARG, HRESULT_FROM_WIN32(ERROR_CANCELLED), HRESULT_FROM_WIN32(ERROR_INSTALL_FAILURE)})
    {
        Com::Scope com;
        Com::Ptr<IClassFactory> factory;
        Com::Ptr<ITaskHandler> handler;
        const TestRegistration::Scope scope;
        const TestCompletion completion;
        const std::unique_ptr<TestTaskStatus, void (*)(TestTaskStatus *)> status(new TestTaskStatus,
            [](TestTaskStatus *value) { value->Release(); });
        const _bstr_t data(expected == S_FALSE ? Unicode::to_wstring(completion.Command("/task-HasRegistration")).c_str()
            : expected == HRESULT_FROM_WIN32(ERROR_INSTALL_FAILURE) ? Unicode::to_wstring(completion.Command("/task-RegisterSilent")).c_str()
            : expected == E_INVALIDARG ? L"" : AnyFSE::App::Constants::AnyFseTaskArgument);
        HRESULT result = E_PENDING;

        TRY(DllGetClassObject(tc::TaskHandlerClassId, IID_PPV_ARGS(&factory)));
        TRY(factory->CreateInstance(nullptr, IID_PPV_ARGS(&handler)));
        if (expected == HRESULT_FROM_WIN32(ERROR_INSTALL_FAILURE))
            TestRegistration::start = [](const std::wstring &) { return DWORD{ERROR_INSTALL_FAILURE}; };
        if (expected == HRESULT_FROM_WIN32(ERROR_CANCELLED)) TRY(handler->Stop(&result));
        TRY(handler->Start(status.get(), data));
        CHECK(handler->Start(status.get(), data) == HRESULT_FROM_WIN32(ERROR_ALREADY_INITIALIZED));
        REQUIRE(WaitForSingleObject(status->completed, 10000) == WAIT_OBJECT_0);
        CHECK(status->result == expected);
    }
    const ULONGLONG deadline = GetTickCount64() + 5000;
    while (DllCanUnloadNow() != S_OK && GetTickCount64() < deadline) Sleep(1);
    CHECK(DllCanUnloadNow() == S_OK);
}
