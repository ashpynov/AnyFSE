#include "Elevated.hpp"

#include <windows.h>
#include <taskschd.h>
#include <sddl.h>
#include <comdef.h>
#include <cstring>
#include <map>
#include <memory>
#include <stdexcept>
#include <string_view>
#include <utility>
#include "App/Constants.hpp"
#include "Tools/Com.hpp"
#include "Tools/Unicode.hpp"
#include "Logging/LogManager.hpp"

#pragma comment(lib, "taskschd.lib")
#pragma comment(lib, "comsuppw.lib")
#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "oleaut32.lib")
#pragma comment(lib, "advapi32.lib")

namespace AnyFSE::Tools::Elevated
{
    namespace c = App::Constants;

    constexpr char SystemTaskArgument[] = "/systemtask-";
    constexpr std::wstring_view EventArgument = L" /event-";
    constexpr wchar_t EventPrefix[] = L"Global\\AnyFSE.Task.";
    constexpr wchar_t EventSecurityDescriptor[] = L"D:P(A;;GA;;;SY)(A;;GA;;;BA)(A;;GA;;;OW)";

    static std::map<std::pair<bool, std::wstring>, std::function<void()>> s_handlers;
    static Logger log = LogManager::GetLogger("Elevated");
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

    static bool IsLocalSystem()
    {
        HANDLE rawToken = nullptr;
        if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &rawToken))
            return false;
        const Handle token(rawToken, CloseHandle);
        alignas(TOKEN_USER) BYTE buffer[sizeof(TOKEN_USER) + SECURITY_MAX_SID_SIZE]{};
        DWORD size = 0;
        if (!GetTokenInformation(token.get(), TokenUser, buffer, sizeof(buffer), &size))
            return false;
        return IsWellKnownSid(reinterpret_cast<const TOKEN_USER *>(buffer)->User.Sid, WinLocalSystemSid) != FALSE;
    }

    void Register(const std::wstring &name, std::function<void()> handler, bool runAsSystem)
    {
        s_handlers.insert_or_assign(std::make_pair(runAsSystem, name), std::move(handler));
    }

    bool IsSystemTask(const char *commandLine)
    {
        return commandLine && _strnicmp(commandLine, SystemTaskArgument, sizeof(SystemTaskArgument) - 1) == 0;
    }

    bool IsTask(const char *commandLine)
    {
        return commandLine && _strnicmp(commandLine, c::AnyFseTaskArgumentA, sizeof(c::AnyFseTaskArgumentA) - 1) == 0;
    }

    bool ElevatedStartupApps()
    {
        return Call(c::ElevatedStartupApps);
    }

    bool CallHandler(const char *commandLine)
    {
        Handle completion(nullptr, CloseHandle);
        bool success = false;
        try
        {
            const bool runAsSystem = IsSystemTask(commandLine);
            if ((!runAsSystem && !IsTask(commandLine)) || (runAsSystem && !IsLocalSystem()))
                return false;
            const std::wstring parameters = Unicode::to_wstring(commandLine);
            const size_t nameOffset = (runAsSystem ? sizeof(SystemTaskArgument) : sizeof(c::AnyFseTaskArgumentA)) - 1;
            const size_t eventOffset = parameters.find(EventArgument, nameOffset);
            if (eventOffset == std::wstring::npos) throw std::invalid_argument("Missing task completion event");
            const std::wstring name = parameters.substr(nameOffset, eventOffset - nameOffset);
            const std::wstring eventName = std::wstring(EventPrefix) + parameters.substr(eventOffset + EventArgument.size());
            completion.reset(OpenEvent(EVENT_MODIFY_STATE, FALSE, eventName.c_str()));
            if (!completion) TRY(HRESULT_FROM_WIN32(GetLastError()));
            s_handlers.at(std::make_pair(runAsSystem, name))();
            success = true;
        }
        catch (const std::exception &error)
        {
            log.Error("Elevated task handler failed: %s", error.what());
        }
        catch (...)
        {
            log.Error("Elevated task handler failed with an unknown exception");
        }
        if (completion && !SetEvent(completion.get()))
        {
            log.Error("Cannot signal task completion event: %lu", GetLastError());
            return false;
        }
        return success;
    }

    bool Call(const std::wstring &name, bool runAsSystem, DWORD timeout)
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
            DWORD sessionId = 0;
            DWORD waitResult = 0;

            TRY(CoCreateGuid(&request));
            StringFromGUID2(request, requestText, 39);
            // StringFromGUID2 returns {GUID}; pass the 36 characters without braces.
            eventId.assign(requestText + 1, 36);
            completion = CreateCompletionEvent(std::wstring(EventPrefix) + eventId);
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
            waitResult = WaitForSingleObject(completion.get(), timeout);
            if (waitResult == WAIT_TIMEOUT) throw std::runtime_error("Task completion timed out");
            if (waitResult != WAIT_OBJECT_0) TRY(HRESULT_FROM_WIN32(GetLastError()));
            return true;
        }
        catch (const std::exception &error)
        {
            log.Error("Elevated task call failed: %s", error.what());
            return false;
        }
    }
}
