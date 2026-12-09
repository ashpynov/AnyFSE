#include "AppElevated.hpp"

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
#include "Tools/Process.hpp"
#include "Logging/LogManager.hpp"

#pragma comment(lib, "advapi32.lib")

namespace AnyFSE::AppElevated
{
    namespace c = App::Constants;

    constexpr char SystemTaskArgument[] = "/systemtask-";
    constexpr std::wstring_view EventArgument = L" /event-";

    static std::map<std::pair<bool, std::wstring>, std::function<void()>> s_handlers;
    static Logger log = LogManager::GetLogger("Elevated");
    typedef std::unique_ptr<void, decltype(&CloseHandle)> Handle;

    static constexpr wchar_t LogDirectory[] = L"logs";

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
        Register(c::SystemDevModeEnable, []() { SystemSetDevMode(true); }, true);
        Register(c::SystemDevModeDisable, []() { SystemSetDevMode(false); }, true);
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
            const std::wstring eventName = std::wstring(c::EventPrefix) + parameters.substr(eventOffset + EventArgument.size());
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

    static int Run(const char *commandLine)
    {
        if (!IsSystemTask(commandLine) && !IsTask(commandLine))
            return ERROR_INVALID_PARAMETER;

        try
        {
            if (Unicode::to_wstring(commandLine) == c::AnyFseTaskArgument)
                return StartBackground(true);

            const bool runAsSystem = IsSystemTask(commandLine);
            Config::Load();
            LogManager::Initialize(runAsSystem ? "AnyFSE/SystemHelper" : "AnyFSE/Task",
                Config::LogLevel, runAsSystem ? (Paths::DataPath() / LogDirectory).wstring() : Config::LogPath);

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

int WINAPI WinMain(HINSTANCE, HINSTANCE, LPSTR commandLine, int)
{
    return AnyFSE::AppElevated::Run(commandLine);
}
