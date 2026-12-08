#include "doctest.h"

#pragma comment(lib, "ole32.lib")

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <map>
#include <stdexcept>
#include <string>
#include <vector>
#include "App/Constants.hpp"
#define VER_DISPLAY_VERSION_STR "1.2.3"
#include "Installer/AppInstaller/AppInstaller.hpp"
#include "Installer/AppRegister/AppRegister.hpp"
#include "Configuration/Config.hpp"
#include "Logging/LogManager.hpp"
#include "Tools/HomeApp.hpp"
#include "Tools/Elevated.hpp"
#include "Tools/Packages.hpp"
#include "Tools/Paths.hpp"
#include "Tools/PriIndexer.hpp"
#include "Tools/Registry.hpp"
#include "Installer/UninstallRegistration.hpp"
#include "../src/Installer/AppInstaller/AppInstaller_Tools.cpp"
#include "../src/Installer/AppInstaller/AppInstaller_Migrate.cpp"
#include "Installer/AppUninstaller/AppUninstaller.hpp"

namespace Test
{
    namespace fs = std::filesystem;
    namespace c = AnyFSE::App::Constants;

    // All filesystem fixtures stay under build/tests.
    const fs::path Fixture = fs::path(__FILE__).parent_path().parent_path() / L"build/tests/installer";
    const fs::path InstallRoot = Fixture / L"install";
    const fs::path PackageRoot = Fixture / L"package";
    const fs::path CleanupRoot = Fixture / L"cleanup-0.90.27";
    const fs::path CurrentApp = CleanupRoot / L"ArtemShpynov.AnyFSE.bbb8b1ed8905d3e5_by4wjhxmygwn4";
    const fs::path CurrentConfig = CurrentApp / c::AppLocalStateDirectory;
    const std::wstring PackageName = L"AnyFSE.InstallerTest";
    const std::wstring FamilyName = PackageName + L"_test";
    const std::wstring AppUserModelId = FamilyName + L"!App";

    struct Link
    {
        fs::path source;
        fs::path file;
        fs::path destination;
    };

    struct State
    {
        std::vector<std::string> events;
        std::string failAt;
        std::string throwAt;
        DWORD developerMode = 0;
        bool registrationVisible = true;
        std::wstring homeApp;
        std::vector<Link> links;
        fs::path manifestSource;
        fs::path manifestDestination;
        std::wstring manifestIdentity;
        fs::path index;
        std::wstring indexIdentity;
        fs::path installedManifest;
        fs::path externalLocation;
        std::wstring verifiedFamily;
        bool verifiedAllUsers = false;
        std::wstring homeAppKey;
        std::wstring homeAppValue;
        std::wstring registeredUser;
        std::wstring registeredPath;
        std::map<std::wstring, std::wstring> users;
        bool globalUninstall = false;
        std::vector<std::wstring> deletedKeys;
        bool administrator = false;
        bool machineUninstall = true;
        std::map<std::wstring, std::map<std::wstring, std::wstring>> uninstallStrings;
        std::map<std::wstring, std::map<std::wstring, DWORD>> uninstallDwords;
        std::vector<std::pair<std::wstring, bool>> createdKeys;
        std::wstring installedFileVersion;
        std::wstring machineVersion;
        std::wstring userVersion;
    };

    State state;

    void Reset()
    {
        state = State{};
        AnyFSE::Configuration::Config::Launcher = AnyFSE::Configuration::LauncherConfig{};
        AnyFSE::Configuration::Config::Launcher.Name = L"Saved launcher";
        AnyFSE::Configuration::Config::Launcher.IconFile = L"launcher.ico";
        SetLastError(ERROR_SUCCESS);
    }

    bool Step(const std::string &name)
    {
        state.events.push_back(name);
        if (state.throwAt == name)
            throw std::runtime_error("Simulated failure: " + name);
        return state.failAt != name;
    }
}

// These substitutes link against the real registration and Developer Mode implementations.
// They never access HKLM, launch processes/tasks, create links or register Windows packages.
namespace AnyFSE::Tools::Paths
{
    const std::wstring &UserId() { static const std::wstring id = L"test-user-id"; return id; }
    const std::filesystem::path &AppPath() { return Test::CurrentApp; }
    const std::filesystem::path &UserTempPath() { return Test::Fixture; }
    const std::filesystem::path &ConfigPath() { return Test::CurrentConfig; }
    const std::filesystem::path &InstallPath() { return Test::InstallRoot; }
    const std::filesystem::path &PackagePath() { return Test::PackageRoot; }
    const std::wstring &PackageName() { return Test::PackageName; }
    const std::wstring &PackageFamilyName() { return Test::FamilyName; }
    const std::wstring &HomeAppPackageFamilyName() { static const std::wstring family = L"AnyFSE.TestHomeApp"; return family; }
    const std::wstring &AppUserModelId() { return Test::AppUserModelId; }
}

namespace AnyFSE::Configuration
{
    LauncherConfig Config::Launcher;
    void Config::Load() { Test::Step("config.load"); }
    void Config::LoadLauncherInfo() { Test::Step("config.launcher"); }
    void Config::Save() { Test::Step("config.save"); }
}

namespace AnyFSE::Tools::Registry
{
    bool KeyExists(const std::wstring &key)
    {
        CHECK(key == AnyFSE::App::Constants::UninstallAnyFseRegKey);
        return Test::state.machineUninstall;
    }
    bool HasValues(const std::wstring &key)
    {
        CHECK(key == AnyFSE::App::Constants::AnyFseUsersRegKey);
        if (Test::state.throwAt == "users.read") throw std::runtime_error("Cannot read users");
        return !Test::state.users.empty();
    }
    void CreateKey(const std::wstring &key, bool shared) { Test::state.createdKeys.emplace_back(key, shared); }
    std::vector<std::wstring> ValueNames(const std::wstring &key)
    {
        CHECK(key == std::wstring(AnyFSE::App::Constants::AnyFseMachineRegKey) + L"\\Users");
        std::vector<std::wstring> names;
        for (const std::pair<const std::wstring, std::wstring> &user : Test::state.users) names.push_back(user.first);
        return names;
    }
    bool DeleteKey(const std::wstring &key)
    {
        if (key == AnyFSE::Installer::Constants::UninstallUserAnyFseRegKey)
        {
            Test::Step("uninstall.delete");
            Test::state.deletedKeys.push_back(key);
            Test::state.uninstallStrings.erase(key);
            return true;
        }
        CHECK(Test::state.globalUninstall);
        Test::state.deletedKeys.push_back(key);
        if (key == std::wstring(AnyFSE::App::Constants::AnyFseMachineRegKey) + L"\\Users" || key == AnyFSE::App::Constants::AnyFseMachineRegKey)
            Test::state.users.clear();
        return true;
    }
    bool DeleteValue(const std::wstring &key, const std::wstring &value)
    {
        CHECK(key == std::wstring(AnyFSE::App::Constants::AnyFseMachineRegKey) + L"\\Users");
        if (!Test::Step("user.delete")) return false;
        return Test::state.users.erase(value) != 0;
    }
    DWORD ReadDWORD(const std::wstring &, const std::wstring &, DWORD) { return Test::state.developerMode; }
    bool WriteDWORD(const std::wstring &key, const std::wstring &name, DWORD value, DWORD)
    {
        if (key == AnyFSE::App::Constants::UninstallAnyFseRegKey || key == AnyFSE::Installer::Constants::UninstallUserAnyFseRegKey)
        {
            if (!Test::Step("uninstall.write")) return false;
            Test::state.uninstallDwords[key][name] = value;
            return true;
        }
        if (!Test::Step("devmode.write"))
            return false;
        Test::state.developerMode = value;
        SetLastError(ERROR_SUCCESS);
        return true;
    }
    std::wstring ReadString(const std::wstring &key, const std::wstring &value, const std::wstring &)
    {
        if (value == L"DisplayVersion")
        {
            if (key == AnyFSE::App::Constants::UninstallAnyFseRegKey) return Test::state.machineVersion;
            if (key == AnyFSE::Installer::Constants::UninstallUserAnyFseRegKey) return Test::state.userVersion;
        }
        if (value == L"InstallLocation") return {};
        if (key == std::wstring(AnyFSE::App::Constants::AnyFseMachineRegKey) + L"\\Users") return Test::state.users.at(value);
        Test::Step("home.read");
        return Test::state.homeApp;
    }
    bool WriteString(const std::wstring &key, const std::wstring &value, const std::wstring &data)
    {
        if (key == AnyFSE::App::Constants::UninstallAnyFseRegKey || key == AnyFSE::Installer::Constants::UninstallUserAnyFseRegKey)
        {
            if (!Test::Step("uninstall.write")) return false;
            Test::state.uninstallStrings[key][value] = data;
            return true;
        }
        if (key == std::wstring(AnyFSE::App::Constants::AnyFseMachineRegKey) + L"\\Users")
        {
            if (!Test::Step("user.register"))
            {
                SetLastError(ERROR_ACCESS_DENIED);
                return false;
            }
            Test::state.registeredUser = value;
            Test::state.registeredPath = data;
            Test::state.users[value] = data;
            return true;
        }
        Test::state.homeAppKey = key;
        Test::state.homeAppValue = value;
        if (!Test::Step("home.write"))
            return false;
        Test::state.homeApp = data;
        return true;
    }
}

namespace AnyFSE::Tools::Elevated
{
    HRESULT CleanupShared() { return Test::Step("cleanup.request") ? S_OK : E_FAIL; }
    bool RevokeEscalated() { return Test::Step("user.revoke"); }
    bool SetInjectorEnabled(bool) { FAIL("Unexpected injector request in the installer test"); return false; }
    bool StartBackground() { return Test::Step("listener"); }

    bool SetDevMode(bool enable)
    {
        if (Test::state.developerMode == (enable ? 1u : 0u))
            return false;

        if (!Test::Step(enable ? "devmode.enable" : "devmode.disable"))
            return false;
        Test::state.developerMode = enable ? 1 : 0;
        // Successful cleanup can replace a preceding operation's Win32 error.
        SetLastError(ERROR_SUCCESS);
        return true;
    }
}

namespace AnyFSE::Tools::HomeApp
{
    void Register(const Configuration::LauncherConfig &launcher) noexcept
    {
        CHECK(&launcher == &Configuration::Config::Launcher);
        try
        {
            Test::Step("home.register");
        }
        catch (...)
        {
        }
    }
}

namespace AnyFSE::Tools::Process
{
    std::wstring GetFileVersion(const std::wstring &) { return Test::state.installedFileVersion; }
    DWORD FindFirstByExe(const std::wstring &) { FAIL("Unexpected process lookup in the installer test"); return 0; }
}

namespace Ally::Services
{
    bool QueryState(const wchar_t *, DWORD &) { FAIL("Unexpected service lookup in the installer test"); return false; }
    bool EnableInjectorService() { FAIL("Unexpected injector service change in the installer test"); return false; }
    bool EnableAsusOptimizationService() { FAIL("Unexpected ASUS service change in the installer test"); return false; }
}

namespace AnyFSE::Tools::Packages
{
    void CreateLink(const std::filesystem::path &source, const std::filesystem::path &file, const std::filesystem::path &destination)
    {
        Test::state.links.push_back({source, file, destination});
        Test::Step(file == App::Constants::AnyFseExe ? "link.exe" : "link.assets");
    }
    void WriteManifest(const std::filesystem::path &source, const std::filesystem::path &destination,
        const std::wstring &identity, const std::wstring &)
    {
        Test::state.manifestSource = source;
        Test::state.manifestDestination = destination;
        Test::state.manifestIdentity = identity;
        Test::Step("manifest");
    }
    bool InstallPackage(const std::wstring &manifest, const std::wstring &externalLocation)
    {
        Test::state.installedManifest = manifest;
        Test::state.externalLocation = externalLocation;
        return Test::Step("package.install");
    }
    bool IsPackageInstalled(const std::wstring &family, bool allUsers)
    {
        Test::state.verifiedFamily = family;
        Test::state.verifiedAllUsers = allUsers;
        Test::Step("package.verify");
        return Test::state.registrationVisible;
    }
    bool RemovePackage(const std::wstring &, bool) { return Test::Step("package.remove"); }
    void RemovePackagesByNamePrefix(const std::wstring &, const std::wstring &) { CHECK(Test::state.globalUninstall); }
}

namespace AnyFSE::Tools::PriIndexer
{
    void IndexAssets(const std::filesystem::path &output, const std::wstring &identity)
    {
        Test::state.index = output;
        Test::state.indexIdentity = identity;
        Test::Step("index");
    }
}

namespace AnyFSE::Logging
{
    void LogManager::Initialize(const std::string &, LogLevels, const std::wstring &) {}
    void LogManager::DeleteLog() {}
    std::exception Logger::APIError(DWORD, const char *) { return std::exception("Simulated uninstall failure"); }
    Logger::Logger(const std::string &name) : m_loggerName(name) {}
    Logger LogManager::GetLogger(const std::string &name) { return Logger(name); }
    void Logger::Info(const char *, ...) {}
    void Logger::Error(const std::exception &, const char *, ...) { Test::state.events.push_back("cleanup.error"); }
}

namespace AnyFSE::Installer
{
    bool AppUninstaller::DeleteFileWithRetry(const std::wstring &, DWORD) { return Test::Step("ui.delete"); }
    bool AppUninstaller::DeleteFiles(const std::wstring &) { CHECK(Test::state.globalUninstall); return true; }
    bool AppUninstaller::AutoDeleteSelf(const std::wstring &, bool) { CHECK(Test::state.globalUninstall); return true; }
}

namespace AnyFSE::Installer::ScheduledTask
{
    void Delete(const std::wstring &) { CHECK(Test::state.globalUninstall); }
}

namespace AnyFSE::Installer::UninstallCleanup
{
    void StopBackground() { Test::Step("background.stop"); }
    bool StopApplications() { CHECK(Test::state.globalUninstall); return true; }
}

namespace AnyFSE::App::Task
{
    HRESULT RestoreGamingPC() { CHECK(Test::state.globalUninstall); return S_OK; }
}

namespace installer = AnyFSE::Installer;
namespace c = AnyFSE::App::Constants;

namespace AnyFSE::Installer::Admin
{
    BOOL IsRunningAsAdministrator() { return Test::state.administrator ? TRUE : FALSE; }
}

TEST_CASE("Uninstall registration writes the requested hive and quotes executable commands")
{
    Test::Reset();
    bool allUsers = false;
    SUBCASE("Current user") {}
    SUBCASE("All users") { allUsers = true; }
    Test::state.installedFileVersion = L"1.2.3-beta";
    installer::RegisterUninstall(allUsers);
    const wchar_t *key = allUsers ? c::UninstallAnyFseRegKey : installer::Constants::UninstallUserAnyFseRegKey;
    REQUIRE(Test::state.uninstallStrings.size() == 1);
    const std::map<std::wstring, std::wstring> &values = Test::state.uninstallStrings.at(key);
    CHECK(values.at(L"DisplayVersion") == L"1.2.3-beta");
    CHECK(values.at(L"InstallLocation") == Test::InstallRoot.native());
    const std::wstring command = L"\"" + (Test::InstallRoot / L"unins000.exe").native() + L"\"";
    CHECK(values.at(L"UninstallString") == command);
    CHECK(values.at(L"QuietUninstallString") == command + L" /s");
    CHECK(Test::state.uninstallDwords.at(key).at(L"NoModify") == 1);
    CHECK(Test::state.uninstallDwords.at(key).at(L"NoRepair") == 1);
}

TEST_CASE("Shared installation version uses the executable before HKLM and HKCU entries")
{
    Test::Reset();
    std::filesystem::create_directories(Test::InstallRoot);
    const std::filesystem::path executable = Test::InstallRoot / c::AnyFseExe;
    std::ofstream(executable) << "version fixture";
    Test::state.installedFileVersion = L"1.2.3-beta";
    Test::state.machineVersion = L"1.2.2";
    Test::state.userVersion = L"1.2.1";
    std::wstring expected = L"1.2.3-beta";
    SUBCASE("Executable version wins over stale registry entries") {}
    SUBCASE("HKLM fallback") { Test::state.installedFileVersion.clear(); expected = L"1.2.2"; }
    SUBCASE("HKCU fallback")
    {
        Test::state.installedFileVersion.clear();
        Test::state.machineVersion.clear();
        expected = L"1.2.1";
    }
    SUBCASE("Registry entries alone do not count as an installed application")
    {
        std::filesystem::remove(executable);
        expected.clear();
    }
    CHECK(installer::GetInstalledVersion() == expected);
    std::filesystem::remove(executable);
}

TEST_CASE("Full uninstallation removes registered users together with the parent registry key")
{
    Test::Reset();
    Test::state.globalUninstall = true;
    Test::state.users[L"active"] = L"C:\\User\\AnyFSE";
    Test::state.users[L"disabled"] = L"";
    installer::AppUninstaller{}.Uninstall(installer::UninstallMode::Full, [](bool, const std::wstring &) {});
    CHECK(Test::state.users.empty());
    REQUIRE_FALSE(Test::state.deletedKeys.empty());
    CHECK(Test::state.deletedKeys.front() == c::AnyFseMachineRegKey);
}

TEST_CASE("Replacing a version preserves user records and the uninstall registration")
{
    Test::Reset();
    Test::state.globalUninstall = true;
    installer::UninstallMode mode = installer::UninstallMode::Update;
    SUBCASE("Update") {}
    SUBCASE("Downgrade") { mode = installer::UninstallMode::Downgrade; }
    Test::state.users[L"active"] = L"C:\\User\\AnyFSE";
    Test::state.users[L"disabled-a"] = L"";
    Test::state.users[L"disabled-b"] = L"";
    installer::AppUninstaller{}.Uninstall(mode, [](bool, const std::wstring &) {});
    REQUIRE(Test::state.users.size() == 3);
    CHECK(Test::state.users.at(L"active") == L"C:\\User\\AnyFSE");
    CHECK(std::find(Test::state.deletedKeys.begin(), Test::state.deletedKeys.end(), std::wstring(c::AnyFseMachineRegKey) + L"\\Users")
        == Test::state.deletedKeys.end());
    CHECK(Test::state.deletedKeys.empty());
}

TEST_CASE("A local uninstall entry selects current-user removal independently of other users")
{
    for (bool hasUserEntry : {false, true})
    {
        CAPTURE(hasUserEntry);
        CHECK(installer::SelectUninstallMode(hasUserEntry, false, false)
            == (hasUserEntry ? installer::UninstallMode::CurrentUser : installer::UninstallMode::Full));
        CHECK(installer::SelectUninstallMode(hasUserEntry, true, true) == installer::UninstallMode::Update);
        CHECK(installer::SelectUninstallMode(hasUserEntry, true, false) == installer::UninstallMode::Downgrade);
        CHECK(installer::SelectUninstallMode(hasUserEntry, false, false, true) == installer::UninstallMode::Full);
        CHECK(installer::SelectUninstallMode(hasUserEntry, true, true, true) == installer::UninstallMode::Full);
    }
}

TEST_CASE("Current-user removal deletes its entries, requests cleanup and preserves other users")
{
    Test::Reset();
    Test::state.machineUninstall = false;
    Test::state.users[L"test-user-id"] = Test::CurrentApp;
    Test::state.users[L"other-user"] = L"C:\\OtherUser\\AnyFSE";
    SUBCASE("Removal succeeds")
    {
        installer::AppUninstaller uninstaller;
        uninstaller.Uninstall(installer::UninstallMode::CurrentUser, [](bool, const std::wstring &) {});
        CHECK(Test::state.users.count(L"test-user-id") == 0);
        const std::vector<std::string> expected = {
            "background.stop", "package.remove", "package.remove", "user.revoke", "uninstall.delete", "user.delete"};
        CHECK(Test::state.events == expected);
        CHECK(uninstaller.FinishCleanup());
        CHECK(Test::state.events == expected);
        REQUIRE(installer::Register(false));
        CHECK(Test::state.users.at(L"test-user-id") == Test::CurrentApp.wstring());
    }
    SUBCASE("Package removal fails")
    {
        Test::state.failAt = "package.remove";
        CHECK_THROWS(installer::AppUninstaller{}.Uninstall(installer::UninstallMode::CurrentUser, [](bool, const std::wstring &) {}));
        CHECK(Test::state.users.at(L"test-user-id") == Test::CurrentApp.wstring());
    }
    SUBCASE("Revocation fails before deleting the user's entries")
    {
        Test::state.failAt = "user.revoke";
        CHECK_THROWS(installer::AppUninstaller{}.Uninstall(installer::UninstallMode::CurrentUser, [](bool, const std::wstring &) {}));
        CHECK(Test::state.users.at(L"test-user-id") == Test::CurrentApp.wstring());
    }
    SUBCASE("Last user queues cleanup only when finishing the uninstaller")
    {
        Test::state.users.erase(L"other-user");
        installer::AppUninstaller uninstaller;
        uninstaller.Uninstall(installer::UninstallMode::CurrentUser, [](bool, const std::wstring &) {});
        CHECK(Test::state.users.count(L"test-user-id") == 0);
        CHECK(std::count(Test::state.events.begin(), Test::state.events.end(), "cleanup.request") == 0);
        REQUIRE(uninstaller.FinishCleanup());
        CHECK(Test::state.events.back() == "cleanup.request");
        REQUIRE(uninstaller.FinishCleanup());
        CHECK(std::count(Test::state.events.begin(), Test::state.events.end(), "cleanup.request") == 1);
        return;
    }
    SUBCASE("No cleanup while a common installation remains")
    {
        Test::state.users.erase(L"other-user");
        Test::state.machineUninstall = true;
        installer::AppUninstaller uninstaller;
        uninstaller.Uninstall(installer::UninstallMode::CurrentUser, [](bool, const std::wstring &) {});
        REQUIRE(uninstaller.FinishCleanup());
        CHECK(std::count(Test::state.events.begin(), Test::state.events.end(), "cleanup.request") == 0);
        return;
    }
    SUBCASE("Cleanup submission fails after the last user has been removed")
    {
        Test::state.users.erase(L"other-user");
        Test::state.failAt = "cleanup.request";
        installer::AppUninstaller uninstaller;
        uninstaller.Uninstall(installer::UninstallMode::CurrentUser, [](bool, const std::wstring &) {});
        CHECK_FALSE(uninstaller.FinishCleanup());
        return;
    }
    SUBCASE("Cannot read remaining users")
    {
        Test::state.throwAt = "users.read";
        CHECK_THROWS(installer::AppUninstaller{}.Uninstall(installer::UninstallMode::CurrentUser, [](bool, const std::wstring &) {}));
        CHECK(std::count(Test::state.events.begin(), Test::state.events.end(), "cleanup.request") == 0);
    }
    CHECK(Test::state.users.at(L"other-user") == L"C:\\OtherUser\\AnyFSE");
}

TEST_CASE("Installer selects installation, update and registration without changing the machine")
{
    struct Scenario
    {
        bool registered;
        bool installed;
        bool autoUpdate;
        installer::InstallMode expected;
    };
    const Scenario scenarios[] = {
        {false, false, false, installer::InstallMode::Install},
        {false, false, true, installer::InstallMode::Update},
        {false, true, false, installer::InstallMode::RegisterOnly},
        {false, true, true, installer::InstallMode::RegisterOnly},
        {true, false, false, installer::InstallMode::Update},
        {true, false, true, installer::InstallMode::Update},
        {true, true, false, installer::InstallMode::Update},
        {true, true, true, installer::InstallMode::Update}
    };
    for (const Scenario &scenario : scenarios)
    {
        CAPTURE(scenario.registered);
        CAPTURE(scenario.installed);
        CAPTURE(scenario.autoUpdate);
        CHECK(installer::SelectInstallMode(scenario.registered, scenario.installed, scenario.autoUpdate, L"1.2.3") == scenario.expected);
    }
}

TEST_CASE("Registration-only mode requires the exact installer version in the Uninstall entry")
{
    CHECK_FALSE(installer::HasMatchingInstallation(false, L"1.2.3", L"1.2.3"));
    CHECK(installer::HasMatchingInstallation(true, L"1.2.3", L"1.2.3"));
    for (bool autoUpdate : {false, true})
    {
        CAPTURE(autoUpdate);
        CHECK(installer::SelectInstallMode(false, true, autoUpdate, L"1.2.3") == installer::InstallMode::RegisterOnly);
        for (const wchar_t *installedVersion : {L"", L"1.2.2", L"1.2.4", L"1.2.3.0", L"1.2.3-beta"})
        {
            CAPTURE(installedVersion);
            CHECK(installer::SelectInstallMode(false, true, autoUpdate, installedVersion) == installer::InstallMode::Update);
        }
        CHECK_FALSE(installer::HasMatchingInstallation(true, L"", L""));
    }
}

TEST_CASE("Installer removes only one matching 0.90.27 package directory per call")
{
    namespace fs = std::filesystem;
    const fs::path &root = Test::CleanupRoot;
    const fs::path first = root / L"ArtemShpynov.AnyFSE.qewb3vc90q9ya-z9_by4wjhxmygwn4";
    const fs::path second = root / L"ArtemShpynov.AnyFSE.1234567890123-ab_by4wjhxmygwn4";
    const fs::path otherPublisher = root / L"ArtemShpynov.AnyFSE.qewb3vc90q9ya-z9_by4wjhxmygwn5";
    const fs::path otherApp = root / L"ArtemShpynov.AnyXYZ.qewb3vc90q9ya-z9_by4wjhxmygwn4";
    const fs::path shortName = root / L"ArtemShpynov.AnyFSE.qewb3vc90q9ya-z_by4wjhxmygwn4";
    const fs::path file = root / L"ArtemShpynov.AnyFSE.1234567890123-xy_by4wjhxmygwn4";
    fs::remove_all(root);
    for (const fs::path &directory : {first, second, Test::CurrentApp, otherPublisher, otherApp, shortName})
        fs::create_directories(directory / c::AppLocalStateDirectory);
    std::ofstream(file) << "keep";

    installer::Delete_0_90_27_Directory();
    CHECK(fs::exists(first) != fs::exists(second));

    installer::Delete_0_90_27_Directory();
    CHECK_FALSE(fs::exists(first));
    CHECK_FALSE(fs::exists(second));

    installer::Delete_0_90_27_Directory();
    for (const fs::path &directory : {Test::CurrentApp, otherPublisher, otherApp, shortName})
        CHECK(fs::is_directory(directory / c::AppLocalStateDirectory));
    CHECK(fs::is_regular_file(file));
    fs::remove_all(root);
}

TEST_CASE("Installer migrates only the legacy package config and preserves the current config")
{
    namespace fs = std::filesystem;
    const fs::path &root = Test::CleanupRoot;
    const fs::path legacy = root / L"ArtemShpynov.AnyFSE_by4wjhxmygwn4";
    const fs::path source = legacy / c::AppLocalStateDirectory / c::AnyFseConfigFile;
    const fs::path previous = root / L"ArtemShpynov.AnyFSE.previous_test" / c::AppLocalStateDirectory;
    const fs::path config = Test::CurrentConfig / c::AnyFseConfigFile;
    fs::remove_all(root);
    fs::create_directories(previous);
    std::ofstream(previous / c::AnyFseConfigFile) << "previous";
    fs::create_directories(source.parent_path());
    CHECK_FALSE(installer::MigrateConfig());
    CHECK_FALSE(fs::exists(config));

    std::ofstream(source) << "legacy";
    REQUIRE(installer::MigrateConfig());
    std::string contents;
    std::ifstream(config) >> contents;
    CHECK(contents == "legacy");

    std::ofstream(config) << "current";
    CHECK_FALSE(installer::MigrateConfig());
    std::ifstream(config) >> contents;
    CHECK(contents == "current");
    fs::remove_all(root);
}

TEST_CASE("Registration uses the shared installation and current user's package without removing packages")
{
    Test::Reset();
    REQUIRE(installer::Register());
    CHECK(Test::state.uninstallStrings.empty());
    const std::vector<std::string> expected = {
        "config.load", "config.launcher", "devmode.enable", "link.exe", "link.assets", "manifest", "index", "package.install",
        "package.verify", "devmode.disable", "home.read", "user.register", "listener"
    };
    CHECK(Test::state.events == expected);
    REQUIRE(Test::state.links.size() == 2);
    CHECK(Test::state.links[0].source == Test::InstallRoot);
    CHECK(Test::state.links[0].file == c::AnyFseExe);
    CHECK(Test::state.links[0].destination == Test::PackageRoot);
    CHECK(Test::state.links[1].source == Test::InstallRoot);
    CHECK(Test::state.links[1].file == c::AssetsDirectory);
    CHECK(Test::state.links[1].destination == Test::PackageRoot);
    CHECK(Test::state.manifestSource == Test::InstallRoot / c::AppxManifestFile);
    CHECK(Test::state.manifestDestination == Test::PackageRoot / c::AppxManifestFile);
    CHECK(Test::state.manifestIdentity == Test::PackageName);
    CHECK(Test::state.index == Test::PackageRoot / c::ResourceIndexFile);
    CHECK(Test::state.indexIdentity == Test::PackageName);
    CHECK(Test::state.installedManifest == Test::state.manifestDestination);
    CHECK(Test::state.externalLocation == Test::PackageRoot);
    CHECK(Test::state.verifiedFamily == Test::FamilyName);
    CHECK_FALSE(Test::state.verifiedAllUsers);
    CHECK(Test::state.developerMode == 0);
}

TEST_CASE("Silent registration leaves background startup to its caller after the registration task completes")
{
    Test::Reset();
    Test::state.throwAt = "listener";
    REQUIRE(installer::Register(false));
    CHECK(Test::state.registeredUser == L"test-user-id");
    CHECK(Test::state.registeredPath == Test::CurrentApp.wstring());
    CHECK(std::find(Test::state.events.begin(), Test::state.events.end(), "package.verify") != Test::state.events.end());
    CHECK(std::find(Test::state.events.begin(), Test::state.events.end(), "listener") == Test::state.events.end());
    CHECK(Test::state.developerMode == 0);
}

TEST_CASE("Registration reports package failure and preserves its error after Developer Mode cleanup")
{
    Test::Reset();
    SUBCASE("Deployment returned false") { Test::state.failAt = "package.install"; }
    SUBCASE("Deployment succeeded but the package is absent") { Test::state.registrationVisible = false; }
    const bool success = installer::Register();
    const DWORD error = GetLastError();
    CHECK_FALSE(success);
    CHECK(Test::state.registeredUser.empty());
    CHECK(error == ERROR_INSTALL_FAILURE);
    CHECK(Test::state.developerMode == 0);
    CHECK(Test::state.events.back() == "devmode.disable");
    CHECK(std::find(Test::state.events.begin(), Test::state.events.end(), "config.save") == Test::state.events.end());
    CHECK(std::find(Test::state.events.begin(), Test::state.events.end(), "listener") == Test::state.events.end());
}

TEST_CASE("A shared user marker write failure does not prevent package registration or background startup")
{
    Test::Reset();
    Test::state.failAt = "user.register";
    CHECK(installer::Register());
    CHECK(Test::state.registeredUser.empty());
    CHECK(std::find(Test::state.events.begin(), Test::state.events.end(), "listener") != Test::state.events.end());
}

TEST_CASE("Private registration creates or refreshes only the current user's uninstall entry")
{
    Test::Reset();
    Test::state.machineUninstall = false;
    Test::state.installedFileVersion = L"1.2.3";
    SUBCASE("New user") {}
    SUBCASE("Already registered user") { Test::state.users[L"test-user-id"] = Test::CurrentApp; }
    REQUIRE(installer::Register(false));
    REQUIRE(Test::state.uninstallStrings.size() == 1);
    CHECK(Test::state.uninstallStrings.count(installer::Constants::UninstallUserAnyFseRegKey) == 1);
    CHECK(Test::state.users.at(L"test-user-id") == Test::CurrentApp.native());
    REQUIRE(installer::Register(false));
    CHECK(Test::state.uninstallStrings.size() == 1);
}

TEST_CASE("Registration exceptions restore Developer Mode and stop subsequent operations")
{
    for (const char *step : {"link.exe", "link.assets", "manifest", "index", "package.install", "package.verify"})
    {
        CAPTURE(step);
        Test::Reset();
        Test::state.throwAt = step;
        CHECK_THROWS_AS(installer::Register(), std::runtime_error);
        CHECK(Test::state.developerMode == 0);
        CHECK(std::count(Test::state.events.begin(), Test::state.events.end(), "devmode.disable") == 1);
        CHECK(std::find(Test::state.events.begin(), Test::state.events.end(), "listener") == Test::state.events.end());
    }
}

TEST_CASE("Registration continues when Developer Mode returns false")
{
    Test::Reset();
    Test::state.failAt = "devmode.enable";
    CHECK(installer::Register());
    CHECK(Test::state.links.size() == 2);
    CHECK(Test::state.developerMode == 0);
    CHECK(std::find(Test::state.events.begin(), Test::state.events.end(), "package.install") != Test::state.events.end());
}

TEST_CASE("Registration leaves pre-existing Developer Mode enabled")
{
    Test::Reset();
    Test::state.developerMode = 1;
    REQUIRE(installer::Register());
    CHECK(Test::state.developerMode == 1);
    CHECK(std::find(Test::state.events.begin(), Test::state.events.end(), "devmode.enable") == Test::state.events.end());
    CHECK(std::find(Test::state.events.begin(), Test::state.events.end(), "devmode.disable") == Test::state.events.end());
}

TEST_CASE("Registration migrates an AnyFSE home app but preserves an unrelated home app")
{
    Test::Reset();
    SUBCASE("Legacy home app") { Test::state.homeApp = c::LegacyAppUserModelId; }
    SUBCASE("Previous per-user home app") { Test::state.homeApp = std::wstring(c::PackageNamePrefix) + L"previous!App"; }
    SUBCASE("Unrelated home app")
    {
        Test::state.homeApp = L"Other.Application!App";
        REQUIRE(installer::Register());
        CHECK(Test::state.homeApp == L"Other.Application!App");
        CHECK(std::find(Test::state.events.begin(), Test::state.events.end(), "home.write") == Test::state.events.end());
        return;
    }
    REQUIRE(installer::Register());
    CHECK(Test::state.homeApp == Test::AppUserModelId);
    CHECK(Test::state.homeAppKey == c::GamingHomeAppRegKey);
    CHECK(Test::state.homeAppValue == c::GamingHomeAppRegValue);
    CHECK(std::count(Test::state.events.begin(), Test::state.events.end(), "home.register") == 1);
}

TEST_CASE("Home app migration failures do not prevent Background startup")
{
    for (const char *step : {"home.write", "home.register"})
    {
        CAPTURE(step);
        Test::Reset();
        Test::state.homeApp = c::LegacyAppUserModelId;
        if (std::string(step) == "home.register") Test::state.throwAt = step;
        else Test::state.failAt = step;
        CHECK(installer::Register());
        CHECK(Test::state.developerMode == 0);
        CHECK(std::count(Test::state.events.begin(), Test::state.events.end(), "home.register") == 1);
        CHECK(Test::state.events.back() == "listener");
    }
}

TEST_CASE("Matching native home app icon skips HomeApp registration but registers the AnyFSE package")
{
    Test::Reset();
    Test::state.homeApp = c::LegacyAppUserModelId;
    AnyFSE::Configuration::Config::Launcher.IconFile = L"@" + Test::state.homeApp;
    REQUIRE(installer::Register());
    CHECK(std::count(Test::state.events.begin(), Test::state.events.end(), "package.install") == 1);
    CHECK(std::find(Test::state.events.begin(), Test::state.events.end(), "home.write") == Test::state.events.end());
    CHECK(std::find(Test::state.events.begin(), Test::state.events.end(), "home.register") == Test::state.events.end());
    CHECK(Test::state.homeApp == c::LegacyAppUserModelId);
    CHECK(Test::state.events.back() == "listener");
}

TEST_CASE("HomeApp registration requires both a saved name and icon")
{
    Test::Reset();
    Test::state.homeApp = c::LegacyAppUserModelId;
    SUBCASE("Missing name") { AnyFSE::Configuration::Config::Launcher.Name.clear(); }
    SUBCASE("Missing icon") { AnyFSE::Configuration::Config::Launcher.IconFile.clear(); }
    SUBCASE("Missing both")
    {
        AnyFSE::Configuration::Config::Launcher.Name.clear();
        AnyFSE::Configuration::Config::Launcher.IconFile.clear();
    }
    REQUIRE(installer::Register());
    CHECK(std::count(Test::state.events.begin(), Test::state.events.end(), "package.install") == 1);
    CHECK(std::find(Test::state.events.begin(), Test::state.events.end(), "home.register") == Test::state.events.end());
    CHECK(Test::state.events.back() == "listener");
}
