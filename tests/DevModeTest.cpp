#include "doctest.h"
// Test routing without changing HKLM or launching scheduled tasks.
#include <iostream>
#include "../src/Tools/DevMode.cpp"

namespace Test
{
    DWORD current = 0;
    BOOL administrator = FALSE;
    int adminChecks = 0;
    int writes = 0;
    int tasks = 0;
    bool writeSucceeds = true;
    bool taskSucceeds = true;
    bool systemTask = false;
    int errors = 0;
    DWORD timeout = 0;
    std::wstring command;

    void Reset(DWORD value, BOOL admin)
    {
        current = value;
        administrator = admin;
        adminChecks = writes = tasks = 0;
        writeSucceeds = taskSucceeds = true;
        systemTask = false;
        errors = 0;
        timeout = 0;
        command.clear();
    }
}

namespace AnyFSE::Tools::Registry
{
    DWORD ReadDWORD(const std::wstring &, const std::wstring &, DWORD) { return Test::current; }
    bool WriteDWORD(const std::wstring &, const std::wstring &, DWORD value, DWORD)
    {
        ++Test::writes;
        if (Test::writeSucceeds) Test::current = value;
        return Test::writeSucceeds;
    }
}

namespace AnyFSE::Tools::Admin
{
    BOOL IsRunningAsAdministrator() { ++Test::adminChecks; return Test::administrator; }
}

namespace AnyFSE::Tools::Elevated
{
    bool Call(const std::wstring &name, bool runAsSystem, DWORD timeout)
    {
        ++Test::tasks;
        Test::command = name;
        Test::systemTask = runAsSystem;
        Test::timeout = timeout;
        if (Test::taskSucceeds)
            Test::current = name == App::Constants::SystemDevModeEnable ? 1 : 0;
        return Test::taskSucceeds;
    }
}

namespace AnyFSE::Logging
{
    Logger::Logger(const std::string &name) : m_loggerName(name) {}
    Logger LogManager::GetLogger(const std::string &name) { return Logger(name); }
    void Logger::Error(const std::exception &, const char *, ...) { ++Test::errors; }
}

namespace mode = AnyFSE::ToolsEx::DevMode;
namespace c = AnyFSE::App::Constants;

TEST_CASE("Developer Mode skips unchanged state")
{
    for (bool enable : { false, true })
    {
        Test::Reset(enable ? 1 : 0, FALSE);
        mode::SetDevMode(enable);
        CHECK(Test::adminChecks == 0);
        CHECK(Test::writes == 0);
        CHECK(Test::tasks == 0);
    }
}

TEST_CASE("Developer Mode writes directly with administrator rights")
{
    for (bool enable : { false, true })
    {
        Test::Reset(enable ? 0 : 1, TRUE);
        mode::SetDevMode(enable);
        CHECK(Test::current == (enable ? 1u : 0u));
        CHECK(Test::writes == 1);
        CHECK(Test::tasks == 0);
    }
}

TEST_CASE("Developer Mode delegates to the SYSTEM task without administrator rights")
{
    for (bool enable : { false, true })
    {
        Test::Reset(enable ? 0 : 1, FALSE);
        mode::SetDevMode(enable);
        CHECK(Test::writes == 0);
        CHECK(Test::tasks == 1);
        CHECK(Test::systemTask);
        CHECK(Test::timeout == 10000);
        CHECK(Test::command == (enable ? c::SystemDevModeEnable : c::SystemDevModeDisable));
    }
}

TEST_CASE("Developer Mode reports a direct write failure")
{
    Test::Reset(0, TRUE);
    Test::writeSucceeds = false;
    CHECK_THROWS_AS(mode::SetDevMode(true), std::runtime_error);
}

TEST_CASE("Developer Mode reports a task dispatch failure")
{
    Test::Reset(0, FALSE);
    Test::taskSucceeds = false;
    CHECK_THROWS_AS(mode::SetDevMode(true), std::runtime_error);
}

TEST_CASE("Nested registration scopes keep Developer Mode enabled until the outer operation completes")
{
    Test::Reset(0, FALSE);
    {
        const mode::Scope outer;
        CHECK(Test::current == 1);
        {
            const mode::Scope inner;
            CHECK(Test::tasks == 1);
        }
        CHECK(Test::current == 1);
        CHECK(Test::tasks == 1);
    }
    CHECK(Test::current == 0);
    CHECK(Test::tasks == 2);
    CHECK(Test::writes == 0);
}

TEST_CASE("Registration restores Developer Mode while unwinding after failure")
{
    Test::Reset(0, FALSE);
    CHECK_THROWS_AS(([&]()
    {
        const mode::Scope scope;
        throw std::runtime_error("Registration failed");
    })(), std::runtime_error);
    CHECK(Test::current == 0);
    CHECK(Test::tasks == 2);
}

TEST_CASE("Registration preserves enabled Developer Mode and restores disabled mode with administrator rights")
{
    SUBCASE("Already enabled")
    {
        Test::Reset(1, FALSE);
        { const mode::Scope scope; }
        CHECK(Test::tasks == 0);
        CHECK(Test::writes == 0);
        CHECK(Test::current == 1);
    }
    SUBCASE("Previously disabled with administrator rights")
    {
        Test::Reset(0, TRUE);
        { const mode::Scope scope; }
        CHECK(Test::current == 0);
        CHECK(Test::writes == 2);
        CHECK(Test::tasks == 0);
    }
}

TEST_CASE("Developer Mode cleanup logs a task failure without throwing from its destructor")
{
    Test::Reset(0, FALSE);
    CHECK_NOTHROW(([&]()
    {
        const mode::Scope scope;
        Test::taskSucceeds = false;
    })());
    CHECK(Test::errors == 1);
}
