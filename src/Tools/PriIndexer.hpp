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
        int TargetSize = 0;
        int Scale = 0;
        std::wstring Theme;
        // Parsed altform value; Form remains supported for callers supplying explicit forms.
        std::wstring AltForm;
    };

    // Parse filename qualifiers into a logical resource name and candidate metadata.
    PngResource Parse(const std::filesystem::path &relativePath);
    // Index all PNGs under output.parent_path()/Assets, preserving filename qualifiers.
    void IndexAssets(const std::filesystem::path &output, const std::wstring &packageName);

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
