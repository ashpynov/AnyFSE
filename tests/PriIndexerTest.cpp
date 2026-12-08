#include "Tools/PriIndexer.hpp"
#include <iostream>
#include <stdexcept>

namespace p = AnyFSE::Tools::PriIndexer;
namespace fs = std::filesystem;

static void Require(bool condition, const char *message)
{
    if (!condition) throw std::runtime_error(message);
}

int wmain(int argc, wchar_t **argv)
{
    try
    {
        Require(argc == 2, "Expected the test output directory");
        const fs::path root(argv[1]);
        const p::PngResource mixed = p::Parse(L"Assets/Logo.theme-light_targetsize-32_altform-unplated.png");
        Require(mixed.Name == L"Assets/Logo.png" && mixed.TargetSize == 32 && !mixed.Scale
            && mixed.Theme == L"LIGHT" && mixed.AltForm == L"UNPLATED", "Combined qualifier parsing failed");
        const p::PngResource scale = p::Parse(L"Assets/icon_with_underscores.SCALE-200.png");
        Require(scale.Name == L"Assets/icon_with_underscores.png" && scale.Scale == 200, "Scale parsing failed");
        for (const wchar_t *invalid : { L"Logo.scale-200_targetsize-32.png", L"Logo.scale-zero.png", L"Logo.targetsize-.png",
            L"Logo.theme-blue.png", L"Logo.altform-.png", L"Logo.scale-100_scale-200.png" })
        {
            bool rejected = false;
            try { p::Parse(invalid); }
            catch (const std::exception &) { rejected = true; }
            Require(rejected, "Invalid qualifier was accepted");
        }
        p::WriteAssets(root / L"fixture/resources.pri", L"AnyFSE.PriTest");
        // Existing callers with explicit alternate forms keep their three candidates.
        p::Write(root / L"legacy.pri", L"AnyFSE.LegacyTest", {
            { L"Assets/Logo.png", L"Assets/Logo.png" },
            { L"Assets/Logo.png", L"Assets/Logo.png", p::AlternateForm::Unplated },
            { L"Assets/Logo.png", L"Assets/Logo.png", p::AlternateForm::LightUnplated }
        });
        std::cout << "PNG qualifier parsing checks passed\n";
        return 0;
    }
    catch (const std::exception &error)
    {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
