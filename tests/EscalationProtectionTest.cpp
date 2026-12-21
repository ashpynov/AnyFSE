#include "doctest.h"
#include <windows.h>
#include <filesystem>
#include <map>
#include "Configuration/Config.hpp"
#include "Tools/Elevated.hpp"
#include "Tools/Paths.hpp"
#include "Tools/Registry.hpp"
#include "Logging/LogManager.hpp"
#include "AppSettings/LauncherApproval.hpp"
#include "AppSettings/StartupApproval.hpp"

TEST_CASE("Startup approval is required only for a new enabled administrator command")
{
    AnyFSE::App::AppSettings::Settings::StartupApproval original;
    AnyFSE::Configuration::StartupApp app{L"C:\\App.exe", L"--start", true, false};
    CHECK_FALSE(original.Required(app));
    app.AsAdmin = true;
    CHECK(original.Required(app));
    app.Enabled = false;
    CHECK_FALSE(original.Required(app));

    original.apps.push_back(app);
    app.Enabled = true;
    CHECK(original.Required(app));
    original.apps = {app};
    CHECK_FALSE(original.Required(app));
}

TEST_CASE("Startup approval compares paths and arguments against the original administrator commands")
{
    AnyFSE::App::AppSettings::Settings::StartupApproval original;
    AnyFSE::Configuration::StartupApp app{L"C:\\App.exe", L"--start", true, true};
    original.apps = {app};
    CHECK_FALSE(original.Required(app));
    app.Path = L"c:\\APP.EXE";
    CHECK_FALSE(original.Required(app));
    app.Args = L"--changed";
    CHECK(original.Required(app));
    app.Args = L"--start";
    app.Path = L"C:\\Other.exe";
    CHECK(original.Required(app));

    original.apps.front().AsAdmin = false;
    app.Path = L"C:\\App.exe";
    CHECK(original.Required(app));
}

TEST_CASE("Startup approval reverts only new administrator flags and keeps the applications")
{
    AnyFSE::App::AppSettings::Settings::StartupApproval original;
    AnyFSE::Configuration::StartupApp approved{L"C:\\Approved.exe", L"", true, true};
    AnyFSE::Configuration::StartupApp added{L"C:\\Added.exe", L"--keep", true, true};
    original.apps = {approved};

    original.Revert(approved);
    original.Revert(added);
    CHECK(approved.AsAdmin);
    CHECK_FALSE(added.AsAdmin);
    CHECK(added.Enabled);
    CHECK(added.Path == L"C:\\Added.exe");
    CHECK(added.Args == L"--keep");
    CHECK_FALSE(original.Required(added));

    approved.Args = L"--changed";
    original.Revert(approved);
    CHECK_FALSE(approved.AsAdmin);
    CHECK(approved.Args == L"--changed");
}

TEST_CASE("Startup approval accepts the current list as the new baseline")
{
    AnyFSE::App::AppSettings::Settings::StartupApproval original;
    AnyFSE::Configuration::StartupApp app{L"C:\\App.exe", L"", true, true};
    CHECK(original.Required(app));
    original.apps = {app};
    CHECK_FALSE(original.Required(app));
    app.Args = L"--changed";
    CHECK(original.Required(app));
    original.apps = {app};
    CHECK_FALSE(original.Required(app));
}

TEST_CASE("Launcher approval tracks elevated command changes")
{
    AnyFSE::App::AppSettings::Settings::LauncherApproval original;
    AnyFSE::Configuration::LauncherConfig current;
    original.launcher.StartCommand = L"C:\\Original.exe";
    current = original.launcher;

    CHECK_FALSE(original.Required(false, current));
    CHECK(original.Required(true, current));
    original.asAdmin = true;
    CHECK_FALSE(original.Required(true, current));
    current.StartCommand = L"c:\\original.EXE";
    CHECK_FALSE(original.Required(true, current));
    current.StartCommand = L"C:\\Other.exe";
    CHECK(original.Required(true, current));
    CHECK_FALSE(original.Required(false, current));
    current = original.launcher;
    current.StartArg = L"--changed";
    CHECK(original.Required(true, current));
    current.StartArg.clear();
    CHECK_FALSE(original.Required(true, current));
}

TEST_CASE("Launcher approval reverts only enabling admin before changing the launcher")
{
    AnyFSE::App::AppSettings::Settings::LauncherApproval original;
    AnyFSE::Configuration::LauncherConfig current;
    original.launcher.StartCommand = L"C:\\Original.exe";
    current.StartCommand = L"C:\\Other.exe";
    bool asAdmin = true;

    original.Revert(asAdmin, current);
    CHECK_FALSE(asAdmin);
    CHECK(current.StartCommand == L"C:\\Other.exe");
    CHECK_FALSE(original.Required(asAdmin, current));
}

TEST_CASE("Launcher approval restores the launcher when admin was already enabled")
{
    AnyFSE::App::AppSettings::Settings::LauncherApproval original;
    original.asAdmin = true;
    original.launcher.StartCommand = L"C:\\Original.exe";
    original.launcher.StartArg = L"--original";
    AnyFSE::Configuration::LauncherConfig current;
    current.StartCommand = L"C:\\Other.exe";
    current.StartArg = L"--changed";
    bool asAdmin = true;

    original.Revert(asAdmin, current);
    CHECK(asAdmin);
    CHECK(current.StartCommand == original.launcher.StartCommand);
    CHECK(current.StartArg == original.launcher.StartArg);
    CHECK_FALSE(original.Required(asAdmin, current));

    current.StartCommand = L"C:\\Approved.exe";
    original.launcher = current;
    CHECK_FALSE(original.Required(asAdmin, current));
}

namespace TestEscalationProtection
{
    const std::wstring User = L"0123456789abcdef";
    std::map<std::wstring, std::map<std::wstring, std::wstring>> registry;
    std::vector<std::wstring> protectedKeys;
    int launches = 0;
    int deletions = 0;
    std::wstring executable;
    std::wstring commandLine;
    bool savedAsAdmin = false;
    AnyFSE::Configuration::LauncherConfig savedLauncher;
    std::list<AnyFSE::Configuration::StartupApp> savedStartup;
    int configSaves = 0;
    bool configured = true;
    int configLoads = 0;
    int savesAtElevation = -1;
    std::wstring elevationArguments;

    BOOL WINAPI Start(LPCWSTR application, LPWSTR arguments, LPSECURITY_ATTRIBUTES, LPSECURITY_ATTRIBUTES, BOOL,
        DWORD, LPVOID, LPCWSTR, LPSTARTUPINFO, LPPROCESS_INFORMATION process)
    {
        ++launches;
        executable = application;
        commandLine = arguments;
        *process = {};
        return TRUE;
    }

}

#undef CreateProcess
#define CreateProcess TestEscalationProtection::Start
#include "../src/Configuration/EscalationProtection.cpp"
#undef CreateProcess

namespace AnyFSE::Configuration
{
    bool Config::AsAdmin = false;
    LauncherConfig Config::Launcher;
    std::list<StartupApp> Config::StartupApps;
    bool Config::IsConfigured() { return TestEscalationProtection::configured; }
    void Config::Save()
    {
        ++TestEscalationProtection::configSaves;
        TestEscalationProtection::savedAsAdmin = AsAdmin;
        TestEscalationProtection::savedLauncher = Launcher;
        TestEscalationProtection::savedStartup = StartupApps;
    }
    void Config::Load()
    {
        ++TestEscalationProtection::configLoads;
        AsAdmin = TestEscalationProtection::savedAsAdmin;
        StartupApps = TestEscalationProtection::savedStartup;
    }
    bool Config::LoadLauncherSettings() { Launcher = TestEscalationProtection::savedLauncher; return true; }
}

namespace AnyFSE::Tools::Paths
{
    const std::wstring &UserId() { return TestEscalationProtection::User; }
    const std::filesystem::path &ExeFileName() { static const std::filesystem::path exe = L"AnyFSE.exe"; return exe; }
}

namespace AnyFSE::Installer::Admin
{
    DWORD RestartElevated(const wchar_t *arguments, HWND, bool wait)
    {
        TestEscalationProtection::savesAtElevation = TestEscalationProtection::configSaves;
        TestEscalationProtection::elevationArguments = arguments;
        CHECK(wait);
        return ERROR_CANCELLED;
    }
}

namespace AnyFSE::Tools::Registry
{
    std::vector<std::wstring> ValueNames(const std::wstring &key)
    {
        std::vector<std::wstring> names;
        for (const auto &entry : TestEscalationProtection::registry[key]) names.push_back(entry.first);
        return names;
    }
    std::wstring ReadString(const std::wstring &key, const std::wstring &name, const std::wstring &)
    {
        return TestEscalationProtection::registry[key][name];
    }
    bool WriteString(const std::wstring &key, const std::wstring &name, const std::wstring &value)
    {
        TestEscalationProtection::registry[key][name] = value;
        return true;
    }
    bool DeleteValue(const std::wstring &key, const std::wstring &name)
    {
        ++TestEscalationProtection::deletions;
        TestEscalationProtection::registry[key].erase(name);
        return true;
    }
    bool DeleteKey(const std::wstring &key)
    {
        for (auto entry = TestEscalationProtection::registry.begin(); entry != TestEscalationProtection::registry.end();)
            if (entry->first == key || entry->first.find(key + L"\\") == 0) entry = TestEscalationProtection::registry.erase(entry);
            else ++entry;
        return true;
    }
    void CreateKey(const std::wstring &key, bool shared) { CHECK_FALSE(shared); TestEscalationProtection::protectedKeys.push_back(key); }
}

namespace AnyFSE::Tools::Elevated
{
    bool RevokeEscalated() { return SUCCEEDED(EscalationProtection::Revoke()); }
}

namespace AnyFSE::Logging
{
    Logger::Logger(const std::string &name) : m_loggerName(name) {}
    Logger LogManager::GetLogger(const std::string &name) { return Logger(name); }
    void Logger::Error(const char *, ...) {}
}

namespace e = AnyFSE::Configuration::EscalationProtection;
namespace cfg = AnyFSE::Configuration;

struct EscalationProtectionFixture
{
    EscalationProtectionFixture()
    {
        TestEscalationProtection::registry.clear();
        TestEscalationProtection::protectedKeys.clear();
        TestEscalationProtection::launches = TestEscalationProtection::deletions = 0;
        cfg::Config::AsAdmin = false;
        cfg::Config::Launcher = {};
        cfg::Config::StartupApps.clear();
        TestEscalationProtection::savedAsAdmin = false;
        TestEscalationProtection::savedLauncher = {};
        TestEscalationProtection::savedStartup.clear();
        TestEscalationProtection::configSaves = 0;
        TestEscalationProtection::configured = true;
        TestEscalationProtection::configLoads = 0;
        TestEscalationProtection::savesAtElevation = -1;
        TestEscalationProtection::elevationArguments.clear();
    }
};

TEST_CASE_FIXTURE(EscalationProtectionFixture, "Configuration flags alone do not count as administrator approval")
{
    cfg::Config::AsAdmin = true;
    cfg::Config::Launcher.StartCommand = L"C:\\Unapproved.exe";
    cfg::Config::StartupApps = {{L"C:\\Startup.exe", L"--start", true, true}};
    AnyFSE::App::AppSettings::Settings::LauncherApproval launcher;
    AnyFSE::App::AppSettings::Settings::StartupApproval startup;
    launcher.Load();
    startup.Load();

    CHECK_FALSE(launcher.asAdmin);
    CHECK(launcher.Required(cfg::Config::AsAdmin, cfg::Config::Launcher));
    CHECK(startup.apps.empty());
    CHECK(startup.Required(cfg::Config::StartupApps.front()));
    launcher.Revert(cfg::Config::AsAdmin, cfg::Config::Launcher);
    startup.Revert(cfg::Config::StartupApps.front());
    CHECK_FALSE(cfg::Config::AsAdmin);
    CHECK_FALSE(cfg::Config::StartupApps.front().AsAdmin);
    CHECK(cfg::Config::Launcher.StartCommand == L"C:\\Unapproved.exe");
}

TEST_CASE_FIXTURE(EscalationProtectionFixture, "Saving pending settings preserves approval requirements when the dialog is recreated")
{
    e::Write({e::Command(L"C:\\Approved.exe", L"--old"), {}});
    const e::EscalatedApplications registered = e::GetRegistered();
    cfg::Config::AsAdmin = true;
    cfg::Config::Launcher.StartCommand = L"C:\\Edited.exe";
    cfg::Config::Launcher.StartArg = L"--pending";
    cfg::Config::StartupApps = {{L"C:\\Startup.exe", L"--pending", true, true}};
    cfg::Config::Save();
    cfg::Config::Load();
    cfg::Config::LoadLauncherSettings();

    AnyFSE::App::AppSettings::Settings::LauncherApproval launcher;
    AnyFSE::App::AppSettings::Settings::StartupApproval startup;
    launcher.Load();
    startup.Load();
    CHECK(launcher.Required(cfg::Config::AsAdmin, cfg::Config::Launcher));
    CHECK(startup.Required(cfg::Config::StartupApps.front()));
    CHECK(e::GetRequiredAction() == e::Action::Approve);
    CHECK(e::Same(e::GetRegistered(), registered));
    CHECK(TestEscalationProtection::launches == 0);
}

TEST_CASE_FIXTURE(EscalationProtectionFixture, "Launcher approval and revert use the registry command instead of the configured launcher")
{
    const std::wstring path = L"C:\\Program Files\\Approved.exe";
    const std::wstring arguments = L"--one \"two words\"  --three ";
    e::Write({e::Command(path, arguments), {}});
    cfg::Config::AsAdmin = true;
    cfg::Config::Launcher.StartCommand = L"C:\\Other.exe";
    cfg::Config::Launcher.StartArg = L"--other";
    AnyFSE::App::AppSettings::Settings::LauncherApproval approval;
    approval.Load();

    CHECK(approval.asAdmin);
    CHECK(approval.launcher.StartCommand == path);
    CHECK(approval.launcher.StartArg == arguments);
    CHECK(approval.Required(cfg::Config::AsAdmin, cfg::Config::Launcher));
    approval.Revert(cfg::Config::AsAdmin, cfg::Config::Launcher);
    CHECK(cfg::Config::AsAdmin);
    CHECK(cfg::Config::Launcher.StartCommand == path);
    CHECK(cfg::Config::Launcher.StartArg == arguments);
    CHECK_FALSE(approval.Required(cfg::Config::AsAdmin, cfg::Config::Launcher));
    cfg::Config::Launcher.Type = cfg::LauncherType::Custom;
    CHECK_FALSE(approval.Required(true, cfg::Config::Launcher));
}

TEST_CASE_FIXTURE(EscalationProtectionFixture, "Startup approval reads registered commands even when they are absent from configuration")
{
    const cfg::StartupApp approved{L"C:\\Approved.exe", L" --keep \"quotes\" ", true, true};
    e::Write({L"", {e::Command(approved.Path, approved.Args)}});
    cfg::Config::StartupApps = {{L"C:\\Other.exe", L"", true, true}};
    AnyFSE::App::AppSettings::Settings::StartupApproval approval;
    approval.Load();

    REQUIRE(approval.apps.size() == 1);
    CHECK(approval.apps.front().Path == approved.Path);
    CHECK(approval.apps.front().Args == approved.Args);
    CHECK_FALSE(approval.Required(approved));
    CHECK(approval.Required(cfg::Config::StartupApps.front()));
    approval.Revert(cfg::Config::StartupApps.front());
    CHECK_FALSE(cfg::Config::StartupApps.front().AsAdmin);
    CHECK(cfg::Config::StartupApps.front().Path == L"C:\\Other.exe");
}

TEST_CASE_FIXTURE(EscalationProtectionFixture, "Approval refresh follows registry updates and revocations")
{
    const cfg::StartupApp app{L"C:\\App.exe", L"--one", true, true};
    cfg::LauncherConfig current;
    current.StartCommand = app.Path;
    current.StartArg = app.Args;
    AnyFSE::App::AppSettings::Settings::LauncherApproval launcher;
    AnyFSE::App::AppSettings::Settings::StartupApproval startup;
    launcher.Load();
    startup.Load();
    CHECK(launcher.Required(true, current));
    CHECK(startup.Required(app));

    const std::wstring command = e::Command(app.Path, app.Args);
    e::Write({command, {command}});
    launcher.Load();
    startup.Load();
    CHECK_FALSE(launcher.Required(true, current));
    CHECK_FALSE(startup.Required(app));

    e::Write({});
    launcher.Load();
    startup.Load();
    CHECK(launcher.Required(true, current));
    CHECK(startup.Required(app));
}

TEST_CASE_FIXTURE(EscalationProtectionFixture, "Malformed registry commands do not become UI approvals")
{
    const std::wstring malformed[] = {L"", L"unquoted.exe", L"\"\"", L"\"C:\\App.exe", L"\"C:\\App.exe\"extra", L"\"C:\\App.exe\" "};
    for (const std::wstring &command : malformed)
    {
        e::Write({command, {command}});
        CHECK(e::GetApprovedLauncher().StartCommand.empty());
        CHECK(e::GetApprovedStartupApps().empty());
    }
}

TEST_CASE("Elevated command comparison ignores only case")
{
    const std::wstring command = e::Command(L"C:\\Games\\App.exe", L"--one \"two words\" --three");
    CHECK(command == L"\"C:\\Games\\App.exe\" --one \"two words\" --three");
    const e::EscalatedApplications registered{ command, { command } };
    const std::wstring upper = L"\"c:\\games\\APP.EXE\" --ONE \"TWO WORDS\" --THREE";
    CHECK(e::Same(registered, { upper, { upper } }));
    const std::wstring changed[] = {
        L"\"C:\\Games\\App.exe\"  --one \"two words\" --three",
        L"\"C:\\Games\\App.exe\" --three --one \"two words\"",
        L"\"C:/Games/App.exe\" --one \"two words\" --three",
        command + L" "
    };
    for (const std::wstring &value : changed)
    {
        CHECK_FALSE(e::HasOnlyRegisteredApplications({ value, { command } }, registered));
        CHECK_FALSE(e::HasOnlyRegisteredApplications({ command, { value } }, registered));
    }
}

TEST_CASE_FIXTURE(EscalationProtectionFixture, "Command lists include only enabled elevated commands and sort without duplicates")
{
    cfg::Config::AsAdmin = true;
    cfg::Config::Launcher.StartCommand = L"C:\\Launcher.exe";
    cfg::Config::Launcher.StartArg = L"--fullscreen";
    cfg::Config::StartupApps = {
        { L"C:\\z.exe", L"", true, true }, { L"C:\\a.exe", L"--one", true, true },
        { L"c:\\A.EXE", L"--ONE", true, true }, { L"C:\\disabled.exe", L"", false, true },
        { L"C:\\normal.exe", L"", true, false }
    };
    const e::EscalatedApplications commands = e::GetConfigured();
    CHECK(e::GetRequiredAction() == e::Action::Approve);
    REQUIRE(commands.startup.size() == 2);
    CHECK(*commands.startup.begin() == L"\"C:\\a.exe\" --one");
    e::Write(commands);
    CHECK(e::GetRequiredAction() == e::Action::None);
    CHECK(TestEscalationProtection::protectedKeys == std::vector<std::wstring>{ AnyFSE::App::Constants::AnyFseMachineRegKey });
    CHECK(e::Same(e::GetRegistered(), commands));
    cfg::Config::AsAdmin = false;
    cfg::Config::StartupApps.front().AsAdmin = false;
    const e::EscalatedApplications reduced = e::GetConfigured();
    CHECK(e::GetRequiredAction() == e::Action::Revoke);
    CHECK(reduced.launcher.empty());
    CHECK(reduced.startup.size() == 1);
    CHECK(e::HasOnlyRegisteredApplications(reduced, commands));
    CHECK(e::Remove(reduced, e::GetRegistered()));
    CHECK(e::Same(e::GetRegistered(), reduced));
}

TEST_CASE_FIXTURE(EscalationProtectionFixture, "Revoke rejects all additions before deleting anything")
{
    const e::EscalatedApplications original{ L"\"C:\\Launcher.exe\" --one", { L"\"C:\\A.exe\"", L"\"C:\\B.exe\" --one" } };
    e::Write(original);
    e::EscalatedApplications configured = original;
    SUBCASE("New executable replacing B")
    {
        configured.startup.erase(L"\"C:\\B.exe\" --one");
        configured.startup.insert(L"\"C:\\C.exe\" --one");
    }
    SUBCASE("New arguments replacing B")
    {
        configured.startup.erase(L"\"C:\\B.exe\" --one");
        configured.startup.insert(L"\"C:\\B.exe\" --two");
    }
    SUBCASE("New launcher and deleted startup") { configured.launcher += L" "; configured.startup.clear(); }
    SUBCASE("Removed launcher and new startup") { configured.launcher.clear(); configured.startup.insert(L"\"C:\\C.exe\""); }
    CHECK_FALSE(e::Remove(configured, e::GetRegistered()));
    CHECK(TestEscalationProtection::deletions == 0);
    CHECK(e::Same(e::GetRegistered(), original));
}

TEST_CASE_FIXTURE(EscalationProtectionFixture, "Elevated launch executes the approved command and preserves quoted arguments")
{
    const e::EscalatedApplications commands{ L"\"C:\\Program Files\\Launcher.exe\" --name \"two words\"", { L"\"C:\\App.exe\" --one" } };
    e::Write(commands);
    CHECK(e::Start(L"c:\\program files\\launcher.EXE", L"--NAME \"TWO WORDS\"", true) == ERROR_SUCCESS);
    CHECK(TestEscalationProtection::executable == L"C:\\Program Files\\Launcher.exe");
    CHECK(TestEscalationProtection::commandLine == commands.launcher);
    CHECK(e::Start(L"C:\\App.exe", L"--two", false) == ERROR_ACCESS_DENIED);
    CHECK(e::Start(L"C:\\App.exe", L"--one", true) == ERROR_ACCESS_DENIED);
    CHECK(e::Start(L"C:\\App.exe", L"--one", false) == ERROR_SUCCESS);
    CHECK(TestEscalationProtection::launches == 2);
}

TEST_CASE_FIXTURE(EscalationProtectionFixture, "Revoke removes only the user's registry tree when no elevated commands are configured")
{
    e::Write({L"\"C:\\Launcher.exe\"", {L"\"C:\\App.exe\""}});
    const std::wstring otherUser = std::wstring(AnyFSE::App::Constants::AnyFseMachineRegKey) + L"\\other-user";
    TestEscalationProtection::registry[otherUser][L"launcherCommand"] = L"\"C:\\Other.exe\"";

    SUBCASE("Missing configuration") { TestEscalationProtection::configured = false; }
    SUBCASE("Configuration without elevated commands")
    {
        cfg::Config::StartupApps = {{L"C:\\Normal.exe", L"", true, false}, {L"C:\\Disabled.exe", L"", false, true}};
        cfg::Config::Save();
    }

    CHECK(e::Revoke() == S_OK);
    CHECK(TestEscalationProtection::registry.count(e::Key()) == 0);
    CHECK(TestEscalationProtection::registry.count(e::Key() + e::AutostartKey) == 0);
    CHECK(TestEscalationProtection::registry.count(otherUser) == 1);
    CHECK(TestEscalationProtection::configLoads == (TestEscalationProtection::configured ? 1 : 0));
    CHECK(e::Revoke() == S_OK);
}

TEST_CASE_FIXTURE(EscalationProtectionFixture, "Revoke independently reloads and validates the saved configuration")
{
    const e::EscalatedApplications original{ L"\"C:\\Launcher.exe\"", { L"\"C:\\A.exe\"", L"\"C:\\B.exe\" --one" } };
    e::Write(original);
    e::EscalatedApplications configured{ L"", { L"\"C:\\A.exe\"" } };
    bool addition = false;
    SUBCASE("Only removals") {}
    SUBCASE("Replacement command") { configured.startup.insert(L"\"C:\\B.exe\" --two"); addition = true; }
    cfg::Config::StartupApps = { { L"C:\\A.exe", L"", true, true } };
    if (addition) cfg::Config::StartupApps.push_back({ L"C:\\B.exe", L"--two", true, true });
    cfg::Config::Save();
    cfg::Config::StartupApps.clear();
    CHECK(e::Revoke() == (addition ? E_ACCESSDENIED : S_OK));
    CHECK(e::Same(e::GetRegistered(), addition ? original : configured));
    if (addition) CHECK(TestEscalationProtection::deletions == 0);
}

TEST_CASE_FIXTURE(EscalationProtectionFixture, "Saving removals uses the ADMIN handler without confirmation")
{
    const e::EscalatedApplications original{ L"\"C:\\Launcher.exe\"", { L"\"C:\\A.exe\"", L"\"C:\\B.exe\"" } };
    e::Write(original);
    cfg::Config::StartupApps = { { L"C:\\A.exe", L"", true, true }, { L"C:\\B.exe", L"", true, false } };
    CHECK(e::Save(nullptr, e::GetRequiredAction()));
    CHECK(e::Same(e::GetRegistered(), e::GetConfigured()));
    CHECK(e::GetRegistered().launcher.empty());
    CHECK(TestEscalationProtection::configSaves == 1);
    CHECK(TestEscalationProtection::savesAtElevation == -1);
}

TEST_CASE_FIXTURE(EscalationProtectionFixture, "SaveEscalated reads the saved configuration")
{
    const e::EscalatedApplications commands{ L"\"C:\\Launcher.exe\"", { L"\"C:\\App.exe\" --one" } };
    cfg::Config::AsAdmin = true;
    cfg::Config::Launcher.StartCommand = L"C:\\Launcher.exe";
    cfg::Config::StartupApps = { { L"C:\\App.exe", L"--one", true, true } };
    cfg::Config::Save();
    cfg::Config::AsAdmin = false;
    cfg::Config::StartupApps.clear();
    CHECK(e::SaveRequest() == ERROR_SUCCESS);
    CHECK(e::Same(e::GetRegistered(), commands));
}

TEST_CASE_FIXTURE(EscalationProtectionFixture, "Classifying an approval leaves configuration and permissions unchanged")
{
    cfg::Config::AsAdmin = true;
    cfg::Config::Launcher.StartCommand = L"C:\\Launcher.exe";
    CHECK(e::GetRequiredAction() == e::Action::Approve);
    CHECK(e::GetRegistered().launcher.empty());
    CHECK(TestEscalationProtection::deletions == 0);
    CHECK(TestEscalationProtection::configSaves == 0);
}

TEST_CASE_FIXTURE(EscalationProtectionFixture, "Approval saves config before UAC and preserves it when UAC is cancelled")
{
    cfg::Config::AsAdmin = true;
    cfg::Config::Launcher.StartCommand = L"C:\\Launcher.exe";
    CHECK_FALSE(e::Save(nullptr, e::GetRequiredAction()));
    CHECK(TestEscalationProtection::savesAtElevation == 1);
    CHECK(TestEscalationProtection::elevationArguments == L"/SaveEscalated");
    CHECK(TestEscalationProtection::savedLauncher.StartCommand == L"C:\\Launcher.exe");
    CHECK(e::GetRegistered().launcher.empty());
}

TEST_CASE_FIXTURE(EscalationProtectionFixture, "Unchanged permissions save config without confirmation or UAC")
{
    CHECK(e::Save(nullptr, e::GetRequiredAction()));
    CHECK(TestEscalationProtection::configSaves == 1);
    CHECK(TestEscalationProtection::savesAtElevation == -1);
}

