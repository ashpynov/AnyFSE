#include "doctest.h"
#include <stdexcept>
#include <string>
#include "Installer/AppRegister/AppRegister.hpp"
#include "Configuration/Config.hpp"
#include "Logging/LogManager.hpp"
#include "Tools/Localization.hpp"

int WINAPI Main(HINSTANCE, HINSTANCE, LPWSTR, int);

namespace TestInstallModule
{
    static int registrations = 0;
    static int dialogs = 0;
    static int configLoads = 0;
    static bool succeeds = true;
    static bool throws = false;
    static INT_PTR dialogResult = IDOK;
}

namespace AnyFSE::Configuration
{
    std::wstring Config::Locale;
    void Config::Load() { ++TestInstallModule::configLoads; }
}

namespace AnyFSE::Tools::Localization
{
    bool InitializeFromLocales(const std::wstring &) { return true; }
}

namespace AnyFSE::Installer
{
    bool Register(bool startBackground)
    {
        CHECK_FALSE(startBackground);
        ++TestInstallModule::registrations;
        if (TestInstallModule::throws) throw std::runtime_error("Expected registration failure");
        SetLastError(ERROR_ACCESS_DENIED);
        return TestInstallModule::succeeds;
    }

    INT_PTR ShowRegisterDialog(HWND)
    {
        ++TestInstallModule::dialogs;
        return TestInstallModule::dialogResult;
    }
}

namespace AnyFSE::Logging
{
    Logger::Logger(const std::string &name) : m_loggerName(name) {}
    Logger LogManager::GetLogger(const std::string &name) { return Logger(name); }
    void Logger::Error(const std::exception &, const char *, ...) {}
    void Logger::Error(const char *, ...) {}
}

TEST_CASE("Install DLL runs silent registration without opening a dialog")
{
    TestInstallModule::registrations = 0;
    TestInstallModule::dialogs = 0;
    TestInstallModule::configLoads = 0;
    TestInstallModule::succeeds = true;
    TestInstallModule::throws = false;
    for (const wchar_t *input : {L"/silent", L"/s", L"/register /silent"})
    {
        std::wstring arguments = input;
        CHECK(Main(nullptr, nullptr, arguments.data(), 0) == ERROR_SUCCESS);
    }
    CHECK(TestInstallModule::registrations == 3);
    CHECK(TestInstallModule::dialogs == 0);
    CHECK(TestInstallModule::configLoads == 0);
}

TEST_CASE("Install DLL preserves registration errors and catches exceptions")
{
    std::wstring arguments = L"/silent";
    TestInstallModule::succeeds = false;
    TestInstallModule::throws = false;
    CHECK(Main(nullptr, nullptr, arguments.data(), 0) == ERROR_ACCESS_DENIED);
    TestInstallModule::throws = true;
    CHECK(Main(nullptr, nullptr, arguments.data(), 0) == ERROR_INSTALL_FAILURE);
    TestInstallModule::throws = false;
}

TEST_CASE("Install DLL preserves dialog success, cancellation and creation failure")
{
    TestInstallModule::registrations = 0;
    TestInstallModule::dialogs = 0;
    TestInstallModule::configLoads = 0;
    for (const INT_PTR result : {INT_PTR{IDOK}, INT_PTR{IDCANCEL}, INT_PTR{-1}})
    {
        TestInstallModule::dialogResult = result;
        CHECK(Main(nullptr, nullptr, nullptr, 0) == result);
    }
    CHECK(TestInstallModule::registrations == 0);
    CHECK(TestInstallModule::dialogs == 3);
    CHECK(TestInstallModule::configLoads == 3);
}
