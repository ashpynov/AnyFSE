#include "UninstallCleanup.hpp"
#include <windows.h>
#include "App/Constants.hpp"
#include "Ally/Services.hpp"
#include "Logging/LogManager.hpp"
#include "Tools/Process.hpp"

namespace AnyFSE::Installer::UninstallCleanup
{
    namespace c = App::Constants;
    static Logger log = LogManager::GetLogger("Uninstaller");

    namespace
    {
        constexpr wchar_t LegacyTaskExe[] = L"AnyFSE.Task.exe";
        constexpr wchar_t LegacyElevatedExe[] = L"AnyFSE.Elevated.exe";
    }

    class DebugPrivilegeScope
    {
        HANDLE m_token = nullptr;
        TOKEN_PRIVILEGES m_previous{};
        DWORD m_error = ERROR_SUCCESS;
    public:
        DebugPrivilegeScope()
        {
            if (!OpenProcessToken(GetCurrentProcess(), TOKEN_ADJUST_PRIVILEGES | TOKEN_QUERY, &m_token))
            {
                m_error = GetLastError();
                return;
            }
            TOKEN_PRIVILEGES privileges{};
            privileges.PrivilegeCount = 1;
            if (!LookupPrivilegeValue(nullptr, SE_DEBUG_NAME, &privileges.Privileges[0].Luid))
            {
                m_error = GetLastError();
                return;
            }
            privileges.Privileges[0].Attributes = SE_PRIVILEGE_ENABLED;
            DWORD size = sizeof(m_previous);
            SetLastError(ERROR_SUCCESS);
            const BOOL adjusted = AdjustTokenPrivileges(m_token, FALSE, &privileges, size, &m_previous, &size);
            m_error = GetLastError(); // Also detects ERROR_NOT_ALL_ASSIGNED on success.
            if (!adjusted && !m_error) m_error = ERROR_ACCESS_DENIED;
        }

        ~DebugPrivilegeScope()
        {
            const DWORD error = GetLastError();
            if (m_token)
            {
                if (m_previous.PrivilegeCount)
                    AdjustTokenPrivileges(m_token, FALSE, &m_previous, 0, nullptr, nullptr);
                CloseHandle(m_token);
            }
            SetLastError(error);
        }

        DebugPrivilegeScope(const DebugPrivilegeScope &) = delete;
        DebugPrivilegeScope &operator=(const DebugPrivilegeScope &) = delete;
        DWORD Error() const { return m_error; }
    };

    static void StopBackground()
    {
        const HWND window = FindWindow(c::BackgroundWindowClass, nullptr);
        if (!window)
            return;

        DWORD processId = 0;
        const DWORD threadId = GetWindowThreadProcessId(window, &processId);
        if (!threadId)
            return;

        const HANDLE process = OpenProcess(SYNCHRONIZE, FALSE, processId);
        if (PostThreadMessage(threadId, WM_QUIT, 0, 0) && process)
            WaitForSingleObject(process, 5000);
        if (process)
            CloseHandle(process);
    }

    bool StopApplications()
    {
        StopBackground();
        const bool serviceStopped = Ally::Services::DisableInjectorService();
        const DWORD serviceError = serviceStopped ? ERROR_SUCCESS : GetLastError();
        bool processesStopped = false;
        DWORD processError = ERROR_SUCCESS;
        {
            // Uninstallation must release binaries used by any user's session.
            const DebugPrivilegeScope privilege;
            if (privilege.Error())
                log.Warn(log.APIError(privilege.Error()), "Cannot enable SeDebugPrivilege; using existing process access rights");
            const std::wstring names = std::wstring(c::AnyFseExe) + L";" + LegacyTaskExe + L";" + c::InjectorExe + L";" + LegacyElevatedExe;
            processesStopped = Process::KillAllByName(names);
            processError = processesStopped ? ERROR_SUCCESS : GetLastError();
        }
        SetLastError(serviceStopped ? processError : serviceError);
        return serviceStopped && processesStopped;
    }
}
