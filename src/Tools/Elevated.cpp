#include "Elevated.hpp"

#include <windows.h>
#include <taskschd.h>
#include <sddl.h>
#include <comdef.h>
#include <memory>
#include <stdexcept>
#include <string>
#include "App/Constants.hpp"
#include "Tools/Com.hpp"
#include "Tools/Registry.hpp"
#include "Logging/LogManager.hpp"

#pragma comment(lib, "taskschd.lib")
#pragma comment(lib, "comsuppw.lib")
#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "oleaut32.lib")
#pragma comment(lib, "advapi32.lib")

namespace AnyFSE::Tools::Elevated
{
    namespace c = App::Constants;

    static constexpr wchar_t EventSecurityDescriptor[] = L"D:P(A;;GA;;;SY)(A;;GA;;;BA)(A;;GA;;;OW)(A;;GA;;;IU)S:(ML;;NW;;;LW)";
    static Logger callLog = LogManager::GetLogger("Elevated");
    typedef std::unique_ptr<void, decltype(&CloseHandle)> Handle;

    static Handle CreateCompletionEvent(const std::wstring &name)
    {
        PSECURITY_DESCRIPTOR rawDescriptor = nullptr;
        TRY(ConvertStringSecurityDescriptorToSecurityDescriptor(EventSecurityDescriptor,
            SDDL_REVISION_1, &rawDescriptor, nullptr) ? S_OK : HRESULT_FROM_WIN32(GetLastError()));
        const std::unique_ptr<void, decltype(&LocalFree)> descriptor(rawDescriptor, LocalFree);
        SECURITY_ATTRIBUTES security{ sizeof(security), descriptor.get(), FALSE };
        Handle event(CreateEventEx(&security, name.c_str(), CREATE_EVENT_MANUAL_RESET, SYNCHRONIZE | EVENT_MODIFY_STATE), CloseHandle);
        const DWORD error = GetLastError();
        if (!event) TRY(HRESULT_FROM_WIN32(error));
        return event;
    }

    // Waits for completion and reads LastTaskResult; timeout includes queue time.
    static HRESULT Call(const std::wstring &name, bool runAsSystem = false, DWORD timeout = 10000)
    {
        try
        {
            Com::Scope com;
            Com::Ptr<ITaskService> service;
            Com::Ptr<ITaskFolder> folder;
            Com::Ptr<IRegisteredTask> task;
            Com::Ptr<IRunningTask> running;
            _variant_t arguments;
            const _bstr_t command(name.c_str());
            _bstr_t eventArgument;
            GUID request{};
            wchar_t requestText[39]{};
            std::wstring eventId;
            Handle completion(nullptr, CloseHandle);
            LONG index = 0;
            LONG result = 0;
            TASK_STATE state = TASK_STATE_UNKNOWN;
            DWORD sessionId = 0;
            DWORD waitResult = 0;
            ULONGLONG deadline = 0;

            TRY(CoCreateGuid(&request));
            StringFromGUID2(request, requestText, 39);
            // StringFromGUID2 returns {GUID}; pass the 36 characters without braces.
            eventId.assign(requestText + 1, 36);
            completion = CreateCompletionEvent(std::wstring(c::EventPrefix) + eventId);
            eventArgument = eventId.c_str();

            TRY(CoCreateInstance(CLSID_TaskScheduler, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&service)));
            TRY(service->Connect(_variant_t(), _variant_t(), _variant_t(), _variant_t()));
            TRY(service->GetFolder(_bstr_t(c::TaskSchedulerRoot), &folder));
            TRY(folder->GetTask(_bstr_t(runAsSystem ? c::SystemHelperTaskName : c::AnyFseTaskName), &task));

            arguments.vt = VT_ARRAY | VT_BSTR;
            arguments.parray = SafeArrayCreateVector(VT_BSTR, 0, 2);
            if (!arguments.parray) throw std::bad_alloc();
            TRY(SafeArrayPutElement(arguments.parray, &index, static_cast<BSTR>(command)));
            index = 1;
            TRY(SafeArrayPutElement(arguments.parray, &index, static_cast<BSTR>(eventArgument)));
            if (runAsSystem)
                TRY(task->Run(arguments, &running));
            else
            {
                TRY(ProcessIdToSessionId(GetCurrentProcessId(), &sessionId) ? S_OK : HRESULT_FROM_WIN32(GetLastError()));
                TRY(task->RunEx(arguments, TASK_RUN_USE_SESSION_ID, sessionId, nullptr, &running));
            }
            if (!running) throw std::runtime_error("Elevated task did not start");
            deadline = GetTickCount64() + timeout;
            waitResult = WaitForSingleObject(completion.get(), timeout);
            if (waitResult == WAIT_TIMEOUT) throw std::runtime_error("Task completion timed out");
            if (waitResult != WAIT_OBJECT_0) TRY(HRESULT_FROM_WIN32(GetLastError()));
            // The handler signals the event before TaskCompleted publishes the result to the scheduler.
            do
            {
                TRY(task->get_State(&state));
                if (state != TASK_STATE_RUNNING && state != TASK_STATE_QUEUED) break;
                if (GetTickCount64() >= deadline) throw std::runtime_error("Task completion timed out");
                Sleep(10);
            } while (true);
            TRY(task->get_LastTaskResult(&result));
            return static_cast<HRESULT>(result);
        }
        catch (const std::exception &error)
        {
            callLog.Error("Elevated task call failed: %s", error.what());
            return E_FAIL;
        }
    }

    bool StartLauncher()
    {
        return SUCCEEDED(Call(c::ElevatedStartLauncher));
    }

    bool LaunchStartupApps()
    {
        return SUCCEEDED(Call(c::ElevatedStartupApps));
    }

    bool StartBackground()
    {
        return SUCCEEDED(Call(c::ElevatedBackground));
    }

    bool EnableGamingHandheld()
    {
        return SUCCEEDED(Call(c::ElevatedEnableGamingHandheld));
    }

    bool RestoreGamingPC()
    {
        return SUCCEEDED(Call(c::ElevatedRestoreGamingPC));
    }

    bool SetDevMode(bool enable)
    {
        if (Registry::ReadDWORD(c::AppModelUnlockRegKey, c::AllowDevelopmentRegValue) == (enable ? 1u : 0u))
            return false;

        return SUCCEEDED(Call(enable ? c::SystemDevModeEnable : c::SystemDevModeDisable, true));
    }

    HRESULT HasRegistration() { return Call(c::ElevatedHasRegistration); }
    HRESULT RegisterDialog() { return Call(c::ElevatedRegisterDialog); }
    HRESULT RegisterSilent() { return Call(c::ElevatedRegisterSilent, false, 120000); }
}
