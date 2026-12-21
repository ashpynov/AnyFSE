#include "doctest.h"

#include <filesystem>
#include <fstream>
#include "App/Constants.hpp"
#include "App/Launchers.hpp"
#include "Configuration/Config.hpp"
#include "Logging/LogManager.hpp"
#include "Tools/Paths.hpp"
#include "Tools/nlohmann/json.hpp"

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
            AnyFSE::Configuration::Config::bBaseLoaded = false;
            AnyFSE::Configuration::Config::bLauncherLoaded = false;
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
    void GeForceBorderless() {}
    bool PlayniteSwapLauncher() { return false; }
    bool SteamSwapLauncher() { return false; }
    void FocusLauncher() {}
}

namespace AnyFSE::Logging
{
    Logger::Logger(const std::string &name) : m_loggerName(name) {}
    Logger LogManager::GetLogger(const std::string &name) { return Logger(name); }
}

TEST_CASE_FIXTURE(Test::ConfigFixture, "Missing, empty and malformed configuration default to an empty object")
{
    namespace cfg = AnyFSE::Configuration;
    CHECK(cfg::Config::GetConfig() == json::object());
    for (const char* content : { "", "{", "[] trailing data" })
    {
        std::ofstream(cfg::Config::GetConfigFileA(false)) << content;
        CHECK(cfg::Config::GetConfig() == json::object());
    }
}

TEST_CASE_FIXTURE(Test::ConfigFixture, "GeForce NOW tracks Xbox mode without hotkeys or HID")
{
    namespace cfg = AnyFSE::Configuration;
    cfg::Config::Load();
    cfg::Config::HotkeysEnable = false;
    cfg::Config::AllyHidEnable = false;
    cfg::Config::AllyHidModeMouse = 0;
    cfg::Config::AllyControlModeHotkeys = false;
    cfg::Config::Launcher = cfg::Config::GetLauncherDefaults(cfg::LauncherType::GeForceNow, L"C:\\Games");
    CHECK(cfg::Config::Launcher.OnStarted);
    CHECK(cfg::Config::Launcher.XboxModeChanged);
    CHECK(cfg::Config::IsBackgroundEnabled());

    cfg::Config::Launcher = cfg::Config::GetLauncherDefaults(cfg::LauncherType::Steam, L"C:\\Games");
    CHECK_FALSE(cfg::Config::Launcher.XboxModeChanged);
    CHECK_FALSE(cfg::Config::IsBackgroundEnabled());
}

TEST_CASE_FIXTURE(Test::ConfigFixture, "Registration loads launcher data without runtime callbacks")
{
    namespace cfg = AnyFSE::Configuration;
    cfg::Config::Load();
    REQUIRE(cfg::Config::LoadLauncherSettings());
    const std::wstring installPath = L"C:\\Games\\Steam";
    cfg::Config::Launcher = cfg::Config::GetLauncherDefaults(cfg::LauncherType::SteamBigPicture, installPath);
    cfg::Config::Save();
    CHECK_FALSE(cfg::Config::GetConfig().at("Launcher").contains("Type"));
    cfg::Config::Launcher = cfg::LauncherConfig{};

    cfg::Config::LoadLauncherInfo();
    CHECK(cfg::Config::Launcher.Type == cfg::LauncherType::None);
    CHECK(cfg::Config::Launcher.Name == L"Steam Big Picture");
    CHECK(cfg::Config::Launcher.StartCommand == (std::filesystem::path(installPath) / L"Steam.exe").native());
    CHECK(cfg::Config::Launcher.IconFile == (std::filesystem::path(installPath) / L"Steam.exe").native());
    CHECK_FALSE(cfg::Config::Launcher.OnBoot);
    CHECK_FALSE(cfg::Config::Launcher.OnStarted);
    CHECK_FALSE(cfg::Config::Launcher.OnRestating);
    REQUIRE(cfg::Config::LoadLauncherSettings());

    CHECK(cfg::Config::Launcher.Type == cfg::LauncherType::SteamBigPicture);
    CHECK(cfg::Config::Launcher.StartCommand == (std::filesystem::path(installPath) / L"Steam.exe").native());
    CHECK(cfg::Config::Launcher.StartArg == L"steam://open/bigpicture");
    CHECK(cfg::Config::Launcher.IsTrayAggressive);
    CHECK(cfg::Config::Launcher.OnRestating);
    CHECK_FALSE(cfg::Config::CustomSettings);
}

TEST_CASE_FIXTURE(Test::ConfigFixture, "Saving Native preserves the previous launcher configuration")
{
    namespace cfg = AnyFSE::Configuration;
    cfg::Config::Load();
    REQUIRE(cfg::Config::LoadLauncherSettings());
    SUBCASE("Existing external launcher")
    {
        cfg::Config::Launcher = cfg::Config::GetLauncherDefaults(cfg::LauncherType::Steam, L"C:\\Games\\Steam");
        cfg::Config::Save();
    }
    SUBCASE("No previous launcher") {}
    const json before = cfg::Config::GetConfig();
    cfg::Config::Launcher.Type = cfg::LauncherType::Native;
    cfg::Config::Launcher.Name = L"Native launcher";
    cfg::Config::Launcher.StartCommand = L"Package_family!App";
    cfg::Config::Launcher.IconFile = L"@Package_family!App";
    cfg::Config::SplashShowLogo = false;
    cfg::Config::Save();
    const json after = cfg::Config::GetConfig();
    REQUIRE(after.contains("Launcher") == before.contains("Launcher"));
    if (before.contains("Launcher")) CHECK(after.at("Launcher") == before.at("Launcher"));
    CHECK(after.at("Splash").at("ShowLogo") == false);
}

TEST_CASE_FIXTURE(Test::ConfigFixture, "Registration data supports configs without a saved launcher type")
{
    namespace cfg = AnyFSE::Configuration;
    std::wstring expectedIcon = L"C:\\Games\\Launcher.exe";
    const std::filesystem::path configFile = Test::ConfigRoot / AnyFSE::App::Constants::AnyFseConfigFile;
    SUBCASE("Legacy launcher path")
    {
        expectedIcon = L"custom.ico";
        std::ofstream output(configFile);
        output << R"({"Launcher":{"Path":"C:\\Games\\Launcher.exe","Name":"My launcher","IconFile":"custom.ico"}})";
    }
    SUBCASE("Legacy start command")
    {
        std::ofstream output(configFile);
        output << R"({"Launcher":{"StartCommand":"C:\\Games\\Launcher.exe","Name":"My launcher"}})";
    }
    SUBCASE("An empty icon falls back to the launcher path")
    {
        std::ofstream output(configFile);
        output << R"({"Launcher":{"Path":"C:\\Games\\Launcher.exe","Name":"My launcher","IconFile":""}})";
    }
    SUBCASE("Obsolete type is ignored")
    {
        std::ofstream output(configFile);
        output << R"({"Launcher":{"Type":2,"Path":"C:\\Games\\Launcher.exe","Name":"My launcher"}})";
    }
    cfg::Config::LoadLauncherInfo();
    CHECK(cfg::Config::Launcher.Type == cfg::LauncherType::None);
    CHECK(cfg::Config::Launcher.StartCommand == L"C:\\Games\\Launcher.exe");
    CHECK(cfg::Config::Launcher.Name == L"My launcher");
    CHECK(cfg::Config::Launcher.IconFile == expectedIcon);
    CHECK_FALSE(cfg::Config::Launcher.OnStarted);
}

TEST_CASE_FIXTURE(Test::ConfigFixture, "Missing launcher data clears an earlier selection")
{
    namespace cfg = AnyFSE::Configuration;
    cfg::Config::Launcher = cfg::Config::GetLauncherDefaults(cfg::LauncherType::RetroBat, L"C:\\Games\\RetroBat");
    cfg::Config::CustomSettings = true;
    cfg::Config::LoadLauncherInfo();
    CHECK(cfg::Config::Launcher.Type == cfg::LauncherType::None);
    CHECK(cfg::Config::Launcher.StartCommand.empty());
    CHECK(cfg::Config::Launcher.Name.empty());
    CHECK(cfg::Config::Launcher.IconFile.empty());
    CHECK_FALSE(cfg::Config::Launcher.OnStarted);
    CHECK(cfg::Config::CustomSettings); // Registration metadata must not change runtime preferences.
}

TEST_CASE_FIXTURE(Test::ConfigFixture, "Reloading general settings preserves the active runtime launcher")
{
    namespace cfg = AnyFSE::Configuration;
    cfg::Config::Launcher = cfg::Config::GetLauncherDefaults(cfg::LauncherType::SteamBigPicture, L"C:\\Games\\Steam");
    cfg::Config::Load();
    CHECK(cfg::Config::Launcher.Type == cfg::LauncherType::SteamBigPicture);
    CHECK(cfg::Config::Launcher.OnRestating);
}

TEST_CASE_FIXTURE(Test::ConfigFixture, "Launcher settings restore saved overrides on every load")
{
    namespace cfg = AnyFSE::Configuration;
    cfg::Config::Load();
    REQUIRE(cfg::Config::LoadLauncherSettings());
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

TEST_CASE_FIXTURE(Test::ConfigFixture, "Save preserves the file until both configuration sections are loaded")
{
    namespace cfg = AnyFSE::Configuration;
    const std::filesystem::path configFile = Test::ConfigRoot / AnyFSE::App::Constants::AnyFseConfigFile;
    const json original = {{"QuickStart", true}, {"Unrelated", 42},
        {"Launcher", {{"Path", "C:\\Games\\Steam.exe"}, {"Name", "Saved launcher"}, {"IconFile", "saved.ico"}}}};
    { std::ofstream output(configFile); output << original; }
    SUBCASE("Nothing loaded") {}
    SUBCASE("Only base settings loaded") { cfg::Config::Load(); }
    SUBCASE("Only launcher settings loaded") { REQUIRE(cfg::Config::LoadLauncherSettings()); }
    SUBCASE("Registration metadata is insufficient")
    {
        cfg::Config::Load();
        cfg::Config::LoadLauncherInfo();
    }
    SUBCASE("Loading a launcher preview is insufficient")
    {
        cfg::Config::Load();
        cfg::LauncherConfig preview;
        REQUIRE(cfg::Config::LoadLauncherSettings(L"C:\\Games\\Steam.exe", preview));
    }
    cfg::Config::QuickStart = false;
    cfg::Config::Launcher.Name = L"Must not overwrite saved launcher";
    cfg::Config::Save();
    CHECK(cfg::Config::GetConfig() == original);
}

TEST_CASE_FIXTURE(Test::ConfigFixture, "Save creates a configuration only after both sections have loaded")
{
    namespace cfg = AnyFSE::Configuration;
    const std::filesystem::path configFile = Test::ConfigRoot / AnyFSE::App::Constants::AnyFseConfigFile;
    cfg::Config::Save();
    CHECK_FALSE(std::filesystem::exists(configFile));
    cfg::Config::Load();
    CHECK(cfg::Config::bBaseLoaded);
    CHECK_FALSE(cfg::Config::bLauncherLoaded);
    cfg::Config::Save();
    CHECK_FALSE(std::filesystem::exists(configFile));
    REQUIRE(cfg::Config::LoadLauncherSettings());
    CHECK(cfg::Config::bLauncherLoaded);
    cfg::Config::QuickStart = true;
    cfg::Config::Save();
    REQUIRE(std::filesystem::exists(configFile));
    CHECK(cfg::Config::GetConfig().at("QuickStart") == true);
}

TEST_CASE_FIXTURE(Test::ConfigFixture, "Incomplete reload prevents saving a previously loaded configuration")
{
    namespace cfg = AnyFSE::Configuration;
    cfg::Config::Load();
    REQUIRE(cfg::Config::LoadLauncherSettings());
    const std::filesystem::path configFile = Test::ConfigRoot / AnyFSE::App::Constants::AnyFseConfigFile;
    json original;
    SUBCASE("Failed base reload")
    {
        original = {{"QuickStart", "invalid"}};
        { std::ofstream output(configFile); output << original; }
        CHECK_THROWS(cfg::Config::Load());
        CHECK_FALSE(cfg::Config::bBaseLoaded);
    }
    SUBCASE("Failed launcher reload")
    {
        original = {{"Launcher", {{"Path", 42}}}};
        { std::ofstream output(configFile); output << original; }
        CHECK_THROWS(cfg::Config::LoadLauncherSettings());
        CHECK_FALSE(cfg::Config::bLauncherLoaded);
    }
    SUBCASE("Metadata replaces the fully loaded launcher")
    {
        original = {{"Launcher", {{"Path", "C:\\Games\\Steam.exe"}, {"Name", "Saved launcher"}}}};
        { std::ofstream output(configFile); output << original; }
        cfg::Config::LoadLauncherInfo();
        CHECK_FALSE(cfg::Config::bLauncherLoaded);
    }
    cfg::Config::Save();
    CHECK(cfg::Config::GetConfig() == original);
}

TEST_CASE_FIXTURE(Test::ConfigFixture, "Saving a language change preserves edited launcher settings")
{
    namespace cfg = AnyFSE::Configuration;
    cfg::Config::Load();
    REQUIRE(cfg::Config::LoadLauncherSettings());
    cfg::Config::Launcher = cfg::Config::GetLauncherDefaults(cfg::LauncherType::Custom, L"C:\\Games\\Launcher.exe");
    cfg::Config::Launcher.StartArg = L"--pending";
    cfg::Config::Launcher.WindowTitle = L"Edited title";
    cfg::Config::CustomSettings = true;
    cfg::Config::AsAdmin = true;
    cfg::Config::Locale = L"ru_RU";
    cfg::Config::Save();

    cfg::Config::Launcher = {};
    cfg::Config::Locale.clear();
    cfg::Config::AsAdmin = false;
    cfg::Config::Load();
    REQUIRE(cfg::Config::LoadLauncherSettings());
    CHECK(cfg::Config::Locale == L"ru_RU");
    CHECK(cfg::Config::AsAdmin);
    CHECK(cfg::Config::CustomSettings);
    CHECK(cfg::Config::Launcher.Type == cfg::LauncherType::Custom);
    CHECK(cfg::Config::Launcher.StartCommand == L"C:\\Games\\Launcher.exe");
    CHECK(cfg::Config::Launcher.StartArg == L"--pending");
    CHECK(cfg::Config::Launcher.WindowTitle == L"Edited title");
}
