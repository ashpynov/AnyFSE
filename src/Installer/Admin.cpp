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

#include "Admin.hpp"
#include "Tools/Paths.hpp"
#include <shellapi.h>

namespace AnyFSE::Installer::Admin
{
    DWORD RestartElevated(const wchar_t *arguments, HWND owner, bool wait)
    {
        constexpr wchar_t ElevationVerb[] = L"runas";
        SHELLEXECUTEINFO info = {sizeof(info)};
        info.hwnd = owner;
        info.fMask = wait ? SEE_MASK_NOCLOSEPROCESS : 0;
        info.lpVerb = ElevationVerb;
        info.lpFile = Paths::ExeFileName().c_str();
        info.lpParameters = arguments;
        info.nShow = SW_SHOWNORMAL;
        if (!ShellExecuteEx(&info))
            return GetLastError();
        if (!wait)
            return ERROR_SUCCESS;
        if (!info.hProcess)
            return ERROR_INVALID_HANDLE;

        DWORD result = ERROR_SUCCESS;
        if (WaitForSingleObject(info.hProcess, INFINITE) != WAIT_OBJECT_0 || !GetExitCodeProcess(info.hProcess, &result))
            result = GetLastError();
        CloseHandle(info.hProcess);
        return result;
    }

    BOOL IsRunningAsAdministrator()
    {
        BOOL fRet = FALSE;
        HANDLE hToken = NULL;

        if (OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &hToken))
        {
            TOKEN_ELEVATION Elevation;
            DWORD cbSize = sizeof(TOKEN_ELEVATION);

            if (GetTokenInformation(hToken, TokenElevation, &Elevation, sizeof(Elevation), &cbSize))
            {
                fRet = Elevation.TokenIsElevated;
            }
        }

        if (hToken)
        {
            CloseHandle(hToken);
        }

        return fRet;
    }

}
