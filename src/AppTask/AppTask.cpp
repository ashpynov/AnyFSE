#include "AppTask.hpp"
#include "Constants.hpp"

#include <windows.h>
#include <exception>
#include <cstring>
#include <map>
#include <memory>
#include <stdexcept>
#include <string_view>
#include <utility>
#include "App/Constants.hpp"
#include "Configuration/Config.hpp"
#include "Tools/Com.hpp"
#include "Tools/Unicode.hpp"
#include "Tools/Paths.hpp"

#pragma comment(lib, "advapi32.lib")

namespace AnyFSE::AppTask
{
    namespace c = App::Constants;
    namespace tc = Constants;


    static std::map<std::wstring, std::function<HRESULT()>> s_handlers;
    typedef std::unique_ptr<void, decltype(&CloseHandle)> Handle;

    static constexpr wchar_t EmptyTaskData[] = L"/task- /event-";

    static void RegisterHandlers()
    {
        Register(c::ElevatedStartLauncher, StartLauncher);
        Register(c::ElevatedStartupApps, StartStartupApps);
        Register(c::ElevatedEnableGamingHandheld, EnableGamingHandheld);
        Register(c::ElevatedRestoreGamingPC, RestoreGamingPC);
        Register(c::ElevatedBackground, StartBackground);
        Register(c::SystemDevModeEnable, EnableDevMode);
        Register(c::SystemDevModeDisable, DisableDevMode);
        Register(c::ElevatedRegisterDialog, RegisterDialog);
        Register(c::ElevatedRegisterSilent, RegisterSilent);
        Register(c::ElevatedHasRegistration, HasRegistration);
    }

    void Register(const std::wstring &name, std::function<HRESULT()> handler)
    {
        s_handlers.insert_or_assign(name, std::move(handler));
    }

    bool IsTask(const char *commandLine)
    {
        return commandLine && _strnicmp(commandLine, c::AnyFseTaskArgumentA, sizeof(c::AnyFseTaskArgumentA) - 1) == 0;
    }

    HRESULT CallHandler(const char *commandLine)
    {
        Handle completion(nullptr, CloseHandle);
        HRESULT result = E_FAIL;
        try
        {
            if (!IsTask(commandLine))
                return E_INVALIDARG;
            const std::wstring parameters = Unicode::to_wstring(commandLine);
            const size_t nameOffset = sizeof(c::AnyFseTaskArgumentA) - 1;
            const size_t eventOffset = parameters.find(tc::EventArgument, nameOffset);
            const std::wstring name = parameters.substr(nameOffset, eventOffset - nameOffset);
            if (eventOffset != std::wstring::npos)
            {
                const std::wstring eventName = std::wstring(c::EventPrefix) + parameters.substr(eventOffset + tc::EventArgument.size());
                completion.reset(OpenEvent(EVENT_MODIFY_STATE, FALSE, eventName.c_str()));
                if (!completion) return HRESULT_FROM_WIN32(GetLastError());
            }
            else if (name != c::ElevatedRegisterDialog) return E_INVALIDARG;
            result = s_handlers.at(name)();
        }
        catch (...)
        {
            result = E_FAIL;
        }
        if (completion && !SetEvent(completion.get()))
            return HRESULT_FROM_WIN32(GetLastError());
        return result;
    }

    HRESULT Run(const std::wstring &parameters)
    {
        const std::string command = Unicode::to_string(parameters);
        const char *commandLine = command.c_str();
        if (!IsTask(commandLine))
            return E_INVALIDARG;

        try
        {
            if (parameters == c::AnyFseTaskArgument || parameters == EmptyTaskData)
            {
                if (!Config::IsConfigured()) return S_OK;
                Config::Load();
                return StartBackground();
            }

            const size_t offset = sizeof(c::AnyFseTaskArgumentA) - 1;
            const size_t eventOffset = parameters.find(tc::EventArgument, offset);
            const std::wstring name = parameters.substr(offset, eventOffset - offset);
            RegisterHandlers();
            if (name != c::ElevatedRegisterDialog && name != c::ElevatedRegisterSilent && name != c::ElevatedHasRegistration)
                Config::Load();
            return CallHandler(commandLine);
        }
        catch (const std::exception &)
        {
            return E_FAIL;
        }
    }
}
