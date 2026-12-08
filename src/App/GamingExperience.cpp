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

#include <apiquery2.h>
#include <libloaderapi.h>
#include <libloaderapi2.h>
#include <gamingexperience.h>
#include "Logging/LogManager.hpp"
#include "Constants.hpp"
#include "GamingExperience.hpp"
#include "Tools/Process.hpp"
#include "Tools/Registry.hpp"
#include "Tools/Paths.hpp"


#pragma comment(lib, "delayimp.lib")
#pragma comment(lib, "windowsapp.lib")
#pragma comment(lib, "onecore.lib")

namespace c = AnyFSE::App::Constants;

namespace AnyFSE::App
{
    static Logger log = LogManager::GetLogger("GamingExperience");

    bool isApiSetImplemented( const std::string& api )
    {
        HMODULE hDll = NULL;
        bool result = ::IsApiSetImplemented(api.c_str())
            && (hDll = LoadLibraryA((api + ".dll").c_str()))
            && GetProcAddress(hDll, "RegisterGamingFullScreenExperienceChangeNotification");
        if (hDll)
        {
            FreeLibrary(hDll);
        }
        return result;
    }

    bool GamingExperience::ApiIsAvailable = isApiSetImplemented("api-ms-win-gaming-experience-l1-1-0");

    bool GamingExperience::IsGamingHandheld()
    {
        return Registry::ReadDWORD(c::DeviceFormRegKey, c::DeviceFormRegValue) == c::HandheldDeviceForm;
    }

    bool GamingExperience::EnableGamingHandheld()
    {
        const DWORD deviceForm = Registry::ReadDWORD(c::DeviceFormRegKey, c::DeviceFormRegValue, 0);

        if (deviceForm == c::HandheldDeviceForm)
        {
            return true;
        }

        Registry::WriteDWORD(c::DeviceFormRegKey, c::DeviceFormBackupRegValue, deviceForm);
        Registry::WriteDWORD(c::DeviceFormRegKey, c::DeviceFormRegValue, c::HandheldDeviceForm);
        return true;
    }

    bool GamingExperience::RestoreGamingPC()
    {
        if (!IsGamingHandheld()
            || !Registry::ValueExists(c::DeviceFormRegKey, c::DeviceFormBackupRegValue))
        {
            return false;
        }

        DWORD deviceForm = Registry::ReadDWORD(c::DeviceFormRegKey, c::DeviceFormBackupRegValue, 0);

        if (deviceForm == 0)
        {
            Registry::DeleteValue(c::DeviceFormRegKey, c::DeviceFormRegValue);
        }
        else
        {
            Registry::WriteDWORD(c::DeviceFormRegKey, c::DeviceFormRegValue, deviceForm);
        }

        Registry::DeleteValue(c::DeviceFormRegKey, c::DeviceFormBackupRegValue);
        return true;
    }

    bool GamingExperience::IsFullscreenMode()
    {
        return ApiIsAvailable && IsGamingFullScreenExperienceActive();
    }

    bool GamingExperience::IsDesktopMode()
    {
        return !ApiIsAvailable
            || (IsGamingFullScreenExperienceSupported() && !IsGamingFullScreenExperienceActive());
    }

    void GamingExperience::PreventPopuppers()
    {
        for (const auto processName : c::PopupperProcessNames)
        {
            const HWND hwnd = Process::GetWindow(processName, 0, L"", L"");

            if (!hwnd || !IsWindow(hwnd) || (GetWindowLong(hwnd, GWL_STYLE) & WS_VISIBLE))
                continue;

            DWORD processId = 0;
            GetWindowThreadProcessId(hwnd, &processId);

            log.Debug("PreventPopuppers: found hidden window for %ls (HWND=%p, processId=%#x)", processName, (void*)hwnd, processId);

            if (processId)
            {
                Process::Kill(processId);
            }
        }
    }

    bool GamingExperience::ExitFSEMode()
    {
        PreventPopuppers();
        HRESULT hres = SetGamingFullScreenExperience(FALSE);
        log.Debug("Set FSE off return %u", hres);
        return false;
    }

    bool GamingExperience::EnterFSEMode(ConfirmationMode mode)
    {
        if (IsFullscreenMode())
        {
            log.Info("EnterFSEMode: Already in Fullscreen mode");
            return false;
        }

        if (mode != ConfirmationMode::Ask)
        {
            if (mode == ConfirmationMode::Reboot)
            {
                std::wstring homeApp = Registry::ReadString(c::GamingHomeAppRegKey, c::GamingHomeAppRegValue);
                const bool startup = Registry::ReadBool(c::GamingHomeAppRegKey, c::StartupToGamingHomeRegValue);
                if (!_wcsicmp(homeApp.c_str(), Paths::GetAppUserModelId().c_str()) && !startup)
                {
                    // The next boot must launch AnyFSE so it can restore the user's startup preference.
                    Registry::WriteBool(c::GamingHomeAppRegKey, c::StartupToGamingHomeRestoreRegValue, startup);
                    Registry::WriteBool(c::GamingHomeAppRegKey, c::StartupToGamingHomeRegValue, true);
                }
            }

            DWORD current = Registry::ReadDWORD(c::SystemDialogResultsRegKey, c::EnterGamingPostureConfirmationRegValue, 0);
            DWORD configured = Registry::ReadDWORD(c::SystemDialogResultsRegKey, c::EnterGamingPostureConfirmationConfigRegValue, current);
            Registry::WriteDWORD(c::SystemDialogResultsRegKey, c::EnterGamingPostureConfirmationRestoreRegValue, configured);
            Registry::WriteDWORD(c::SystemDialogResultsRegKey, c::EnterGamingPostureConfirmationConfigRegValue, mode);
            Registry::WriteDWORD(c::SystemDialogResultsRegKey, c::EnterGamingPostureConfirmationRegValue, mode);
        }

        HRESULT hres = SetGamingFullScreenExperience(TRUE);
        log.Debug("Entering FSE mode return %u", hres);
        // The shell may already be restarting; keep the overrides until AnyFSE starts after reboot.
        if (FAILED(hres) && hres != HRESULT_FROM_WIN32(ERROR_FAIL_NOACTION_REBOOT))
            RestoreEnterFSEConfirmation();
        return false;
    }

    bool GamingExperience::RestoreEnterFSEConfirmation()
    {
        if (Registry::ValueExists(c::GamingHomeAppRegKey, c::StartupToGamingHomeRestoreRegValue))
        {
            Registry::WriteBool(c::GamingHomeAppRegKey, c::StartupToGamingHomeRegValue,
                Registry::ReadBool(c::GamingHomeAppRegKey, c::StartupToGamingHomeRestoreRegValue));
            Registry::DeleteValue(c::GamingHomeAppRegKey, c::StartupToGamingHomeRestoreRegValue);
        }

        DWORD restoreValue = Registry::ReadDWORD(c::SystemDialogResultsRegKey, c::EnterGamingPostureConfirmationRestoreRegValue, 0);
        if (Registry::ValueExists(c::SystemDialogResultsRegKey, c::EnterGamingPostureConfirmationRestoreRegValue))
        {
            Registry::WriteDWORD(c::SystemDialogResultsRegKey, c::EnterGamingPostureConfirmationConfigRegValue, restoreValue);
            Registry::WriteDWORD(c::SystemDialogResultsRegKey, c::EnterGamingPostureConfirmationRegValue, restoreValue);
            Registry::DeleteValue(c::SystemDialogResultsRegKey, c::EnterGamingPostureConfirmationRestoreRegValue);
        }

        return false;
    }


    GamingExperience::GamingExperience()
    {
        m_fseHandle = nullptr;
        if (ApiIsAvailable)
        {
            RegisterGamingFullScreenExperienceChangeNotification((VOID(CALLBACK *)(LPVOID))Callback, this, &m_fseHandle);
            if (m_fseHandle != nullptr)
            {
                log.Debug(
                    "FullScreenExperienceChangeNotification is registered. "
                    "Current mode is %s",
                    GamingExperience::IsFullscreenMode() ? "Fullscreeen experience" : "Windows Desktop"
                );
            }
            else
            {
                log.Error(log.APIError(), "FullScreenExperienceChangeNotification registation failed");
            }
        }
    }
    //static
    void GamingExperience::Callback(GamingExperience * This)
    {
        This->OnExperienseChanged.Notify();
    }

    GamingExperience::~GamingExperience()
    {
        if (m_fseHandle != nullptr && ApiIsAvailable)
        {
            UnregisterGamingFullScreenExperienceChangeNotification(m_fseHandle);
        }
    }
}
