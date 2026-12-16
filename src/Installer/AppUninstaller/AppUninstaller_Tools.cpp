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
#include <filesystem>
#include <list>
#include "App/Constants.hpp"
#include "AppUninstaller.hpp"
#include "Logging/LogManager.hpp"
#include "Tools/Unicode.hpp"
#include "Tools/Paths.hpp"

namespace AnyFSE::Installer
{
    static Logger log = LogManager::GetLogger("Uninstaller");

    namespace fs = std::filesystem;

    bool AppUninstaller::CanDeleteFile(const std::wstring& name)
    {
        HANDLE file = CreateFile(
            name.c_str(),
            DELETE,
            FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
            nullptr,
            OPEN_EXISTING,
            FILE_ATTRIBUTE_NORMAL,
            nullptr);

        if (file == INVALID_HANDLE_VALUE)
        {
            const DWORD error = GetLastError();
            return error == ERROR_FILE_NOT_FOUND || error == ERROR_PATH_NOT_FOUND;
        }

        CloseHandle(file);
        return true;
    }

    bool AppUninstaller::DeleteFileWithRetry(const std::wstring& name, DWORD timeoutMs)
    {
        const DWORD startTick = GetTickCount();

        while (!CanDeleteFile(name) &&
               GetTickCount() - startTick < timeoutMs)
        {
            Sleep(100);
        }

        return DeleteFile(name.c_str()) || GetLastError() == ERROR_FILE_NOT_FOUND;
    }

    bool AppUninstaller::DeleteFiles(const std::wstring& dir)
    {
        std::wstring moduleName = Unicode::to_lower(Paths::ExeFileName());
        fs::path path(dir);

        std::list<std::wstring> to_delete;
        if (fs::is_directory(path))
        {
            for (const auto & entry : fs::directory_iterator(path))
            {
                std::wstring p = entry.path();
                if (p == L"." || p == L".." || Unicode::to_lower(p) == moduleName)
                {
                    continue;
                }
                if (!_wcsicmp(entry.path().filename().c_str(), App::Constants::AnyFseUiDll) && GetModuleHandle(App::Constants::AnyFseUiDll))
                {
                    m_uiPending = true;
                    continue;
                }
                to_delete.push_back(entry.path());
            }
        }
        for (auto& p : to_delete)
        {
            if (fs::is_directory(p))
            {
                fs::remove_all(p);
            }
            else if (!DeleteFileWithRetry(p, 10000))
            {
                return false;
            }
        }
        return true;
    }

    bool AppUninstaller::FinishCleanup()
    {
        return !m_uiPending || DeleteFileWithRetry((Paths::InstallPath() / App::Constants::AnyFseUiDll).native(), 10000);
    }

    bool AppUninstaller::AutoDeleteSelf(const std::wstring& path, bool deleteFolder)
    {
        bool scheduled = true;

        // Windows cannot remove a running executable. Ask Session Manager to
        // delete it during the next boot instead of dropping and hiding a
        // command script in the user's temporary directory.
        if (!MoveFileEx(Paths::ExeFileName().c_str(), nullptr, MOVEFILE_DELAY_UNTIL_REBOOT))
        {
            log.Error(log.APIError(), "Unable to schedule the uninstaller for deletion");
            scheduled = false;
        }

        // Delayed operations are processed in registration order, so schedule
        // the now-empty directory after its remaining executable.
        if (deleteFolder &&
            !MoveFileEx(path.c_str(), nullptr, MOVEFILE_DELAY_UNTIL_REBOOT))
        {
            log.Error(log.APIError(), "Unable to schedule the installation directory for deletion");
            scheduled = false;
        }

        return scheduled;
    }

}
