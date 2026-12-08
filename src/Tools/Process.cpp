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
#include <shlobj.h>
#include <tlhelp32.h>
#include <psapi.h>
#include <string>
#include <vector>
#include <algorithm>
#include <set>
#include <sstream>
#include <filesystem>
#include <memory>
#include <cwchar>

#include "Logging/LogManager.hpp"
#include "Tools/Unicode.hpp"
#include "Tools/Com.hpp"
#include "Process.hpp"

#pragma comment(lib, "psapi.lib")
#pragma comment(lib, "advapi32.lib")
#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "version.lib")

namespace AnyFSE::Tools::Process
{
    static Logger log = LogManager::GetLogger("Process");

    namespace
    {
        constexpr wchar_t VersionTranslationQuery[] = L"\\VarFileInfo\\Translation";
        constexpr wchar_t FileVersionQuery[] = L"\\StringFileInfo\\%04x%04x\\FileVersion";
        constexpr wchar_t FixedVersionQuery[] = L"\\";
    }

    std::wstring GetFileVersion(const std::wstring &path)
    {
        const DWORD length = GetFileVersionInfoSize(path.c_str(), nullptr);
        if (!length) return {};
        std::vector<BYTE> data(length);
        if (!GetFileVersionInfo(path.c_str(), 0, length, data.data())) return {};

        struct Translation { WORD language; WORD codePage; };
        Translation *translations = nullptr;
        UINT size = 0;
        if (VerQueryValue(data.data(), VersionTranslationQuery, (void **)&translations, &size) && translations)
        {
            for (UINT index = 0; index < size / sizeof(Translation); ++index)
            {
                wchar_t query[64]{};
                wchar_t *version = nullptr;
                UINT characters = 0;
                swprintf_s(query, FileVersionQuery, translations[index].language, translations[index].codePage);
                if (VerQueryValue(data.data(), query, (void **)&version, &characters) && version && characters > 1)
                    return std::wstring(version, characters - 1);
            }
        }

        VS_FIXEDFILEINFO *version = nullptr;
        if (!VerQueryValue(data.data(), FixedVersionQuery, (void **)&version, &size)
            || !version || size < sizeof(VS_FIXEDFILEINFO) || version->dwSignature != VS_FFI_SIGNATURE) return {};
        return std::to_wstring(HIWORD(version->dwFileVersionMS)) + L"." + std::to_wstring(LOWORD(version->dwFileVersionMS))
            + L"." + std::to_wstring(HIWORD(version->dwFileVersionLS));
    }

    DWORD FindFirstByExe(const std::wstring &processPath)
    {
        std::filesystem::path path(processPath);

        return _wcsicmp(L".exe", path.extension().c_str())
            ? 0 : FindFirstByName(path.filename());
    }

    HWND FindAppWindow(HANDLE hProcess)
    {
        return GetWindow(std::set<DWORD>{GetProcessId(hProcess)}, WS_EX_APPWINDOW);
    }

    DWORD FindFirstByName(const std::wstring &processName)
    {
        HANDLE hSnapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
        if (hSnapshot == INVALID_HANDLE_VALUE)
        {
            return 0;
        }

        PROCESSENTRY32W pe32;
        pe32.dwSize = sizeof(PROCESSENTRY32W);

        if (!Process32FirstW(hSnapshot, &pe32))
        {
            CloseHandle(hSnapshot);
            return 0;
        }

        DWORD processId = 0;
        std::wstring targetName = processName;

        // Convert to lowercase for case-insensitive comparison
        std::transform(targetName.begin(), targetName.end(), targetName.begin(), ::towlower);

        std::set<std::wstring> targetNames;
        std::wstringstream ss(targetName);
        std::wstring token;

        while (std::getline(ss, token, L';'))
        {
            if (!token.empty())
            {
                targetNames.insert(token);
            }
        }

        do
        {
            std::wstring currentName = pe32.szExeFile;
            std::transform(currentName.begin(), currentName.end(), currentName.begin(), ::towlower);

            if (targetNames.find(currentName) != targetNames.end())
            {
                processId = pe32.th32ProcessID;
                break;
            }
        } while (Process32NextW(hSnapshot, &pe32));

        CloseHandle(hSnapshot);
        return processId;
    }

    size_t FindAllByName(const std::wstring &processName, std::set<DWORD> & result)
    {
        result.clear();
        HANDLE hSnapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
        if (hSnapshot == INVALID_HANDLE_VALUE)
        {
            return 0;
        }

        PROCESSENTRY32 pe32{};
        pe32.dwSize = sizeof(pe32);

        if (!Process32First(hSnapshot, &pe32))
        {
            const DWORD error = GetLastError();
            CloseHandle(hSnapshot);
            SetLastError(error == ERROR_NO_MORE_FILES ? ERROR_SUCCESS : error);
            return 0;
        }

        std::wstring targetName = processName;

        // Convert to lowercase for case-insensitive comparison
        std::transform(targetName.begin(), targetName.end(), targetName.begin(), ::towlower);

        std::set<std::wstring> targetNames;
        std::wstringstream ss(targetName);
        std::wstring token;

        while (std::getline(ss, token, L';'))
        {
            if (!token.empty())
            {
                targetNames.insert(token);
            }
        }

        do
        {
            std::wstring currentName = pe32.szExeFile;
            std::transform(currentName.begin(), currentName.end(), currentName.begin(), ::towlower);

            if (targetNames.find(currentName) != targetNames.end())
            {
                result.insert(pe32.th32ProcessID);
            }
        } while (Process32Next(hSnapshot, &pe32));

        const DWORD error = GetLastError();
        CloseHandle(hSnapshot);
        if (error != ERROR_NO_MORE_FILES)
            result.clear();
        SetLastError(error == ERROR_NO_MORE_FILES ? ERROR_SUCCESS : error);
        return result.size();
    }

    DWORD StartProtocol(const std::wstring &ptorocol)
    {
        HINSTANCE hInstance = ShellExecuteW(NULL, L"open", ptorocol.c_str(), NULL, NULL, SW_SHOWNORMAL);
        return (INT_PTR)hInstance > 32 ? 1 : 0;
    }

    struct ItemIdListDeleter
    {
        typedef PIDLIST_ABSOLUTE pointer;
        void operator()(pointer item) const { CoTaskMemFree(item); }
    };

    bool ShowInFolder(const std::wstring &path)
    {
        try
        {
            Com::Scope com;
            PIDLIST_ABSOLUTE rawItem = nullptr;
            std::unique_ptr<ITEMIDLIST, ItemIdListDeleter> item;
            HRESULT result = S_OK;

            result = SHParseDisplayName(path.c_str(), nullptr, &rawItem, 0, nullptr);
            item.reset(rawItem);
            TRY(result);
            TRY(SHOpenFolderAndSelectItems(item.get(), 0, nullptr, 0));
            return true;
        }
        catch (const std::exception &error)
        {
            log.Error(error, "Cannot show file in folder");
            return false;
        }
    }

    DWORD StartProcess(const std::wstring &command, const std::wstring &arguments, bool wait)
    {
        if (command.find(L"://") != std::wstring::npos)
        {
            if (wait) return ERROR_NOT_SUPPORTED;
            return StartProtocol(command) ? ERROR_SUCCESS : GetLastError();
        }

        STARTUPINFOW si = {0};
        PROCESS_INFORMATION pi = {0};
        si.cb = sizeof(si);

        std::wstring fullCommand = L"\"" + command +L"\"";
        if (!arguments.empty())
        {
            fullCommand += L" " + arguments;
        }

        // Create writable buffer for command line
        std::vector<wchar_t> cmdLine(MAX_PATH);
        wcscpy_s(cmdLine.data(), MAX_PATH, fullCommand.c_str());

        if (!CreateProcess(
            NULL,           // No module name (use command line)
            cmdLine.data(), // Command line
            NULL,           // Process handle not inheritable
            NULL,           // Thread handle not inheritable
            FALSE,          // Set handle inheritance to FALSE
            0,              // No creation flags
            NULL,           // Use parent's environment block
            NULL,           // Use parent's starting directory
            &si,            // Pointer to STARTUPINFO structure
            &pi))           // Pointer to PROCESS_INFORMATION structure
        {
            const DWORD error = GetLastError();
            log.Error(log.APIError(error), "Can't CreateProcess: %ls", cmdLine.data());
            return error;
        }

        DWORD result = ERROR_SUCCESS;
        if (wait)
        {
            if (WaitForSingleObject(pi.hProcess, INFINITE) != WAIT_OBJECT_0)
                result = GetLastError();
            else if (!GetExitCodeProcess(pi.hProcess, &result))
                result = GetLastError();
        }

        // Close process and thread handles
        CloseHandle(pi.hProcess);
        CloseHandle(pi.hThread);

        return result;
    }

    // Callback function for EnumWindows
    struct WindowSearchData
    {
        const std::set<DWORD> * processIds = nullptr;
        std::wstring windowTitle;
        std::wstring className;
        DWORD style = 0;
        DWORD noStyle = 0;
        DWORD exStyle = 0;
        HWND foundWindow = nullptr;
    };

    BOOL CALLBACK EnumWindowsProc(HWND hwnd, LPARAM lParam)
    {
        WindowSearchData *searchData = reinterpret_cast<WindowSearchData *>(lParam);

        DWORD windowProcessId;
        GetWindowThreadProcessId(hwnd, &windowProcessId);
        if ( searchData->processIds->find(windowProcessId) != searchData->processIds->end())
        {
            BOOL classMatch = searchData->className.empty();
            BOOL titleMatch = searchData->windowTitle.empty();
            BOOL exStyleMatch = searchData->exStyle == 0;
            BOOL styleMatch = searchData->style == 0 || (searchData->noStyle & WS_VISIBLE);
            BOOL noStyleMatch = searchData->noStyle == 0 || (searchData->noStyle & WS_VISIBLE);

            if (!classMatch)
            {
                wchar_t className[MAX_PATH + 1];
                int classNameLength = RealGetWindowClassW(hwnd, className, MAX_PATH);

                if (classNameLength > 0)
                {
                    std::wstring classNameStr(className, classNameLength);

                    TRACE("Class Name: %ls", classNameStr.c_str());

                    // Compare titles (case-sensitive)
                    if (classNameStr == searchData->className)
                    {
                        classMatch = true;
                    }
                }
            }

            if (!titleMatch)
            {
                wchar_t title[MAX_PATH + 1];
                int titleLength = GetWindowTextW(hwnd, title, MAX_PATH);

                if (titleLength > 0)
                {
                    std::wstring currentTitle(title, titleLength);

                    log.Debug("Title Name: %ls", currentTitle.c_str());
                    // Compare titles (case-sensitive)
                    if (currentTitle == searchData->windowTitle)
                    {
                        titleMatch = true;
                    }
                }
            }

            if (!exStyleMatch)
            {
                DWORD exStyle = GetWindowLong(hwnd, GWL_EXSTYLE);
                exStyleMatch = ((searchData->exStyle & exStyle) == searchData->exStyle );
            }
            TRACE("ExStyle %x -> %x", GetWindowLong(hwnd, GWL_EXSTYLE), searchData->exStyle);

            if (!styleMatch)
            {
                DWORD style = GetWindowLong(hwnd, GWL_STYLE);
                styleMatch = ((searchData->style & style) == searchData->style );
                TRACE("Style %x -> %x", style, searchData->style);
            }

            if (!noStyleMatch)
            {
                DWORD style = GetWindowLong(hwnd, GWL_STYLE);
                noStyleMatch = ((searchData->noStyle & style) == 0);
            }

            if (styleMatch && noStyleMatch && exStyleMatch && titleMatch && classMatch)
            {
                log.Debug("Found launcher window 0x%x", hwnd);
                searchData->foundWindow = hwnd;
                return FALSE; // Stop enumeration

            }
        }

        return TRUE; // Continue enumeration
    }

    HWND GetWindow(const std::wstring &processName, DWORD exStyle, const std::wstring &className, const std::wstring &windowTitle, DWORD style, DWORD noStyle)
    {
        std::set<DWORD> processIds;
        return Process::FindAllByName(processName, processIds)
            ? GetWindow(processIds, exStyle, className, windowTitle, style, noStyle)
            : NULL;
    }

    BOOL EnumWindowsAlt(HWND start, WNDENUMPROC callback, LPARAM lParam)
    {
        if (!callback)
            return FALSE;

        HWND hwnd = FindWindowEx(start, NULL, nullptr, nullptr);

        if (!hwnd)
            return TRUE;

        while (hwnd != NULL)
        {
            if (!callback(hwnd, lParam) || !EnumWindowsAlt(hwnd, callback, lParam))
            {
                return FALSE;
            }

            hwnd = FindWindowEx(start, hwnd, nullptr, nullptr);
        }

        return TRUE;
    }
    HWND GetWindow(const std::set<DWORD>& processIds, DWORD exStyle, const std::wstring &className, const std::wstring &windowTitle, DWORD style, DWORD noStyle)
    {
        if (processIds.size() == 0)
        {
            return NULL;
        }

        WindowSearchData searchData;
        searchData.processIds = &processIds;
        searchData.windowTitle = windowTitle;
        searchData.className = className;
        searchData.exStyle = exStyle;
        searchData.style = style;
        searchData.noStyle = noStyle;
        searchData.foundWindow = NULL;

        EnumWindowsAlt(NULL, EnumWindowsProc, reinterpret_cast<LPARAM>(&searchData));
        return searchData.foundWindow;
    }

    bool BringWindowToForeground(HWND hWnd, int nCmdShow)
    {
        if (!IsWindow(hWnd))
        {
            return false;
        }

        if (IsIconic(hWnd) || !IsWindowVisible(hWnd))
        {
            ShowWindow(hWnd, nCmdShow);
        }

        if (GetForegroundWindow() == hWnd)
        {
            return true;
        }

        DWORD currentThread = GetCurrentThreadId();
        DWORD foregroundThread = GetWindowThreadProcessId(GetForegroundWindow(), 0);

        if (currentThread != foregroundThread)
        {
            AttachThreadInput(currentThread, foregroundThread, TRUE);
            SetForegroundWindow(hWnd);
            AttachThreadInput(currentThread, foregroundThread, FALSE);
        }
        else
        {
            SetForegroundWindow(hWnd);
        }

        // Final verification and attempt
        if (GetForegroundWindow() != hWnd)
        {
            // Simulate Alt key press as last resort
            keybd_event(VK_MENU, 0, 0, 0);
            keybd_event(VK_MENU, 0, KEYEVENTF_KEYUP, 0);
            SetForegroundWindow(hWnd);
        }

        return (GetForegroundWindow() == hWnd);
    }

    std::wstring GetWindowProcessName(HWND hWnd)
    {
        if (hWnd)
        {
            wchar_t processPath[MAX_PATH] = {0};
            DWORD size = MAX_PATH;
            HANDLE hProcess = NULL;

            DWORD processId = 0;
             // Get the process ID from the window handle
            GetWindowThreadProcessId(hWnd, &processId);
            hProcess = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, processId);
            if (hProcess)
            {
                QueryFullProcessImageName(hProcess, NULL, processPath, &size);
                CloseHandle(hProcess);
                std::filesystem::path path(processPath);
                return path.filename();
            }
        }
        return std::wstring();
    }

    bool KillAllByName(const std::wstring& processName)
    {
        std::set<DWORD> ids;
        FindAllByName(processName, ids);
        if (GetLastError() != ERROR_SUCCESS)
            return false;
        log.Info("KillAllByName: name=%ls, found=%zu", processName.c_str(), ids.size());
        DWORD firstError = ERROR_SUCCESS;
        for (const DWORD id : ids)
        {
            DWORD error = ERROR_SUCCESS;
            HANDLE process = OpenProcess(PROCESS_TERMINATE | SYNCHRONIZE, FALSE, id);
            if (!process)
            {
                error = GetLastError();
                if (error == ERROR_INVALID_PARAMETER) continue; // Already exited.
            }
            else
            {
                const BOOL terminated = TerminateProcess(process, 0);
                const DWORD terminateError = terminated ? ERROR_SUCCESS : GetLastError();
                if (!terminated && WaitForSingleObject(process, 0) != WAIT_OBJECT_0)
                    error = terminateError;
                else
                {
                    const DWORD wait = WaitForSingleObject(process, 2000);
                    if (wait != WAIT_OBJECT_0)
                        error = wait == WAIT_TIMEOUT ? ERROR_TIMEOUT : GetLastError();
                }
                CloseHandle(process);
            }
            if (error)
            {
                if (!firstError) firstError = error;
                log.Error(log.APIError(error), "Cannot stop process PID=%lu", id);
            }
        }
        FindAllByName(processName, ids);
        if (GetLastError() != ERROR_SUCCESS)
            return false;
        for (const DWORD id : ids)
            log.Error("KillAllByName: remaining process PID=%lu", id);
        SetLastError(ids.empty() ? ERROR_SUCCESS : firstError ? firstError : ERROR_BUSY);
        return ids.empty();
    }

    HRESULT Kill(DWORD processId)
    {
        if (processId == 0)
        {
            return ERROR_INVALID_PARAMETER;
        }

        HANDLE hProcess = OpenProcess(PROCESS_TERMINATE, FALSE, processId);
        if (hProcess == NULL)
        {
            log.Error(log.APIError(), "Kill process. OpenProcess failed");
            return GetLastError();
        }

        if (!TerminateProcess(hProcess, 0))
        {
            log.Error(log.APIError(), "Kill process. TerminateProcess failed");
            HRESULT error = GetLastError();
            CloseHandle(hProcess);
            return error;
        }

        CloseHandle(hProcess);
        return ERROR_SUCCESS;
    }
}
