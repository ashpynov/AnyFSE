// MIT License
//
// Copyright (c) 2025 Artem Shpynov
//
// Permission is hereby granted, free of charge, to any person obtaining a copy
// of this software and associated documentation files (the "Software"), to deal
// in the Software without restriction, including without limitation the rights
// to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
// copies of the Software, and to permit persons to whom the Software is
// furnished to do so, subject to the following conditions:
//
// The above copyright notice and this permission notice shall be included in all
// copies or substantial portions of the Software.
//
// THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
// IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
// FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
// AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
// LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
// OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
// SOFTWARE.
//

#include <windows.h>
#include <shellapi.h>
#include <filesystem>
#include <string>

#include "AppInstaller.hpp"
#include "Installer/Constants.hpp"
#include "App/Constants.hpp"
#include "Logging/LogManager.hpp"
#include "Tools/Packages.hpp"
#include "Tools/Paths.hpp"
#include "Tools/Registry.hpp"
#include "Tools/Com.hpp"

namespace AnyFSE::Installer
{
    namespace fs = std::filesystem;
    namespace c = App::Constants;

    namespace
    {
        Logger log = LogManager::GetLogger("Installer");

        fs::path LegacyPackagePath()
        {
            constexpr wchar_t legacyPackageFamilyName[] = L"ArtemShpynov.AnyFSE_by4wjhxmygwn4";
            return Paths::AppPath().parent_path() / legacyPackageFamilyName;
        }

        bool MigrateConfig()
        {
            const fs::path &configPath = Paths::ConfigPath();
            const fs::path source = LegacyPackagePath() / c::AppLocalStateDirectory / c::AnyFseConfigFile;
            const fs::path destination = configPath / c::AnyFseConfigFile;
            if (fs::exists(destination) || !fs::is_regular_file(source))
                return false;

            log.Info("Migrating configuration from %ls to %ls", source.c_str(), destination.c_str());
            fs::create_directories(configPath);
            return fs::copy_file(source, destination, fs::copy_options::skip_existing);
        }

        void Delete_0_90_27_Directory()
        {
            fs::path packagesRoot = Paths::AppPath().parent_path();
            for (const fs::directory_entry &entry : fs::directory_iterator(packagesRoot))
            {
                if (!entry.is_directory())
                    continue;

                // old name is fixed except middle
                // ArtemShpynov.AnyFSE.?????????????-??_by4wjhxmygwn4
                const std::wstring name = entry.path().filename().native();
                if (name.length() != 50
                    || name[33] != L'-'
                    || name.compare(0, 20, L"ArtemShpynov.AnyFSE.") != 0
                    || name.compare(36, 14, L"_by4wjhxmygwn4") != 0
                )
                    continue;

                fs::remove_all(entry);
                return;
            }
        }
    }

    bool AppInstaller::DeleteOldVersion()
    {
        const std::wstring oldVersion = Registry::ReadString(Constants::UninstallAnyFseRegKey, L"DisplayVersion");

        const fs::path legacyPath = LegacyPackagePath();
        if (fs::exists(legacyPath))
        {
            MigrateConfig();

            const std::wstring legacyPackageName = legacyPath.filename().wstring();
            log.Info("Removing the legacy package: %ls", legacyPackageName.c_str());
            Packages::RemovePackage(legacyPackageName, false);
            fs::remove_all(legacyPath);
        }

        const std::wstring oldPath = Registry::ReadString(Constants::UninstallAnyFseRegKey, L"InstallLocation");
        if (oldPath.empty())
            return true;

        const std::wstring uninstaller = Registry::ReadString(Constants::UninstallAnyFseRegKey, L"UninstallString");

        std::error_code error;
        if (uninstaller.empty() || !fs::exists(uninstaller, error))
            return true;

        log.Info("Running uninstaller for %ls", oldPath.c_str());
        {
            Com::Scope com;
            SHELLEXECUTEINFO sei = { sizeof(sei) };

            sei.lpFile = uninstaller.c_str();
            sei.lpParameters = L"/s /u /v1";
            sei.nShow = SW_HIDE;
            sei.fMask = SEE_MASK_NOCLOSEPROCESS | SEE_MASK_NOASYNC;

            if (ShellExecuteEx(&sei) && sei.hProcess)
            {
                WaitForSingleObject(sei.hProcess, INFINITE);
                CloseHandle(sei.hProcess);
            }
        }

        if (oldVersion == L"0.90.27")
        {
            Delete_0_90_27_Directory();
        }

        return true;
    }
}
