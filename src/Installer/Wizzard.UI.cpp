#include "Wizzard.ABI.hpp"
#include <commctrl.h>
#include "AppInstaller/InstallerWizzard.hpp"
#include "AppRegister/RegisterWizzard.hpp"
#include "AppUninstaller/UninstallerWizzard.hpp"
#include "Tools/Localization.hpp"

namespace AnyFSE::Wizzard
{
    namespace
    {
        void WINAPI Report(void* context, BOOL success, const wchar_t* key) noexcept
        {
            try
            {
                (*(const StatusCallback*)context)(success != FALSE, key);
            }
            catch (...)
            {
                // A failed status notification must not unwind through the caller's CRT.
            }
        }
    }

    HRESULT ShowWizzard(WizzardId id, const ActionCallback& action, WizzardOption option)
    {
        INITCOMMONCONTROLSEX controls = {sizeof(controls), ICC_STANDARD_CLASSES};
        InitCommonControlsEx(&controls);
        SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
        if (!Localization::InitializeWizzard())
            return HRESULT_FROM_WIN32(ERROR_RESOURCE_LANG_NOT_FOUND);

        switch (id)
        {
        case WizzardId::Install:
        case WizzardId::Update:
            return InstallerWizzard(action).Show(id, option);
        case WizzardId::Register:
            return RegisterWizzard(action).Show();
        case WizzardId::Uninstall:
        case WizzardId::UninstallProgress:
            return UninstallerWizzard(action).Show(id, option);
        default:
            return E_NOTIMPL;
        }
    }

    extern "C" HRESULT WINAPI ShowWizzard(WizzardId id, WizzardOption option, ABI::Action invoke, const void* context) noexcept
    {
        if (!invoke || !context || (option != WizzardOption::None && option != WizzardOption::OnlyAll
            && option != WizzardOption::InstallForAllUsers))
            return E_INVALIDARG;
        try
        {
            const ActionCallback action = [=](WizzardStage stage, const StatusCallback& status)
            {
                return invoke(context, stage, Report, (void*)&status);
            };
            return ShowWizzard(id, action, option);
        }
        catch (...)
        {
            return E_FAIL;
        }
    }
}
