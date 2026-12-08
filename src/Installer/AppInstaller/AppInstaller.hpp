#pragma once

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

#include <filesystem>
#include <string_view>
#include "Installer/Wizzard.hpp"

namespace AnyFSE::Installer
{
#ifndef VER_VERSION_STR
#define VER_VERSION_STR "1.2.3"
#endif

#ifndef VER_DISPLAY_VERSION_STR
#define VER_DISPLAY_VERSION_STR "0.0.0.0"
#endif

#ifndef VER_COMPANY_NAME
#define VER_COMPANY_NAME "Artem Shpynov"
#endif

#ifndef VER_PRODUCT_NAME
#define VER_PRODUCT_NAME "AnyFSE"
#endif

#define IDR_EMBEDDED_ZIP 3

#ifndef APP_VERSION
#define APP_VERSION VER_VERSION_STR
#endif

    enum class InstallMode { Install, Update, RegisterOnly };

    bool HasMatchingInstallation(bool installed, std::wstring_view installedVersion, std::wstring_view installerVersion);
    InstallMode SelectInstallMode(bool hasRegistration, bool installed, bool autoUpdate, std::wstring_view installedVersion);
    std::wstring GetInstalledVersion();

    class AppInstaller
    {
    public:
        int Main(const wchar_t* arguments);

    private:
        bool OnInstall(const std::filesystem::path& path, bool installForAllUsers, const Wizzard::StatusCallback& setStatus);
        bool RestartElevated(const wchar_t* arguments);
        bool DeleteOldVersion();

#ifdef OFFLINE_INSTALLER
        void ExtractEmbeddedZip(const std::wstring &path);
#else
        void DownloadFiles(const std::wstring &path);
#endif

        bool CopyFiles(const std::wstring &sourcePath, const std::wstring &destPath);
        bool IsInjectorServiceInstalled();
        bool EnableInjectorService();
        bool EnsureGamingHandheldMode();
        bool IsNeedEnableAsusOptimization();
        bool EnableAsusOptimization();
    };
}
