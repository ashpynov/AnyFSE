#include "doctest.h"
#include <stdexcept>
#include <string>
#include "Installer/AppRegister/AppRegister.hpp"
#include "Installer/Wizzard.hpp"
#include "Logging/LogManager.hpp"

int WINAPI Main(HINSTANCE, HINSTANCE, LPWSTR, int);

namespace TestInstallModule
{
    static bool installed = false;
    static int settings = 0;
    static int registrations = 0;
    static int dialogs = 0;
    static bool runAction = false;
    static bool succeeds = true;
    static bool throws = false;
    static HRESULT dialogResult = S_OK;
}

namespace AnyFSE::App::AppSettings::Settings
{
    int ShowSettings(HINSTANCE)
    {
        ++TestInstallModule::settings;
        return 42;
    }
}

namespace AnyFSE::Wizzard
{
    HRESULT ShowWizzard(WizzardId id, const ActionCallback& action, WizzardOption option)
    {
        CHECK(id == WizzardId::Register);
        CHECK(option == WizzardOption::None);
        ++TestInstallModule::dialogs;
        if (!TestInstallModule::runAction)
            return TestInstallModule::dialogResult;

        int calls = 0;
        const HRESULT result = action(WizzardStage::RegisterUser, [&](bool success, const std::wstring& key)
        {
            if (calls++ == 0)
            {
                CHECK(success);
                CHECK(key == L"progressRegisterPackage");
            }
            else
            {
                CHECK(success == TestInstallModule::succeeds);
                CHECK(key.empty());
            }
        });
        CHECK(calls == 2);
        return result;
    }
}

namespace AnyFSE::Installer
{
    bool IsRegistered() { return TestInstallModule::installed; }

    bool Register(bool startBackground)
    {
        CHECK(startBackground == TestInstallModule::runAction);
        ++TestInstallModule::registrations;
        if (TestInstallModule::throws) throw std::runtime_error("Expected registration failure");
        SetLastError(ERROR_ACCESS_DENIED);
        TestInstallModule::installed = TestInstallModule::succeeds;
        return TestInstallModule::succeeds;
    }

}

namespace AnyFSE::Logging
{
    Logger::Logger(const std::string &name) : m_loggerName(name) {}
    Logger LogManager::GetLogger(const std::string &name) { return Logger(name); }
    void Logger::Error(const std::exception &, const char *, ...) {}
    void Logger::Error(const char *, ...) {}
}

TEST_CASE("UI DLL runs silent registration without opening a dialog")
{
    TestInstallModule::registrations = 0;
    TestInstallModule::dialogs = 0;
    TestInstallModule::runAction = false;
    TestInstallModule::succeeds = true;
    TestInstallModule::throws = false;
    for (const wchar_t *input : {L"/register /silent", L"/register /s", L"/silent /register"})
    {
        std::wstring arguments = input;
        CHECK(Main(nullptr, nullptr, arguments.data(), 0) == ERROR_SUCCESS);
    }
    CHECK(TestInstallModule::registrations == 3);
    CHECK(TestInstallModule::dialogs == 0);
}

TEST_CASE("UI DLL preserves registration errors and catches exceptions")
{
    std::wstring arguments = L"/register /silent";
    TestInstallModule::succeeds = false;
    TestInstallModule::throws = false;
    CHECK(Main(nullptr, nullptr, arguments.data(), 0) == ERROR_ACCESS_DENIED);
    TestInstallModule::throws = true;
    CHECK(Main(nullptr, nullptr, arguments.data(), 0) == ERROR_INSTALL_FAILURE);
    TestInstallModule::throws = false;
}

TEST_CASE("UI DLL preserves dialog success, cancellation and creation failure")
{
    TestInstallModule::registrations = 0;
    TestInstallModule::dialogs = 0;
    TestInstallModule::runAction = false;
    wchar_t arguments[] = L"/register";
    for (const INT_PTR result : {INT_PTR{IDOK}, INT_PTR{IDCANCEL}, INT_PTR{-1}})
    {
        TestInstallModule::dialogResult = result == IDOK ? S_OK : result == IDCANCEL ? S_FALSE : E_FAIL;
        CHECK(Main(nullptr, nullptr, arguments, 0) == result);
    }
    CHECK(TestInstallModule::registrations == 0);
    CHECK(TestInstallModule::dialogs == 3);
    TestInstallModule::runAction = true;
    TestInstallModule::succeeds = true;
    CHECK(Main(nullptr, nullptr, arguments, 0) == IDOK);
    TestInstallModule::succeeds = false;
    CHECK(Main(nullptr, nullptr, arguments, 0) == -1);
    CHECK(TestInstallModule::registrations == 2);
    TestInstallModule::runAction = false;
}

TEST_CASE("Settings requires a verified registration and respects cancellation")
{
    namespace t = TestInstallModule;
    t::settings = t::dialogs = t::registrations = 0;
    t::runAction = t::installed = t::throws = false;
    t::succeeds = true;
    t::dialogResult = S_OK;

    SUBCASE("Existing package skips the registration dialog")
    {
        t::installed = true;
        CHECK(Main(nullptr, nullptr, nullptr, 0) == 42);
        CHECK(t::dialogs == 0);
        CHECK(t::settings == 1);
    }
    SUBCASE("Successful registration continues to settings")
    {
        t::runAction = true;
        CHECK(Main(nullptr, nullptr, nullptr, 0) == 42);
        CHECK(t::registrations == 1);
        CHECK(t::settings == 1);
    }
    SUBCASE("Cancel, failure or missing package after confirmation blocks settings")
    {
        for (HRESULT result : {S_FALSE, E_FAIL, S_OK})
        {
            t::dialogResult = result;
            CHECK(Main(nullptr, nullptr, nullptr, 0) == (result == E_FAIL ? 1 : IDCANCEL));
        }
        CHECK(t::dialogs == 3);
        CHECK(t::settings == 0);
    }
    t::runAction = false;
}
