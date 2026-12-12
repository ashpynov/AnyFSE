#include "doctest.h"
// Test Developer Mode lifetime without changing HKLM or launching scheduled tasks.
#include <stdexcept>
#include <vector>
#include "Tools/DevModeScope.hpp"

namespace Test
{
    bool enabled = false;
    bool taskSucceeds = true;
    int tasks = 0;
    std::vector<bool> requests;

    void Reset(bool value)
    {
        enabled = value;
        taskSucceeds = true;
        tasks = 0;
        requests.clear();
    }
}

namespace AnyFSE::Tools::Elevated
{
    bool SetDevMode(bool enable)
    {
        Test::requests.push_back(enable);
        if (Test::enabled == enable)
            return false;
        ++Test::tasks;
        if (Test::taskSucceeds)
            Test::enabled = enable;
        return Test::taskSucceeds;
    }
}

TEST_CASE("Developer Mode restores the previous state on destruction")
{
    for (bool enabled : { false, true })
    {
        Test::Reset(enabled);
        {
            const AnyFSE::Tools::DevModeScope mode;
            CHECK(Test::enabled);
            CHECK(Test::requests == std::vector<bool>{true});
        }
        CHECK(Test::enabled == enabled);
        const std::vector<bool> expected = {true, enabled};
        CHECK(Test::requests == expected);
        CHECK(Test::tasks == (enabled ? 0 : 2));
    }
}

TEST_CASE("Nested Developer Mode objects preserve the outer object's state")
{
    Test::Reset(false);
    {
        const AnyFSE::Tools::DevModeScope outer;
        {
            const AnyFSE::Tools::DevModeScope inner;
            CHECK(Test::enabled);
            CHECK(Test::tasks == 1);
        }
        CHECK(Test::enabled);
        CHECK(Test::tasks == 1);
    }
    CHECK_FALSE(Test::enabled);
    CHECK(Test::tasks == 2);
}

TEST_CASE("Developer Mode restores its state while unwinding after failure")
{
    Test::Reset(false);
    CHECK_THROWS_AS(([&]()
    {
        const AnyFSE::Tools::DevModeScope mode;
        throw std::runtime_error("Registration failed");
    })(), std::runtime_error);
    CHECK_FALSE(Test::enabled);
    CHECK(Test::tasks == 2);
}

TEST_CASE("Developer Mode ignores false results from the elevated call")
{
    Test::Reset(false);
    bool failOnEnable = false;
    SUBCASE("Enabling fails") { failOnEnable = true; }
    SUBCASE("Restoring fails") {}
    Test::taskSucceeds = !failOnEnable;
    CHECK_NOTHROW(([&]()
    {
        const AnyFSE::Tools::DevModeScope mode;
        CHECK(Test::enabled == !failOnEnable);
        Test::taskSucceeds = false;
    })());
    CHECK(Test::enabled == !failOnEnable);
    CHECK(Test::tasks == 2);
    const std::vector<bool> expected = {true, failOnEnable};
    CHECK(Test::requests == expected);
}
