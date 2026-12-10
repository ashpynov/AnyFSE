#include "AppTask.hpp"

#include <windows.h>
#include <exception>
#include <cstring>
#include <map>
#include <memory>
#include <stdexcept>
#include <string_view>
#include <utility>
#include <mutex>
#include "App/Constants.hpp"
#include "Configuration/Config.hpp"
#include "Tools/Com.hpp"
#include "Tools/Unicode.hpp"
#include "Tools/Paths.hpp"
#include "Tools/Process.hpp"
#include "Logging/LogManager.hpp"

#pragma comment(lib, "advapi32.lib")

namespace AnyFSE::AppTask
{
    namespace c = App::Constants;

    constexpr std::wstring_view EventArgument = L" /event-";

    static std::map<std::wstring, std::function<void()>> s_handlers;
    static std::mutex s_runLock;
    static Logger log = LogManager::GetLogger("Elevated");
    typedef std::unique_ptr<void, decltype(&CloseHandle)> Handle;

    static constexpr wchar_t EmptyTaskData[] = L"/task- /event-";

    static int StartBackground(bool loadConfiguration)
    {
        if (!Config::IsConfigured() || FindWindow(c::BackgroundWindowClass, nullptr))
            return ERROR_SUCCESS;

        if (loadConfiguration)
            Config::Load();
        if (!Config::IsBackgroundEnabled())
            return ERROR_SUCCESS;

        return Process::StartProcess(Paths::InstallPath() / c::AnyFseExe, c::BackgroundArgument) ? ERROR_SUCCESS : ERROR_GEN_FAILURE;
    }

    static void RegisterHandlers()
    {
        Register(c::ElevatedStartLauncher, []()
        {
            Process::StartProcess(Paths::InstallPath() / c::AnyFseExe, c::LauncherArgument);
        });
        Register(c::ElevatedStartupApps, []()
        {
            Process::StartProcess(Paths::InstallPath() / c::AnyFseExe, c::AdminAppsArgument);
        });
        Register(c::ElevatedEnableGamingHandheld, EnableGamingHandheld);
        Register(c::ElevatedRestoreGamingPC, RestoreGamingPC);
        Register(c::ElevatedBackground, []()
        {
            if (StartBackground(false) != ERROR_SUCCESS)
                throw std::runtime_error("Cannot start Background");
        });
        Register(c::SystemDevModeEnable, []() { SystemSetDevMode(true); });
        Register(c::SystemDevModeDisable, []() { SystemSetDevMode(false); });
    }

    void Register(const std::wstring &name, std::function<void()> handler)
    {
        s_handlers.insert_or_assign(name, std::move(handler));
    }

    bool IsTask(const char *commandLine)
    {
        return commandLine && _strnicmp(commandLine, c::AnyFseTaskArgumentA, sizeof(c::AnyFseTaskArgumentA) - 1) == 0;
    }

    bool CallHandler(const char *commandLine)
    {
        Handle completion(nullptr, CloseHandle);
        bool success = false;
        try
        {
            if (!IsTask(commandLine))
                return false;
            const std::wstring parameters = Unicode::to_wstring(commandLine);
            const size_t nameOffset = sizeof(c::AnyFseTaskArgumentA) - 1;
            const size_t eventOffset = parameters.find(EventArgument, nameOffset);
            if (eventOffset == std::wstring::npos) throw std::invalid_argument("Missing task completion event");
            const std::wstring name = parameters.substr(nameOffset, eventOffset - nameOffset);
            const std::wstring eventName = std::wstring(c::EventPrefix) + parameters.substr(eventOffset + EventArgument.size());
            completion.reset(OpenEvent(EVENT_MODIFY_STATE, FALSE, eventName.c_str()));
            if (!completion) TRY(HRESULT_FROM_WIN32(GetLastError()));
            s_handlers.at(name)();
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

    DWORD Run(const std::wstring &parameters)
    {
        // A taskhost process may load multiple handler objects; Config and logging are process-wide.
        const std::lock_guard<std::mutex> lock(s_runLock);
        const std::string command = Unicode::to_string(parameters);
        const char *commandLine = command.c_str();
        if (!IsTask(commandLine))
            return ERROR_INVALID_PARAMETER;

        try
        {
            if (parameters == c::AnyFseTaskArgument || parameters == EmptyTaskData)
                return StartBackground(true);

            Config::Load();
            LogManager::Initialize("AnyFSE/Task", Config::LogLevel, Config::LogPath);

            RegisterHandlers();
            return CallHandler(commandLine) ? ERROR_SUCCESS : ERROR_GEN_FAILURE;
        }
        catch (const std::exception &error)
        {
            LogManager::GetLogger("Elevated").Error(error, "Elevated task failed");
            return ERROR_GEN_FAILURE;
        }
    }
}
