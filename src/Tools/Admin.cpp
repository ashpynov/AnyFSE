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
#include <memory>
#include <vector>

namespace AnyFSE::Tools::Admin
{
    static bool CheckAdminGroupUser()
    {
        HANDLE tokenHandle = nullptr;
        if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &tokenHandle))
            return false;
        const std::unique_ptr<void, decltype(&CloseHandle)> token(tokenHandle, CloseHandle);

        DWORD size = 0;
        if (GetTokenInformation(token.get(), TokenGroups, nullptr, 0, &size)
            || GetLastError() != ERROR_INSUFFICIENT_BUFFER)
            return false;
        std::vector<BYTE> buffer(size);
        if (!GetTokenInformation(token.get(), TokenGroups, buffer.data(), size, &size))
            return false;

        const TOKEN_GROUPS *groups = reinterpret_cast<const TOKEN_GROUPS *>(buffer.data());
        for (DWORD index = 0; index < groups->GroupCount; ++index)
        {
            // A filtered UAC token retains the Administrators SID with SE_GROUP_USE_FOR_DENY_ONLY.
            if (IsWellKnownSid(groups->Groups[index].Sid, WinBuiltinAdministratorsSid))
                return true;
        }
        return false;
    }

    bool IsAdminGroupUser()
    {
        static const bool isAdminGroupUser = CheckAdminGroupUser();
        return isAdminGroupUser;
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
