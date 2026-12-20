#include "Task.hpp"

#include <windows.h>
#include <map>
#include <utility>
#include "App/Constants.hpp"
#include "Options/Options.hpp"
#include "Configuration/EscalationProtection.hpp"

#pragma comment(lib, "advapi32.lib")

namespace AnyFSE::App::Task
{
    namespace c = App::Constants;

    namespace
    {
        std::map<std::wstring, std::function<HRESULT()>> s_handlers;
    }

    static void RegisterHandlers()
    {
        Register(c::ElevatedStartLauncher, StartLauncher);
        Register(c::ElevatedStartupApps, StartStartupApps);
        Register(c::ElevatedEnableGamingHandheld, EnableGamingHandheld);
        Register(c::ElevatedRestoreGamingPC, RestoreGamingPC);
        Register(c::ElevatedBackground, StartBackground);
        Register(c::SystemDevModeEnable, EnableDevMode);
        Register(c::SystemDevModeDisable, DisableDevMode);
        Register(c::SystemInjectorEnable, EnableInjector);
        Register(c::SystemInjectorDisable, DisableInjector);
        Register(c::SystemCleanupShared, CleanupShared);
        Register(c::ElevatedRegisterDialog, RegisterDialog);
        Register(c::ElevatedRegisterSilent, RegisterSilent);
        Register(c::ElevatedHasRegistration, HasRegistration);
        Register(c::ElevatedRevokeEscalated, EscalationProtection::Revoke);
    }

    void Register(const std::wstring &name, std::function<HRESULT()> handler)
    {
        s_handlers.insert_or_assign(name, std::move(handler));
    }

    bool IsTask()
    {
        return (!opt::Task().empty() && !opt::Event().empty()) || opt::Task() == c::SystemCleanupShared;
    }

    HRESULT CallHandler()
    {
        HANDLE completion = nullptr;
        HRESULT result = E_FAIL;
        try
        {
            const std::wstring eventName = std::wstring(c::EventPrefix) + opt::Event();
            completion = OpenEvent(EVENT_MODIFY_STATE, FALSE, eventName.c_str());
            if (!completion) return HRESULT_FROM_WIN32(GetLastError());
            result = s_handlers.at(opt::Task())();
        }
        catch (...)
        {
            result = E_FAIL;
        }
        if (completion)
        {
            if (!SetEvent(completion)) result = HRESULT_FROM_WIN32(GetLastError());
            CloseHandle(completion);
        }
        return result;
    }

    HRESULT Run()
    {
        if (opt::Task() == c::SystemCleanupShared && opt::Event().empty()) return CleanupShared();
        if (opt::Task() == TaskPlaceholder && opt::Event() == EventPlaceholder)
            return StartBackground();

        RegisterHandlers();
        return CallHandler();
    }
}
