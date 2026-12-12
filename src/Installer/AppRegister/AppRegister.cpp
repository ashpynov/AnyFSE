#include "AppRegister.hpp"

#include <commctrl.h>
#include <exception>
#include "Configuration/Config.hpp"
#include "Logging/LogManager.hpp"
#include "Tools/Localization.hpp"
#include "Options/Options.hpp"

#pragma comment(lib, "comctl32.lib")
#pragma comment(linker, "\"/manifestdependency:type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")

BOOL APIENTRY DllMain(HMODULE hModule, DWORD reason, LPVOID lpReserved)
{
    return TRUE;
}

__declspec(dllexport)
int WINAPI Main(HINSTANCE hInstance, HINSTANCE hPrevInstance, LPWSTR lpCmdLine, int nCmdShow)
{
    try
    {
        opt::Parse(lpCmdLine ? lpCmdLine : L"");
        if (opt::Silent())
            return AnyFSE::Installer::Register(false) ? ERROR_SUCCESS : (int)GetLastError();

        Config::Load();
        Localization::InitializeFromLocales(Config::Locale);
        INITCOMMONCONTROLSEX controls = {sizeof(controls), ICC_STANDARD_CLASSES};
        InitCommonControlsEx(&controls);
        SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
        return (int)AnyFSE::Installer::ShowRegisterDialog();
    }
    catch (const std::exception &error)
    {
        LogManager::GetLogger("Register").Error(error, "Registration failed");
        return ERROR_INSTALL_FAILURE;
    }
    catch (...)
    {
        LogManager::GetLogger("Register").Error("Registration failed");
        return ERROR_INSTALL_FAILURE;
    }
}
