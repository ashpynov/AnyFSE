#include "Options.hpp"

#include <cwctype>
#include <map>
#include <utility>

namespace AnyFSE::Options
{
    static constexpr wchar_t ParameterDelimiters[] = L"/?&";
    static constexpr wchar_t SilentParameter[] = L"silent";
    static constexpr wchar_t SilentShortParameter[] = L"s";
    static constexpr wchar_t AutoUpdateParameter[] = L"autoupdate";
    static constexpr wchar_t UpdateParameter[] = L"u";
    static constexpr wchar_t Version1Parameter[] = L"v1";
    static constexpr wchar_t FseParameter[] = L"FSE";
    static constexpr wchar_t FseNowParameter[] = L"FSENow";
    static constexpr wchar_t FseRebootParameter[] = L"FSEReboot";
    static constexpr wchar_t SettingsParameter[] = L"Settings";
    static constexpr wchar_t RegisterParameter[] = L"register";
    static constexpr wchar_t LauncherParameter[] = L"launcher";
    static constexpr wchar_t AdminAppsParameter[] = L"adminapps";
    static constexpr wchar_t BackgroundParameter[] = L"Background";
    static constexpr wchar_t EventParameter[] = L"event";
    static constexpr wchar_t TaskParameter[] = L"task";

    static std::map<std::wstring, std::wstring> s_parameters;
    static bool s_empty = true;

    static std::wstring_view TrimParameter(std::wstring_view text)
    {
        while (!text.empty() && std::iswspace(text.front())) text.remove_prefix(1);
        while (!text.empty() && std::iswspace(text.back())) text.remove_suffix(1);
        return text;
    }

    static std::wstring NormalizeParameterName(std::wstring_view name)
    {
        std::wstring result(TrimParameter(name));
        for (wchar_t &character : result) character = (wchar_t)std::towlower(character);
        return result;
    }

    void Parse(std::wstring_view commandLine)
    {
        s_parameters.clear();
        s_empty = commandLine.empty();
        size_t delimiter = commandLine.find_first_of(ParameterDelimiters);
        while (delimiter != std::wstring_view::npos)
        {
            const size_t start = delimiter + 1;
            const size_t next = commandLine.find_first_of(ParameterDelimiters, start);
            const std::wstring_view parameter = commandLine.substr(start, next == std::wstring_view::npos ? next : next - start);
            const size_t equals = parameter.find(L'=');
            std::wstring name = NormalizeParameterName(parameter.substr(0, equals));
            const std::wstring_view value = equals == std::wstring_view::npos ? std::wstring_view() : TrimParameter(parameter.substr(equals + 1));

            if (!name.empty()) s_parameters.insert_or_assign(std::move(name), std::wstring(value));
            delimiter = next;
        }
    }

    bool HasParam(const std::wstring &name)
    {
        return s_parameters.find(NormalizeParameterName(name)) != s_parameters.end();
    }

    std::wstring GetParam(const std::wstring &name)
    {
        const std::map<std::wstring, std::wstring>::const_iterator parameter = s_parameters.find(NormalizeParameterName(name));
        return parameter == s_parameters.end() ? std::wstring() : parameter->second;
    }

    bool Empty() { return s_empty; }
    bool Silent() { return HasParam(SilentParameter) || HasParam(SilentShortParameter); }
    bool Update() { return HasParam(AutoUpdateParameter) || HasParam(UpdateParameter); }
    bool Version1() { return HasParam(Version1Parameter); }
    bool FSE() { return HasParam(FseParameter); }
    bool FSENow() { return HasParam(FseNowParameter); }
    bool FSEReboot() { return HasParam(FseRebootParameter); }
    bool Settings() { return HasParam(SettingsParameter); }
    bool Register() { return HasParam(RegisterParameter); }
    bool Launcher() { return HasParam(LauncherParameter); }
    bool AdminApps() { return HasParam(AdminAppsParameter); }
    bool Background() { return HasParam(BackgroundParameter); }
    std::wstring Event() { return GetParam(EventParameter); }
    std::wstring Task() { return GetParam(TaskParameter); }
}
