#include "EscalationProtection.hpp"

#include <cwchar>
#include <set>
#include <utility>
#include <vector>
#include "Config.hpp"
#include "App/Constants.hpp"
#include "Logging/LogManager.hpp"
#include "Installer/Admin.hpp"
#include "Tools/Elevated.hpp"
#include "Tools/Paths.hpp"
#include "Tools/Registry.hpp"

#pragma comment(lib, "shell32.lib")

namespace AnyFSE::Configuration::EscalationProtection
{
    namespace
    {
        constexpr wchar_t LauncherValue[] = L"launcherCommand";
        constexpr wchar_t AutostartKey[] = L"\\autostart";
        constexpr wchar_t CommandPrefix[] = L"command_";
        constexpr wchar_t SaveArgument[] = L"/SaveEscalated";
        Logger log = LogManager::GetLogger("EscalationProtection");

        struct Less
        {
            bool operator()(const std::wstring &left, const std::wstring &right) const
            {
                return _wcsicmp(left.c_str(), right.c_str()) < 0;
            }
        };

        struct EscalatedApplications
        {
            std::wstring launcher;
            std::set<std::wstring, Less> startup;
        };

        std::wstring Key()
        {
            return std::wstring(App::Constants::AnyFseMachineRegKey) + L"\\" + Paths::UserId();
        }

        std::wstring Command(const std::wstring &path, const std::wstring &arguments)
        {
            return L"\"" + path + L"\"" + (arguments.empty() ? L"" : L" " + arguments);
        }

        bool ParseCommand(const std::wstring &command, std::wstring &path, std::wstring &arguments)
        {
            const size_t end = command.find(L'"', 1);
            if (command.empty() || command.front() != L'"' || end == std::wstring::npos || end == 1) return false;
            if (end + 1 < command.size() && (command[end + 1] != L' ' || end + 2 == command.size())) return false;
            path = command.substr(1, end - 1);
            arguments = end + 1 < command.size() ? command.substr(end + 2) : L"";
            return true;
        }

        EscalatedApplications GetConfigured()
        {
            EscalatedApplications commands;
            if (Config::AsAdmin && !Config::Launcher.StartCommand.empty())
                commands.launcher = Command(Config::Launcher.StartCommand, Config::Launcher.StartArg);
            for (const StartupApp &app : Config::StartupApps)
                if (app.Enabled && app.AsAdmin) commands.startup.insert(Command(app.Path, app.Args));
            return commands;
        }

        EscalatedApplications GetRegistered()
        {
            EscalatedApplications commands;
            commands.launcher = Registry::ReadString(Key(), LauncherValue);
            const std::wstring startupKey = Key() + AutostartKey;
            for (const std::wstring &name : Registry::ValueNames(startupKey))
                commands.startup.insert(Registry::ReadString(startupKey, name));
            return commands;
        }

        bool HasOnlyRegisteredApplications(const EscalatedApplications &configured, const EscalatedApplications &registered)
        {
            if (!configured.launcher.empty() && _wcsicmp(configured.launcher.c_str(), registered.launcher.c_str()) != 0) return false;
            for (const std::wstring &command : configured.startup)
                if (registered.startup.find(command) == registered.startup.end()) return false;
            return true;
        }

        bool Same(const EscalatedApplications &left, const EscalatedApplications &right)
        {
            return HasOnlyRegisteredApplications(left, right) && HasOnlyRegisteredApplications(right, left);
        }

        // Validate the entire request before the first deletion. Never add or rewrite a command here.
        bool Remove(const EscalatedApplications &configured, const EscalatedApplications &registered)
        {
            if (!HasOnlyRegisteredApplications(configured, registered)) return false;
            if (configured.launcher.empty()) Registry::DeleteValue(Key(), LauncherValue);
            const std::wstring startupKey = Key() + AutostartKey;
            for (const std::wstring &name : Registry::ValueNames(startupKey))
                if (configured.startup.find(Registry::ReadString(startupKey, name)) == configured.startup.end())
                    Registry::DeleteValue(startupKey, name);
            return true;
        }

#ifndef ANYFSE_SETTINGS
        void Write(const EscalatedApplications &commands)
        {
            Registry::CreateKey(App::Constants::AnyFseMachineRegKey, false);
            if (commands.launcher.empty()) Registry::DeleteValue(Key(), LauncherValue);
            else Registry::WriteString(Key(), LauncherValue, commands.launcher);
            const std::wstring startupKey = Key() + AutostartKey;
            Registry::DeleteKey(startupKey);
            unsigned int index = 0;
            for (const std::wstring &command : commands.startup)
                Registry::WriteString(startupKey, std::wstring(CommandPrefix) + std::to_wstring(index++), command);
        }
#endif

        EscalatedApplications Load()
        {
            Config::Load();
            Config::LoadLauncherSettings();
            return GetConfigured();
        }
    }

    Action GetRequiredAction()
    {
        const EscalatedApplications configured = GetConfigured();
        const EscalatedApplications registered = GetRegistered();
        if (Same(configured, registered)) return Action::None;
        return HasOnlyRegisteredApplications(configured, registered) ? Action::Revoke : Action::Approve;
    }

    LauncherConfig GetApprovedLauncher()
    {
        LauncherConfig launcher;
        ParseCommand(Registry::ReadString(Key(), LauncherValue), launcher.StartCommand, launcher.StartArg);
        return launcher;
    }

    std::list<StartupApp> GetApprovedStartupApps()
    {
        const EscalatedApplications registered = GetRegistered();
        std::list<StartupApp> apps;
        for (const std::wstring &command : registered.startup)
        {
            StartupApp app;
            if (!ParseCommand(command, app.Path, app.Args)) continue;
            app.Enabled = app.AsAdmin = true;
            apps.push_back(std::move(app));
        }
        return apps;
    }

    bool Save(HWND owner, Action action)
    {
        Config::Save();
        if (action == Action::None) return true;
        return action == Action::Revoke
            ? Elevated::RevokeEscalated()
            : Installer::Admin::RestartElevated(SaveArgument, owner, true) == ERROR_SUCCESS;
    }

#ifndef ANYFSE_SETTINGS
    DWORD SaveRequest()
    {
        const EscalatedApplications configured = Load();
        Write(configured);
        return ERROR_SUCCESS;
    }
#endif

    HRESULT Revoke()
    {
        const EscalatedApplications configured = Config::IsConfigured() ? Load() : EscalatedApplications{};
        if (configured.launcher.empty() && configured.startup.empty())
        {
            Registry::DeleteKey(Key());
            return S_OK;
        }
        return Remove(configured, GetRegistered()) ? S_OK : E_ACCESSDENIED;
    }

    DWORD Start(const std::wstring &path, const std::wstring &arguments, bool launcher)
    {
        const std::wstring command = Command(path, arguments);
        const EscalatedApplications commands = GetRegistered();
        const std::wstring allowed = launcher ? commands.launcher
            : (commands.startup.find(command) == commands.startup.end() ? L"" : *commands.startup.find(command));
        if (allowed.empty() || _wcsicmp(command.c_str(), allowed.c_str()) != 0)
        {
            log.Error("Elevated command is not approved: %ls", command.c_str());
            return ERROR_ACCESS_DENIED;
        }
        // A Windows executable path cannot contain a quote; argument quoting is left untouched.
        std::wstring executable;
        std::wstring approvedArguments;
        if (!ParseCommand(allowed, executable, approvedArguments)) return ERROR_INVALID_DATA;
        std::vector<wchar_t> commandLine(allowed.begin(), allowed.end());
        commandLine.push_back(L'\0');
        STARTUPINFO startup{ sizeof(startup) };
        PROCESS_INFORMATION process{};
        if (!CreateProcess(executable.c_str(), commandLine.data(), nullptr, nullptr, FALSE, 0, nullptr, nullptr, &startup, &process))
            return GetLastError();
        CloseHandle(process.hThread);
        CloseHandle(process.hProcess);
        return ERROR_SUCCESS;
    }
}
