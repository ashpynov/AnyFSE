#include "Task.hpp"
#include "App/Constants.hpp"
#include "Ally/Services.hpp"
#include "Tools/Registry.hpp"
#include "Tools/nlohmann/json.hpp"
#include <algorithm>
#include <filesystem>
#include <fstream>

namespace AnyFSE::App::Task
{
    namespace c = App::Constants;

    namespace
    {
        constexpr wchar_t ProfileListRegKey[] = L"HKLM\\SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\ProfileList";
        constexpr wchar_t ProfileImagePathRegValue[] = L"ProfileImagePath";
        constexpr wchar_t ProfilePackagesPath[] = L"AppData\\Local\\Packages";

        bool HasInjectorConfig(const std::filesystem::path &packages)
        {
            const std::wstring prefix(c::PackageNamePrefix);
            const std::wstring suffix = std::wstring(L"_") + c::PackagePublisherId;
            const std::wstring pattern = prefix + std::wstring(16, L'?') + suffix;
            WIN32_FIND_DATA data{};
            HANDLE search = FindFirstFile((packages / pattern).c_str(), &data);
            if (search == INVALID_HANDLE_VALUE) return false;
            bool enabled = false;
            do
            {
                const std::wstring name(data.cFileName);
                if (!(data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || name.size() != prefix.size() + 16 + suffix.size()
                    || name.compare(0, prefix.size(), prefix) != 0 || name.compare(prefix.size() + 16, suffix.size(), suffix) != 0)
                    continue;
                const std::wstring hash = name.substr(prefix.size(), 16);
                if (!std::all_of(hash.begin(), hash.end(), [](wchar_t ch)
                    { return (ch >= L'0' && ch <= L'9') || (ch >= L'a' && ch <= L'f') || (ch >= L'A' && ch <= L'F'); })) continue;
                try
                {
                    std::ifstream file(packages / name / c::AppLocalStateDirectory / c::AnyFseConfigFile, std::ios::binary);
                    if (!file) continue;
                    const nlohmann::json config = nlohmann::json::parse(file, nullptr, false);
                    const nlohmann::json::json_pointer option("/AllyHid/Enable");
                    enabled = !config.is_discarded() && config.contains(option)
                        && config.at(option).is_boolean() && config.at(option).get<bool>();
                }
                catch (...) {} // Unreadable or invalid configurations do not request the injector.
            } while (!enabled && FindNextFile(search, &data));
            FindClose(search);
            return enabled;
        }

        bool HasInjectorDemand()
        {
            for (const std::wstring &sid : Registry::SubKeys(ProfileListRegKey))
            {
                const std::wstring profile = Registry::ReadString(std::wstring(ProfileListRegKey) + L"\\" + sid, ProfileImagePathRegValue);
                if (profile.empty()) continue;
                const DWORD size = ExpandEnvironmentStrings(profile.c_str(), nullptr, 0);
                if (!size) continue;
                std::vector<wchar_t> expanded(size);
                const DWORD written = ExpandEnvironmentStrings(profile.c_str(), expanded.data(), size);
                if (!written || written > size) continue;
                if (HasInjectorConfig(std::filesystem::path(expanded.data()) / ProfilePackagesPath)) return true;
            }
            return false;
        }

        bool SetInjectorEnabled(bool enabled)
        {
            DWORD asusState = 0;
            DWORD injectorState = 0;
            if (!Ally::Services::QueryState(c::AsusOptimizationService, asusState))
                return Ally::Services::RemoveInjector();
            const bool installed = Ally::Services::QueryState(c::InjectorServiceName, injectorState);
            if (!installed && GetLastError() != ERROR_SERVICE_DOES_NOT_EXIST)
                return false;
            if (!enabled)
            {
                if (!installed) return true;
                enabled = HasInjectorDemand();
            }
            if (!enabled) return Ally::Services::RemoveInjector();
            const bool running = asusState == SERVICE_RUNNING;
            if (!installed) return Ally::Services::CreateInjector(running);
            if (running && injectorState != SERVICE_RUNNING) return Ally::Services::CreateInjector();
            if (!running && injectorState != SERVICE_STOPPED) return Ally::Services::StopInjector();
            return true;
        }
    }

    HRESULT EnableInjector() { return SetInjectorEnabled(true) ? S_OK : HRESULT_FROM_WIN32(GetLastError()); }
    HRESULT DisableInjector() { return SetInjectorEnabled(false) ? S_OK : HRESULT_FROM_WIN32(GetLastError()); }

}
