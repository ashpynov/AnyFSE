#include <string>
#include <vector>
#include <algorithm>
#include <filesystem>
#include <windows.h>
#include <shellapi.h>
#include "Ally/Ally.hpp"
#include "Ally/Handlers.hpp"
#include "Logging/LogManager.hpp"
#include "Configuration/Config.hpp"
#include "Tools/Elevated.hpp"
#include "Tools/Process.hpp"
#include "Tools/Paths.hpp"
#include "Tools/Registry.hpp"
#include "Tools/Unicode.hpp"
#include "Tools/PowerEfficiency.hpp"
#include "App/Constants.hpp"
#include "Ally.hpp"
#include "Ally/Services.hpp"
#include "App/GamingExperience.hpp"
#include "Ally/Controller.hpp"
#include "Ally/Profile.hpp"
#include "Ally/ACSEfilter/Config.h"
#include "Ally/ACSEfilter/State.hpp"

using namespace AnyFSE::App;

namespace Ally
{
    static Logger log = LogManager::GetLogger("Background");

#ifndef ANYFSE_SETTINGS
    struct ControlModeHotkey
    {
        int id;
        UINT modifiers;
        UINT key;
        void (*handler)();
        const char* combination;
    };

    static constexpr int HotkeyEnterFSEWithReboot = (int)GamingExperience::ConfirmationMode::Reboot;
    static constexpr int HotkeyEnterFSENow = (int)GamingExperience::ConfirmationMode::Now;
    static constexpr UINT ControlModeModifiers = MOD_WIN | MOD_ALT | MOD_CONTROL | MOD_NOREPEAT;
    static const ControlModeHotkey controlModeHotkeys[] = {
        {HotkeyProfileAuto, ControlModeModifiers, VK_F8, Profile::SetAuto, "Win+Alt+Ctrl+F8"},
        {HotkeyProfileGamepad, ControlModeModifiers, VK_F9, Profile::SetGamepad, "Win+Alt+Ctrl+F9"},
        {HotkeyProfileDesktop, ControlModeModifiers | MOD_SHIFT, VK_F9, Profile::SetDesktop, "Win+Alt+Ctrl+Shift+F9"},
        {HotkeyProfileToggle, ControlModeModifiers, VK_F10, Profile::SetToggle, "Win+Alt+Ctrl+F10"},
        {HotkeyProfileNext, ControlModeModifiers | MOD_SHIFT, VK_F10, Profile::SetNext, "Win+Alt+Ctrl+Shift+F10"}
    };
    static HANDLE hHidThread = nullptr;

    static bool UpdateHotkeys(HWND hWnd)
    {
        UnregisterHotKey(hWnd, HotkeyEnterFSEWithReboot);
        UnregisterHotKey(hWnd, HotkeyEnterFSENow);
        for (const ControlModeHotkey& hotkey : controlModeHotkeys)
            UnregisterHotKey(hWnd, hotkey.id);

        bool profileRegistered = false;
        if (Config::AllyControlModeHotkeys && Ally::IsSupported())
        {
            for (const ControlModeHotkey& hotkey : controlModeHotkeys)
            {
                if (RegisterHotKey(hWnd, hotkey.id, hotkey.modifiers, hotkey.key))
                {
                    profileRegistered = true;
                    log.Debug("Registered %s", hotkey.combination);
                }
                else
                    log.Warn(log.APIError(), "Could not register %s", hotkey.combination);
            }
        }

        if (!Config::HotkeysEnable)
        {
            return profileRegistered;
        }

        bool rebootRegistered = RegisterHotKey(
            hWnd,
            HotkeyEnterFSEWithReboot,
            MOD_WIN | MOD_SHIFT | MOD_NOREPEAT,
            VK_F11) != FALSE;
        if (!rebootRegistered)
        {
            log.Warn(log.APIError(), "Could not register Win+Shift+F11");
        }

        bool nowRegistered = RegisterHotKey(
            hWnd,
            HotkeyEnterFSENow,
            MOD_WIN | MOD_CONTROL | MOD_NOREPEAT,
            VK_F11) != FALSE;
        if (!nowRegistered)
        {
            log.Warn(log.APIError(), "Could not register Win+Ctrl+F11");
        }

        return rebootRegistered || nowRegistered || profileRegistered;
    }
#endif

    bool IsSupported()
    {
        static int supported = -1;
        if (supported == -1)
        {
            supported = FindHIDDevice() ? 1 : 0;

            log.Trace("Ally HID is %ssupported", supported ? "" : "not ");
        }
        return supported;
    }

    RogAllyVersion GetRogAllyVersion()
    {
        static RogAllyVersion version = RogAllyVersion::NotDefined;

        if (version == RogAllyVersion::NotDefined)
        {
            std::wstring product = Registry::ReadString(
                L"HKLM\\SYSTEM\\HardwareConfig\\Current",
                L"BaseBoardProduct",
                L"");

            log.Debug("Detected ASUS device: '%ls'", product.c_str());

            version =   (product == L"RC74XA") ? RogAllyVersion::XboxROGAllyX20
                      : (product == L"RC73XA") ? RogAllyVersion::XboxROGAllyX
                      : (product == L"RC73YA") ? RogAllyVersion::XboxROGAlly
                      : (product == L"RC72LA") ? RogAllyVersion::ROGAllyX
                      : (product == L"RC71L")  ? RogAllyVersion::ROGAlly
                                               : RogAllyVersion::NotSupported;
        }
        return version;
    }

    bool IsXBoxRogAlly()
    {
        return GetRogAllyVersion() == RogAllyVersion::XboxROGAllyX20
            || GetRogAllyVersion() == RogAllyVersion::XboxROGAllyX
            || GetRogAllyVersion() == RogAllyVersion::XboxROGAlly;
    }

    bool IsSameHIDDevice(HANDLE device, const std::wstring& expectedPath)
    {
        UINT size = 0;
        if (GetRawInputDeviceInfo(device, RIDI_DEVICENAME, nullptr, &size) == UINT(-1) || !size)
            return false;

        std::wstring path(size, L'\0');
        if (GetRawInputDeviceInfo(device, RIDI_DEVICENAME, path.data(), &size) == UINT(-1))
            return false;

        return _wcsicmp(path.c_str(), expectedPath.c_str()) == 0;
    }

    HANDLE FindHIDDevice(std::wstring* path)
    {
        if (path)
            path->clear();

        static HANDLE hDevice = NULL;
        static std::wstring sPath = L"";

        if (hDevice && IsSameHIDDevice(hDevice, sPath))
        {
            if (path)
                *path = sPath;
            return hDevice;
        }

        hDevice = NULL;
        sPath.clear();

        UINT numDevices = 0;
        // Call once with NULL to get the required array size
        GetRawInputDeviceList(NULL, &numDevices, sizeof(RAWINPUTDEVICELIST));

        std::vector<RAWINPUTDEVICELIST> deviceList(numDevices);
        GetRawInputDeviceList(deviceList.data(), &numDevices, sizeof(RAWINPUTDEVICELIST));

        USHORT usagePage = 0;
        USHORT usage = 0;


        for (UINT i = 0; i < numDevices; i++)
        {
            if (deviceList[i].dwType == RIM_TYPEHID)
            {
                UINT pathSize = 0;
                GetRawInputDeviceInfo(deviceList[i].hDevice, RIDI_DEVICENAME, NULL, &pathSize);

                std::wstring devicePath(pathSize, 0);
                GetRawInputDeviceInfo(deviceList[i].hDevice, RIDI_DEVICENAME, devicePath.data(), &pathSize);

                std::transform(devicePath.begin(), devicePath.end(), devicePath.begin(), ::toupper);

                if (devicePath.find(L"VID_0B05") != std::string::npos)
                {
                    log.Debug("Detected ASUS HID device at: '%ls'", devicePath.c_str());
                }

                if (devicePath.find(L"VID_0B05") != std::string::npos
                    && ( devicePath.find(L"PID_1ABE") != std::string::npos
                        || devicePath.find(L"PID_1B4C") != std::string::npos )
                    && devicePath.find(L"MI_02") != std::string::npos
                    && devicePath.find(L"COL01") != std::string::npos)
                {
                    log.Debug("Selected ASUS HID device: '%ls'", devicePath.c_str());

                    hDevice = deviceList[i].hDevice;
                    sPath = devicePath;

                    if (path)
                        *path = devicePath.c_str();
                    return deviceList[i].hDevice;
                }
            }
        }
        return NULL;
    }

    bool GetRawInputDevice(HANDLE hDevice, HWND hWnd, RAWINPUTDEVICE *pRid)
    {
        RID_DEVICE_INFO deviceInfo;
        deviceInfo.cbSize = sizeof(RID_DEVICE_INFO);
        UINT infoSize = sizeof(RID_DEVICE_INFO);

        if (GetRawInputDeviceInfo(hDevice, RIDI_DEVICEINFO, &deviceInfo, &infoSize) > 0)
        {
            pRid->dwFlags = RIDEV_INPUTSINK;
            pRid->hwndTarget = hWnd;
            pRid->usUsagePage = deviceInfo.hid.usUsagePage;
            pRid->usUsage = deviceInfo.hid.usUsage;
            return true;
        }
        return false;
    }

#ifndef ANYFSE_SETTINGS
    void Load()
    {
        Config::Load();
        ButtonBind[Ally::EventCode::ACPress] =          IsXBoxRogAlly() ? Handlers::GetByName(Config::AllyHidLibraryPress) : Handlers::GetByName(Config::AllyHidACPress);
        ButtonBind[Ally::EventCode::ACHold] =           Handlers::GetByName(Config::AllyHidACHold);
        ButtonBind[Ally::EventCode::CCPress] =          IsXBoxRogAlly() ? Handlers::GetByName(Config::AllyHidACPress) : Handlers::GetByName(Config::AllyHidCCPress);
        ButtonBind[Ally::EventCode::LibraryPress] =     IsXBoxRogAlly() ? Handlers::GetByName(Config::AllyHidLibraryPress) : Handlers::GetByName(Config::AllyHidACPress);

        ButtonBind[Ally::EventCode::MACPress] =         IsXBoxRogAlly() ? Handlers::GetByName(Config::AllyHidModeLibraryPress) : Handlers::GetByName(Config::AllyHidModeACPress);
        ButtonBind[Ally::EventCode::MACHold] =          Handlers::GetByName(Config::AllyHidModeACHold);
        ButtonBind[Ally::EventCode::MCCPress] =         IsXBoxRogAlly() ? Handlers::GetByName(Config::AllyHidModeACPress) : Handlers::GetByName(Config::AllyHidModeCCPress);
        ButtonBind[Ally::EventCode::MLibraryPress] =    IsXBoxRogAlly() ? Handlers::GetByName(Config::AllyHidModeLibraryPress) : Handlers::GetByName(Config::AllyHidModeACPress);

        ButtonBind[Ally::EventCode::ROGHoldRelease] =   NULL;
        ButtonBind[Ally::EventCode::ModePress] =        NULL;
        ButtonBind[Ally::EventCode::Release] =          NULL;
        ButtonBind[Ally::EventCode::Unknown] =          NULL;

        if (Config::AllyHidExtraCommandsEnable)
        {
            ButtonBind[Ally::EventCode::ToggleMicrophone] = Handlers::ToggleMicrophone;
            ButtonBind[Ally::EventCode::ScreenShot] =       Handlers::TakeScreenShoot;
            ButtonBind[Ally::EventCode::ShowKeyboard] =     Handlers::ShowKeyboard;
            ButtonBind[Ally::EventCode::ToggleRecord] =     Handlers::ToggleRecord;
        }

        log.Trace("Bind Mode is %s", IsXBoxRogAlly() ? "XBoxRoxAlly" : "RogAlly");

        log.Trace("Bind ACPress to %ls", IsXBoxRogAlly() ? Config::AllyHidLibraryPress.c_str() : Config::AllyHidACPress.c_str() );
        log.Trace("Bind ACHold to %ls", Config::AllyHidACHold.c_str());
        log.Trace("Bind CCPress to %ls", IsXBoxRogAlly() ? Config::AllyHidACPress.c_str() : Config::AllyHidCCPress.c_str() );
        log.Trace("Bind LibraryPress to %ls", Config::AllyHidLibraryPress.c_str() );

        log.Trace("Bind Mode + ACPress to %ls", IsXBoxRogAlly() ? Config::AllyHidModeLibraryPress.c_str() : Config::AllyHidModeACPress.c_str() );
        log.Trace("Bind Mode + ACHold to %ls", Config::AllyHidModeACHold.c_str());
        log.Trace("Bind Mode + CCPress to %ls", IsXBoxRogAlly() ? Config::AllyHidModeACPress.c_str() : Config::AllyHidModeCCPress.c_str() );
        log.Trace("Bind Mode + LibraryPress to %ls", Config::AllyHidModeLibraryPress.c_str() );
    }

    static constexpr UINT DoublePressDelayMs = 400;
    static constexpr UINT_PTR ButtonPressTimer = 1;

    bool IsServiceEvent(EventCode key)
    {
        switch (key)
        {
        case Release:
        case ROGHoldRelease:
        case Unknown:
        case GyroButtonDown:
        case GyroButtonUp:
            return true;
        default:
            return false;
        }
    }

    bool CanDoubleEvent(EventCode key)
    {
        switch (key)
        {
        case ACPress:
        case CCPress:
        case LibraryPress:
        case ModePress:
        case MACPress:
        case MCCPress:
        case MLibraryPress:
            return true;
        default:
            return false;
        }
    }

    void FinishPress(HWND hwnd, EventCode& pressedKey, bool execute = true)
    {
        KillTimer(hwnd, ButtonPressTimer);
        const EventCode key = pressedKey;
        pressedKey = Unknown;
        if (execute && key != Unknown && Config::AllyHidEnable && ButtonBind[key])
            ButtonBind[key]();
    }

    void OnTimer(HWND hwnd, UINT_PTR timer, EventCode& pressedKey)
    {
        if (timer == ButtonPressTimer && pressedKey != Unknown)
            FinishPress(hwnd, pressedKey);
    }

    void OnPress(HWND hwnd, EventCode key, EventCode& pressedKey)
    {
        // These reports are not presses and must not interrupt the double-press window.
        if (IsServiceEvent(key))
            return;

        const EventCode doubleKey = (EventCode)(key + Double);
        if (pressedKey != Unknown)
        {
            const bool twice = key == pressedKey && ButtonBind[doubleKey];
            FinishPress(hwnd, pressedKey, !twice);
            if (twice)
            {
                ButtonBind[doubleKey]();
                return;
            }
        }

        if (CanDoubleEvent(key) && ButtonBind[doubleKey])
        {
            pressedKey = key;
            if (SetTimer(hwnd, ButtonPressTimer, DoublePressDelayMs, nullptr))
                return;
            log.Warn(log.APIError(), "Could not start double-press timer");
            FinishPress(hwnd, pressedKey);
            return;
        }
        if (ButtonBind[key])
            ButtonBind[key]();
    }

    static void ReleaseMode(bool &modePressed, Controller &controller)
    {
        modePressed = false;
        controller.Stop();
    }

    void OnInput(bool hidEnabled, HANDLE hDevice, HRAWINPUT rawInput, bool* pbModePressed, Controller& controller,
                 HWND hwnd, EventCode& pressedKey)
    {
        if (!hidEnabled)
        {
            return;
        }

        UINT dwSize;
        GetRawInputData(rawInput, RID_INPUT, NULL, &dwSize, sizeof(RAWINPUTHEADER));
        std::vector<BYTE> lpb(dwSize);

        if (GetRawInputData(rawInput, RID_INPUT, lpb.data(), &dwSize, sizeof(RAWINPUTHEADER)) != dwSize)
        {
            return;
        }

        RAWINPUT *raw = (RAWINPUT *)lpb.data();
        if (raw->header.dwType == RIM_TYPEHID && (raw->header.hDevice == hDevice || raw->header.hDevice == Ally::FindHIDDevice()))
        {
            hDevice = raw->header.hDevice;

            std::stringstream seq;
            for (size_t i = 0; i < raw->data.hid.dwCount * raw->data.hid.dwSizeHid; i++)
            {
                seq << (int)raw->data.hid.bRawData[i] << " ";
            }
            log.Trace("Recieved sequence: %s", seq.str().c_str());

            Ally::EventCode buttonCode = (Ally::EventCode)raw->data.hid.bRawData[1];

            if (buttonCode == Ally::EventCode::ModePress)
            {
                if (!*pbModePressed)
                {
                    *pbModePressed = true;
                    if (Config::AllyHidModeMouse)
                        controller.Start(Config::AllyHidModeMouse);
                }
            }
            else if (buttonCode == Ally::EventCode::Release)
            {
                if (*pbModePressed)
                {
                    ReleaseMode(*pbModePressed, controller);
                }
            }
            else if (*pbModePressed &&
                     (buttonCode == Ally::ACHold || buttonCode == Ally::ACPress || buttonCode == Ally::CCPress || buttonCode == Ally::LibraryPress))
            {
                if (pressedKey == ModePress)
                    FinishPress(hwnd, pressedKey, false);
                buttonCode = (Ally::EventCode)(buttonCode + Ally::EventCode::ModePress);
            }

            if (Config::AllyHidEnable)
                OnPress(hwnd, buttonCode, pressedKey);
        }
    }

    void OnHotkey(int id)
    {
        if (Config::AllyControlModeHotkeys)
        {
            for (const ControlModeHotkey& hotkey : controlModeHotkeys)
            {
                if (id == hotkey.id)
                {
                    hotkey.handler();
                    return;
                }
            }
        }
        switch (id)
        {
            case HotkeyScrollUp:
            case HotkeyScrollDown:
            {
                INPUT input {};
                input.type = INPUT_MOUSE;
                input.mi.dwFlags = MOUSEEVENTF_WHEEL;
                input.mi.mouseData = (DWORD)(id == HotkeyScrollUp ? WHEEL_DELTA : -WHEEL_DELTA);
                if (SendInput(1, &input, sizeof(input)) != 1)
                    log.Warn("Could not send cursor scroll input: error %lu", GetLastError());
                break;
            }
            case HotkeyEnterFSEWithReboot:
                GamingExperience::EnterFSEModeWithReboot();
                break;
            case HotkeyEnterFSENow:
                GamingExperience::EnterFSEModeNow();
                break;
        }
    }

    namespace
    {
        GamingExperience& GetGamingExperience()
        {
            static GamingExperience experience;
            return experience;
        }
    }

    void OnUser(HWND hwnd, bool& hidEnabled, HANDLE& hDevice, RAWINPUTDEVICE& rid, bool& bModePressed, Controller& controller, EventCode& pressedKey)
    {
        FinishPress(hwnd, pressedKey, false);
        const int previousMouseMode = Config::AllyHidModeMouse;
        bool hadOnExperienseChanged = Config::Launcher.XboxModeChanged;
        Config::Load();
        Config::LoadLauncherSettings();
        if (hadOnExperienseChanged != Config::Launcher.XboxModeChanged)
        {
            GetGamingExperience().OnExperienseChanged = Config::Launcher.XboxModeChanged;
        }

        log.Debug("Reloading listener settings: AllyControlModeHotkeys=%d", int(Config::AllyControlModeHotkeys));
        if (previousMouseMode != Config::AllyHidModeMouse || Config::AllyHidModeMouse == Config::MouseDisabled)
            controller.Stop();
        bool enableHid = (Config::AllyHidEnable || Config::AllyHidModeMouse) && Ally::IsSupported();
        if (enableHid)
        {
            Ally::Load();
            if (!hidEnabled)
            {
                hDevice = Ally::FindHIDDevice();
                if (Ally::GetRawInputDevice(hDevice, hwnd, &rid))
                {
                    RegisterRawInputDevices(&rid, 1, sizeof(rid));
                }
            }
        }
        else if (hidEnabled)
        {
            bModePressed = false;
            controller.Stop();
            rid.dwFlags = RIDEV_REMOVE;
            rid.hwndTarget = NULL;
            RegisterRawInputDevices(&rid, 1, sizeof(rid));
            rid = {};
            hDevice = NULL;
        }

        hidEnabled = enableHid;
        if (hidEnabled && bModePressed && previousMouseMode != Config::AllyHidModeMouse && Config::AllyHidModeMouse != Config::MouseDisabled)
            controller.Start(Config::AllyHidModeMouse);
        bool hotkeysRegistered = UpdateHotkeys(hwnd);
        if (!hidEnabled && !hotkeysRegistered && !Config::Launcher.XboxModeChanged)
        {
            PostQuitMessage(0);
        }
    }

    DWORD WINAPI Background(LPVOID lpParam)
    {
        SetACSEFilterOptions(Config::AllyHidEnable ? ACSEFilter::Config::AllSuppressionOptions : 0);
        if (FindWindow(Constants::BackgroundWindowClass, NULL) != NULL)
            return 0;

        bool hidEnabled = (Config::AllyHidEnable || Config::AllyHidModeMouse) && Ally::IsSupported();
        if (!hidEnabled && !Config::Launcher.XboxModeChanged && !Config::HotkeysEnable && !(Config::AllyControlModeHotkeys && Ally::IsSupported()))
        {
            return -1;
        }

        HANDLE hDevice = hidEnabled ? Ally::FindHIDDevice() : NULL;

        AnyFSE::Tools::EnablePowerEfficencyMode(true);
        if (hidEnabled)
        {
            Load();
        }

        // Create hidden window for raw input
        WNDCLASS wc = {0};
        wc.lpfnWndProc = DefWindowProc;
        wc.hInstance = GetModuleHandle(NULL);
        wc.lpszClassName = Constants::BackgroundWindowClass;
        RegisterClass(&wc);

        HWND hwnd = CreateWindow(Constants::BackgroundWindowClass, NULL, 0, 0, 0, 0, 0, NULL, NULL, GetModuleHandle(NULL), NULL);
        if (!hwnd)
        {
            return -1;
        }

        // Settings may run without elevation while this listener runs elevated.
        // WM_USER only requests a reload from disk; message parameters are ignored.
        if (!ChangeWindowMessageFilterEx(hwnd, WM_USER, MSGFLT_ALLOW, nullptr))
            log.Warn(log.APIError(), "Could not allow listener settings notifications");

        // Register raw input for ASUS Rog Ally service device
        RAWINPUTDEVICE rid = {};
        if (hidEnabled && Ally::GetRawInputDevice(hDevice, hwnd, &rid))
        {
            RegisterRawInputDevices(&rid, 1, sizeof(rid));
        }

        bool hotkeysRegistered = UpdateHotkeys(hwnd);
        if (!hidEnabled && !hotkeysRegistered && !Config::Launcher.XboxModeChanged)
        {
            DestroyWindow(hwnd);
            return -1;
        }

        log.Trace("Starting Ally HID and hotkey sink window");

        MSG msg;

        bool bModePressed = false;
        Controller controller;
        EventCode pressedKey = Unknown;

        if (Config::Launcher.XboxModeChanged)
        {
            GetGamingExperience().OnExperienseChanged = Config::Launcher.XboxModeChanged;
        }

        while (GetMessage(&msg, NULL, 0, 0))
        {
            switch (msg.message)
            {
            case WM_INPUT:
                OnInput(hidEnabled, hDevice, (HRAWINPUT)msg.lParam, &bModePressed, controller, hwnd, pressedKey);
                break;
            case WM_TIMER:
                OnTimer(hwnd, msg.wParam, pressedKey);
                break;
            case WM_HOTKEY:
                // Ignore scroll notifications still queued after the registrations were released.
                if ((msg.wParam == HotkeyScrollUp || msg.wParam == HotkeyScrollDown) && !controller.HasScrollHotkeys())
                    break;
                OnHotkey((int)msg.wParam);
                break;
            case WM_USER:
                OnUser(hwnd, hidEnabled, hDevice, rid, bModePressed, controller, pressedKey);
                break;
            }
            TranslateMessage(&msg);
            DispatchMessage(&msg);
        }
        FinishPress(hwnd, pressedKey, false);
        ReleaseMode(bModePressed, controller);
        UnregisterHotKey(hwnd, HotkeyEnterFSEWithReboot);
        UnregisterHotKey(hwnd, HotkeyEnterFSENow);
        for (const ControlModeHotkey& hotkey : controlModeHotkeys)
            UnregisterHotKey(hwnd, hotkey.id);
        DestroyWindow(hwnd);
        log.Trace("Exit HID and hotkey sink thread");
        return 0;
    }
#endif

    bool SetACSEFilterOptions(DWORD options)
    {
        ACSEFilter::State state;
        for (int attempt = 0; !state.Open(FILE_MAP_WRITE); ++attempt)
        {
            const DWORD error = GetLastError();
            // A service starting at logon may not have published the mapping yet.
            if (error == ERROR_FILE_NOT_FOUND && attempt < 20 && IsInjectorEnabled())
            {
                Sleep(100);
                continue;
            }
            if (error != ERROR_FILE_NOT_FOUND)
                log.Warn("Could not open ACSE filter state: error %lu", error);
            SetLastError(error);
            return false;
        }
        state.Write(options);
        return true;
    }

    void EnableACSEInjector(bool bEnable)
    {
        bEnable &= IsNativeHandlerEnabled();

        if (!bEnable || IsInjectorEnabled())
        {
            SetACSEFilterOptions(bEnable ? ACSEFilter::Config::AllSuppressionOptions : 0);
            return;
        }

        const std::wstring injectorExe = (Paths::InstallPath() / Constants::InjectorExe);
        SHELLEXECUTEINFOW execute = {};
        execute.cbSize = sizeof(execute);
        execute.fMask = SEE_MASK_NOCLOSEPROCESS | SEE_MASK_NOASYNC;
        execute.lpFile = injectorExe.c_str();
        execute.lpParameters = Constants::CreateServiceArgument;
        execute.nShow = SW_HIDE;
        if (!ShellExecuteExW(&execute))
        {
            log.Error(log.APIError(), "Could not launch injector service operation");
            return;
        }
        if (!execute.hProcess)
        {
            log.Error("Injector service operation returned no process handle");
            return;
        }
        DWORD exitCode = ERROR_GEN_FAILURE;
        if (WaitForSingleObject(execute.hProcess, INFINITE) != WAIT_OBJECT_0 || !GetExitCodeProcess(execute.hProcess, &exitCode))
            log.Error(log.APIError(), "Could not obtain injector service operation result");
        else if (exitCode != ERROR_SUCCESS)
            log.Error("Injector service operation failed: %lu", exitCode);
        else
            SetACSEFilterOptions(ACSEFilter::Config::AllSuppressionOptions);
        CloseHandle(execute.hProcess);
    }

    bool IsNativeHandlerEnabled()
    {
        return 0 != Process::FindFirstByExe(Constants::AsusOptimizationProcess);
    }

    bool IsInjectorEnabled()
    {
        return 0 != Process::FindFirstByExe(Constants::InjectorExe);
    }

    bool UpdateBackground()
    {
        HWND hWnd = FindWindow(Constants::BackgroundWindowClass, L"");
        if (hWnd)
        {
            if (PostMessage(hWnd, WM_USER, 0, 0))
                return true;
            log.Warn(log.APIError(), "Could not notify HID listener of settings changes");
        }
        return false;
    }

    bool EnsureBackground()
    {
        if (Ally::CheckListener())
        {
            log.Debug("Background HID/hotkey listener is not running; starting it\n");
            Elevated::StartBackground();
        }
        return false;
    }

    bool CheckListener()
    {
        return (Config::Launcher.XboxModeChanged || Config::HotkeysEnable ||
            ((Config::AllyHidEnable || Config::AllyHidModeMouse || Config::AllyControlModeHotkeys) && Ally::IsSupported()))
            && FindWindow(Constants::BackgroundWindowClass, NULL) == NULL;
    }

#ifndef ANYFSE_SETTINGS
    bool SetupListener()
    {
        DWORD threadId = 0;
        hHidThread = CreateThread(NULL, 0, Background, NULL, 0, &threadId);
        return hHidThread != NULL;
    }

    bool WaitListener()
    {
        if (hHidThread)
        {
            WaitForSingleObjectEx(hHidThread, 5000, TRUE);
        }
        return true;
    }
#endif
}
