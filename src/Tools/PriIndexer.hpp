#pragma once

#include <filesystem>
#include <string>
#include <vector>

namespace AnyFSE::Tools::PriIndexer
{
    enum class AlternateForm { Default, Unplated, LightUnplated };

    struct PngResource
    {
        // Logical path, without "Files/" or filename qualifiers, e.g. Assets/Square44x44Logo.png.
        std::wstring Name;
        // Package-relative PNG filename. PNG bytes are not embedded or decoded.
        std::wstring Path;
        AlternateForm Form = AlternateForm::Default;
    };

    // packageName is Identity/@Name. The caller supplies valid inputs for Windows with UTF-16 wchar_t.
    // Write saves the PRI index. PNG files stay separate, relative to the package root.
    // Usage (one PNG for all three forms):
    // namespace p = AnyFSE::Tools::PriIndexer;
    // p::Write(packageRoot / L"resources.pri", packageName, {
    //     { L"Assets/Logo.png", L"Assets/Logo.png" },
    //     { L"Assets/Logo.png", L"Assets/Logo.png", p::AlternateForm::Unplated },
    //     { L"Assets/Logo.png", L"Assets/Logo.png", p::AlternateForm::LightUnplated }
    // });
    void Write(const std::filesystem::path &output, const std::wstring &packageName, const std::vector<PngResource> &resources);
}
