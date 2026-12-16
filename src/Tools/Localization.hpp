#pragma once

#include <cstdarg>
#include <string>
#include <vector>
#include <map>

namespace AnyFSE::Tools::Localization
{
    struct LocaleInfo
    {
        std::wstring code;
        std::wstring language;
    };

    bool InitializeWizzard(const std::wstring &code = L"");
    std::vector<LocaleInfo> EnumerateWizzardLocales();
    bool Initialize(const std::wstring &code = L"");
    std::wstring GetCurrentLocale();
    std::vector<LocaleInfo> EnumerateLocales();
    std::wstring Translate(const std::wstring &key);
    std::wstring TranslateF(const wchar_t *key, ...);
    std::wstring VTranslateF(const wchar_t *key, va_list args);
}

namespace Localization = AnyFSE::Tools::Localization;

using AnyFSE::Tools::Localization::Translate;
using AnyFSE::Tools::Localization::TranslateF;
