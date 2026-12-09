#include "doctest.h"

#include <filesystem>
#include "App/Constants.hpp"
#include "App/Launchers.hpp"
#include "Configuration/Config.hpp"
#include "Logging/LogManager.hpp"
#include "Tools/Paths.hpp"

namespace Test
{
    const std::filesystem::path ConfigRoot = std::filesystem::path(__FILE__).parent_path().parent_path() / L"build/tests/config";

    struct ConfigFixture
    {
        ConfigFixture()
        {
            std::filesystem::create_directories(ConfigRoot);
            std::filesystem::remove(ConfigRoot / AnyFSE::App::Constants::AnyFseConfigFile);
            AnyFSE::Configuration::Config::Launcher = AnyFSE::Configuration::LauncherConfig{};
            AnyFSE::Configuration::Config::CustomSettings = false;
        }

        ~ConfigFixture()
        {
            std::filesystem::remove(ConfigRoot / AnyFSE::App::Constants::AnyFseConfigFile);
        }
    };
}

// Keep configuration files under build/tests and avoid launching real applications.
namespace AnyFSE::Tools::Paths
{
    const std::filesystem::path &ConfigPath() { return Test::ConfigRoot; }
    const std::filesystem::path &LogsPath() { return Test::ConfigRoot; }
}

namespace AnyFSE::App::Launchers
{
    void PlayniteOnBoot() {}
    void PlayniteOnStarted() {}
    bool PlayniteSwapLauncher() { return false; }
    bool SteamSwapLauncher() { return false; }
    void FocusLauncher() {}
}

namespace AnyFSE::Logging
{
    Logger::Logger(const std::string &name) : m_loggerName(name) {}
    Logger LogManager::GetLogger(const std::string &name) { return Logger(name); }
}

TEST_CASE_FIXTURE(Test::ConfigFixture, "Launcher settings load separately from general configuration")
{
    namespace cfg = AnyFSE::Configuration;
    const std::wstring installPath = L"C:\\Games\\Steam";
    cfg::Config::Launcher = cfg::Config::GetLauncherDefaults(cfg::LauncherType::SteamBigPicture, installPath);
    cfg::Config::Save();
    cfg::Config::Launcher = cfg::LauncherConfig{};

    cfg::Config::Load();
    CHECK(cfg::Config::Launcher.Type == cfg::LauncherType::None);
    REQUIRE(cfg::Config::LoadLauncherSettings());

    CHECK(cfg::Config::Launcher.Type == cfg::LauncherType::SteamBigPicture);
    CHECK(cfg::Config::Launcher.StartCommand == (std::filesystem::path(installPath) / L"Steam.exe").native());
    CHECK(cfg::Config::Launcher.StartArg == L"steam://open/bigpicture");
    CHECK(cfg::Config::Launcher.IsTrayAggressive);
    CHECK(cfg::Config::Launcher.OnRestating.HasSubscribe());
    CHECK_FALSE(cfg::Config::CustomSettings);
}

TEST_CASE_FIXTURE(Test::ConfigFixture, "Launcher settings restore saved overrides on every load")
{
    namespace cfg = AnyFSE::Configuration;
    cfg::Config::Launcher = cfg::Config::GetLauncherDefaults(cfg::LauncherType::Steam, L"C:\\Games\\Steam");
    cfg::Config::CustomSettings = true;
    cfg::Config::Launcher.Name = L"My Steam";
    cfg::Config::Launcher.StartArg = L"-silent";
    cfg::Config::Launcher.ProcessName = L"custom-process.exe";
    cfg::Config::Launcher.ClassName = L"CustomWindow";
    cfg::Config::Launcher.WindowTitle = L"Custom title";
    cfg::Config::Save();
    cfg::Config::Launcher = cfg::LauncherConfig{};
    cfg::Config::CustomSettings = false;

    cfg::Config::Load();
    REQUIRE(cfg::Config::LoadLauncherSettings());

    CHECK(cfg::Config::CustomSettings);
    CHECK(cfg::Config::Launcher.Name == L"My Steam");
    CHECK(cfg::Config::Launcher.StartArg == L"-silent");
    CHECK(cfg::Config::Launcher.ProcessName == L"custom-process.exe");
    CHECK(cfg::Config::Launcher.ClassName == L"CustomWindow");
    CHECK(cfg::Config::Launcher.WindowTitle == L"Custom title");

    cfg::Config::Launcher.StartCommand.clear();
    REQUIRE(cfg::Config::LoadLauncherSettings());
    CHECK_FALSE(cfg::Config::Launcher.StartCommand.empty());
}
