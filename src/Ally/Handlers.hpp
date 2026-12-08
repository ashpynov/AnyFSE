#pragma once
#include <vector>
#include <string>
#include <functional>
#include <Windows.h>

namespace Ally::Handlers
{
    struct HandlersDefinition
    {
        std::wstring code;
        std::wstring name;
#ifndef ANYFSE_SETTINGS
        std::function<void()> handler;
#endif
    };

    extern std::vector<HandlersDefinition> KnownHandlers;

#ifndef ANYFSE_SETTINGS
    std::function<void()> GetByName(const std::wstring &handleName);

    void SendKeyInput(const std::vector<WORD> &inputs, int delay = 50);

    void TakeScreenShoot();
    void ToggleRecord();
    void ShowKeyboard();
    void ToggleMicrophone();
    void OpenArmouryCrate();
    void OpenAnyFSESettings();
    void OpenGameBar();
    void OpenSteamOverlay();
    void OpenSteamQuickMenu();
    void OpenGameBarComandCenter();
    void OpenComandCenter();
    void OpenComandCenterF24();
    void OpenLibrary();
    void OpenTaskSwitcher();
    void OpenTaskSwitcherAlt();
#endif
}
