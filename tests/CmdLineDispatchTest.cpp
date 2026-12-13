#include "doctest.h"
#include <filesystem>
#include "App/CmdLine.hpp"
#include "Options/Options.hpp"
#include "App/App.hpp"
#include "App/Constants.hpp"
#include "App/GamingExperience.hpp"
#include "App/Launchers.hpp"
#include "Ally/Ally.hpp"
#include "Tools/Paths.hpp"
#include "Tools/Packages.hpp"
#include "Tools/HomeApp.hpp"
#include "Tools/Registry.hpp"
#include "Logging/LogManager.hpp"

namespace TestCmdLine
{
    static bool configured = true;
    static bool packageInstalled = true;
    static const std::wstring PackageFamily = L"AnyFSE.TestFamily";
    static int launcherCalls = 0;
    static int startupCalls = 0;
    static AnyFSE::App::GamingExperience::ConfirmationMode mode = AnyFSE::App::GamingExperience::Ask;
    static std::wstring libraryArguments;
    static std::filesystem::path libraryPath;
}

namespace AnyFSE::Configuration
{
    LauncherConfig Config::Launcher;
    LogLevels Config::LogLevel = LogLevels::Disabled;
    std::wstring Config::LogPath;
    bool Config::IsConfigured() { return TestCmdLine::configured; }
    bool Config::IsBackgroundEnabled() { return false; }
}

namespace AnyFSE::App
{
    int CallLibrary(const WCHAR *library, HINSTANCE, HINSTANCE, LPWSTR arguments, int)
    {
        TestCmdLine::libraryPath = library;
        TestCmdLine::libraryArguments = arguments;
        return ERROR_INSTALL_FAILURE;
    }
    int ShowSettings() { return 0; }
    bool GamingExperience::IsFullscreenMode() { return false; }
    bool GamingExperience::EnterFSEMode(ConfirmationMode mode) { TestCmdLine::mode = mode; return true; }
}

namespace AnyFSE::App::Launchers
{
    void StartLauncher(bool elevated) { CHECK_FALSE(elevated); ++TestCmdLine::launcherCalls; }
    void LaunchStartupApps(bool elevated) { CHECK(elevated); ++TestCmdLine::startupCalls; }
}

namespace AnyFSE::Tools::Paths
{
    const std::wstring &PackageFamilyName() { return TestCmdLine::PackageFamily; }
    const std::filesystem::path &ExePath()
    {
        static const std::filesystem::path path = L"C:\\AnyFSE";
        return path;
    }
}

namespace AnyFSE::Tools::Packages
{
    bool IsPackageInstalled(const std::wstring &family, bool allUsers)
    {
        CHECK(family == TestCmdLine::PackageFamily);
        CHECK_FALSE(allUsers);
        return TestCmdLine::packageInstalled;
    }
}

namespace AnyFSE::Tools::Registry
{
    std::wstring ReadString(const std::wstring &, const std::wstring &, const std::wstring &) { return L"AnyFSE"; }
}

namespace AnyFSE::Tools::HomeApp
{
    bool IsAnyFSE(const std::wstring &) { return true; }
}

namespace AnyFSE::Logging
{
    Logger::Logger(const std::string &name) : m_loggerName(name) {}
    Logger LogManager::GetLogger(const std::string &name) { return Logger(name); }
    void LogManager::Initialize(const std::string &, LogLevels, const std::wstring &) {}
    void Logger::Debug(const char *, ...) {}
    void Logger::Warn(const char *, ...) {}
}

namespace Ally
{
    DWORD WINAPI Background(LPVOID) { FAIL("Disabled background listener should not start"); return 0; }
}

TEST_CASE("Application commands recognize complete parameter names in protocol and query forms")
{
    namespace cmd = AnyFSE::App::CmdLine;
    std::wstring command = L"anyfse:///launcher?extra=value";
    opt::Parse(command);
    int result = -1;
    TestCmdLine::launcherCalls = 0;
    TestCmdLine::startupCalls = 0;
    CHECK(cmd::Launcher(result));
    CHECK(result == 0);
    CHECK(TestCmdLine::launcherCalls == 1);
    command = L"/launcherExtra";
    opt::Parse(command);
    CHECK_FALSE(cmd::Launcher(result));
    CHECK(TestCmdLine::launcherCalls == 1);
    command = L"anyfse:///?ADMINAPPS&extra";
    opt::Parse(command);
    CHECK(cmd::AdminApps(result));
    CHECK(TestCmdLine::startupCalls == 1);
    command = L"anyfse:///Background?extra";
    opt::Parse(command);
    CHECK(cmd::Background(result));
}

TEST_CASE("FSE variants preserve mode selection and reject names with additional suffixes")
{
    namespace cmd = AnyFSE::App::CmdLine;
    namespace app = AnyFSE::App;
    int result = -1;
    std::wstring command = L"anyfse:///FSENow?extra";
    opt::Parse(command);
    CHECK((opt::FSE() || opt::FSENow() || opt::FSEReboot()));
    CHECK(cmd::FSE(result));
    CHECK(TestCmdLine::mode == app::GamingExperience::Now);
    command = L"/FSE&FSENow&FSEReboot";
    opt::Parse(command);
    CHECK(cmd::FSE(result));
    CHECK(TestCmdLine::mode == app::GamingExperience::Reboot);
    command = L"/FSE";
    opt::Parse(command);
    CHECK(cmd::FSE(result));
    CHECK(TestCmdLine::mode == app::GamingExperience::Ask);
    command = L"/FSEextra /FSENowExtra /FSERebootExtra";
    opt::Parse(command);
    CHECK_FALSE((opt::FSE() || opt::FSENow() || opt::FSEReboot()));
    CHECK_FALSE(cmd::FSE(result));
}

TEST_CASE("Registration uses the Install DLL and preserves its exit code")
{
    namespace cmd = AnyFSE::App::CmdLine;
    std::wstring command = L"anyfse:/// SILENT & register = ";
    opt::Parse(command);
    int result = 0;
    CHECK(cmd::Register(result));
    CHECK(result == ERROR_INSTALL_FAILURE);
    CHECK(TestCmdLine::libraryArguments == AnyFSE::App::Constants::RegisterSilentArguments);
    CHECK(TestCmdLine::libraryPath == L"C:\\AnyFSE\\AnyFSE.Register.dll");
    opt::Parse(L"/register");
    CHECK(cmd::Register(result));
    CHECK(TestCmdLine::libraryArguments == AnyFSE::App::Constants::RegisterArgument);
    for (const wchar_t *input : {L"/silent", L"/registerExtra /silent", L"/other=register&silent"})
    {
        command = input;
        opt::Parse(command);
        CHECK_FALSE((opt::Register() && opt::Silent()));
        CHECK_FALSE(cmd::Register(result));
    }
}

TEST_CASE("Empty startup command checks user package registration independently of configuration")
{
    namespace cmd = AnyFSE::App::CmdLine;
    int result = -1;
    opt::Parse(L"");
    TestCmdLine::configured = true;
    TestCmdLine::packageInstalled = false;
    CHECK(cmd::Register(result));
    CHECK(result == ERROR_INSTALL_FAILURE);
    CHECK(TestCmdLine::libraryArguments == AnyFSE::App::Constants::RegisterArgument);
    CHECK(TestCmdLine::libraryPath == L"C:\\AnyFSE\\AnyFSE.Register.dll");

    TestCmdLine::configured = false;
    TestCmdLine::packageInstalled = true;
    TestCmdLine::libraryPath.clear();
    result = -1;
    CHECK_FALSE(cmd::Register(result));
    CHECK(result == -1);
    CHECK(TestCmdLine::libraryPath.empty());

    opt::Parse(L"/launcher");
    TestCmdLine::packageInstalled = false;
    CHECK_FALSE(cmd::Register(result));
    CHECK(TestCmdLine::libraryPath.empty());
    TestCmdLine::configured = true;
    TestCmdLine::packageInstalled = true;
}

TEST_CASE("Settings retains configuration fallback and matches the explicit parameter exactly")
{
    namespace cmd = AnyFSE::App::CmdLine;
    AnyFSE::Configuration::Config::Launcher.Type = AnyFSE::Configuration::LauncherType::Custom;
    AnyFSE::Configuration::Config::Launcher.StartCommand = L"test://launcher";
    TestCmdLine::configured = true;
    std::wstring command = L"anyfse:///SettingsExtra";
    opt::Parse(command);
    CHECK_FALSE(cmd::AsSettings());
    command = L"anyfse:/// Settings ?extra";
    opt::Parse(command);
    CHECK(cmd::AsSettings());
    command = L"/unrelated";
    opt::Parse(command);
    TestCmdLine::configured = false;
    CHECK(cmd::AsSettings());
    TestCmdLine::configured = true;
    command.clear();
    opt::Parse(command);
    CHECK(cmd::AsSettings());
}
