#include "doctest.h"
#include "Tools/PriIndexer.hpp"
#include <iostream>
#include <stdexcept>
#include <windows.h>

namespace p = AnyFSE::Tools::PriIndexer;
namespace fs = std::filesystem;

TEST_CASE("PRI preserves unrelated filename segments around qualifiers")
{
    const p::PngResource logo = p::Parse(L"Assets/My..Logo_version-2.tHeMe-Dark_more.AltForm-Hi-Res.png");
    CHECK(logo.Name == L"Assets/My..Logo_version-2_more.png");
    CHECK(logo.Theme == L"DARK");
    CHECK(logo.AltForm == L"HI-RES");
    CHECK(p::Parse(L"Logo.targetsizeExtra-20_scale.png").Name == L"Logo.targetsizeExtra-20_scale.png");
    CHECK_THROWS_AS(p::Parse(L"Logo.scale-100_THeMe-.png"), std::invalid_argument);
}

TEST_CASE("PRI qualifiers and generated resources match MakePri")
{
    const fs::path root = fs::path(__FILE__).parent_path().parent_path() / L"build/tests/pri";
    const p::PngResource mixed = p::Parse(L"Assets/Logo.theme-light_targetsize-32_altform-unplated.png");
    REQUIRE_MESSAGE((mixed.Name == L"Assets/Logo.png" && mixed.TargetSize == 32 && !mixed.Scale
        && mixed.Theme == L"LIGHT" && mixed.AltForm == L"UNPLATED"), "Combined qualifier parsing failed");
    const p::PngResource scale = p::Parse(L"Assets/icon_with_underscores.SCALE-200.png");
    REQUIRE_MESSAGE((scale.Name == L"Assets/icon_with_underscores.png" && scale.Scale == 200), "Scale parsing failed");
    for (const wchar_t *invalid : { L"Logo.scale-200_targetsize-32.png", L"Logo.scale-zero.png", L"Logo.targetsize-.png",
        L"Logo.theme-blue.png", L"Logo.altform-.png", L"Logo.scale-100_scale-200.png" })
    {
        bool rejected = false;
        try { p::Parse(invalid); }
        catch (const std::exception &) { rejected = true; }
        REQUIRE_MESSAGE((rejected), "Invalid qualifier was accepted");
    }
    p::IndexAssets(root / L"fixture/resources.pri", L"AnyFSE.PriTest");
    // Existing callers with explicit alternate forms keep their three candidates.
    p::Write(root / L"legacy.pri", L"AnyFSE.LegacyTest", {
        { L"Assets/Logo.png", L"Assets/Logo.png" },
        { L"Assets/Logo.png", L"Assets/Logo.png", p::AlternateForm::Unplated },
        { L"Assets/Logo.png", L"Assets/Logo.png", p::AlternateForm::LightUnplated }
    });
    const fs::path script = fs::path(__FILE__).parent_path().parent_path() / L"scripts/Test.ps1";
    std::wstring command = L"powershell.exe -NoProfile -ExecutionPolicy Bypass -File \"" + script.native() + L"\" -Mode ComparePri";
    STARTUPINFO startup{ sizeof(startup) };
    PROCESS_INFORMATION process{};
    REQUIRE(CreateProcess(nullptr, command.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &startup, &process));
    CloseHandle(process.hThread);
    const DWORD waited = WaitForSingleObject(process.hProcess, 30000);
    DWORD exitCode = 1;
    const BOOL obtainedExitCode = GetExitCodeProcess(process.hProcess, &exitCode);
    CloseHandle(process.hProcess);
    REQUIRE(waited == WAIT_OBJECT_0);
    REQUIRE(obtainedExitCode);
    REQUIRE_MESSAGE((exitCode == 0), "Generated PRI differs from the native MakePri reference; run scripts/Test.ps1 -Mode ComparePri for details");
}
