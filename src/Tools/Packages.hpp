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

#include <string>
#include <filesystem>
#include <vector>
#include <windows.h>
#include <appmodel.h>

namespace AnyFSE::Tools::Packages
{
    inline bool HasPackageIdentity()
    {
        static const bool hasIdentity = []
        {
            UINT32 length = 0;
            return GetCurrentPackageFullName(&length, nullptr) == ERROR_INSUFFICIENT_BUFFER;
        }();
        return hasIdentity;
    }

    std::wstring GetPackageFamilyName(const std::wstring &appUserModelID);
    std::wstring GetAppxInstallLocation(const std::wstring &appUserModelID);
    std::wstring GetAppDisplayName(const std::wstring &appUserModelID);
    std::vector<uint8_t> GetAppDisplayLogoRawBytes(const std::wstring &appUserModelID, int size);
    std::vector<DWORD> GetAppProcessIds(const std::wstring &appUserModelID);
    std::vector<std::wstring> GetNativeLaunchers();
    size_t CountInstalledUsers(const std::wstring &prefix, const std::wstring &excludedPrefix, const std::wstring &publisherId);
    bool IsPackageInstalled(const std::wstring &packageFamilyName, bool allUsers = false);
    std::string GetPackageVersion(const std::wstring &packageFamilyName);
    void CreateLink(const std::filesystem::path &sourceDirectory, const std::filesystem::path &fileName,
        const std::filesystem::path &destinationDirectory);
    void WriteManifest(const std::filesystem::path &templatePath, const std::filesystem::path &manifestPath,
        const std::wstring &packageName, const std::wstring &launcherName = L"");
    bool InstallPackage(const std::wstring &packageFilePath, const std::wstring &externalInstallPath = L"");
    // Removes registrations for the current user by PackageFamilyName.
    bool RemovePackage(const std::wstring &packageFamilyName, bool preserveData = false);
    // Removes every version of the exact family for all users. Requires administrator rights.
    void RemovePackageForAllUsers(const std::wstring &packageFamilyName);
    // Removes matching registrations for all users. Requires administrator rights.
    void RemovePackagesByNamePrefix(const std::wstring &packageNamePrefix, const std::wstring &publisherId);
};

namespace Packages = AnyFSE::Tools::Packages;
