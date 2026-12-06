#include <windows.h>
#include <shobjidl.h>
#include <objectarray.h>
#include <propkey.h>
#include <propvarutil.h>
#include <filesystem>
#include <exception>

#include "JumpList.hpp"
#include "App/Constants.hpp"
#include "Logging/LogManager.hpp"
#include "Tools/Com.hpp"
#include "Tools/Localization.hpp"
#include "Tools/Paths.hpp"
#include "Tools/Registry.hpp"

#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "propsys.lib")

namespace AnyFSE::App::JumpList
{
    namespace c = App::Constants;
    static Logger log = LogManager::GetLogger("JumpList");

    namespace
    {
        IShellLink* CreateJumpListItem(const wchar_t* arguments, const std::wstring& title, const wchar_t* iconFile)
        {
            const std::wstring executablePath = Paths::GetExeFileName();
            const std::wstring workingDirectory = std::filesystem::path(executablePath).parent_path().wstring();
            const std::wstring iconPath = (std::filesystem::path(workingDirectory) / c::AssetsDirectory / iconFile).wstring();
            IShellLink* link = nullptr;
            IPropertyStore* properties = nullptr;
            PROPVARIANT value = {};
            try
            {
                TRY(CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&link)));
                TRY(link->SetPath(executablePath.c_str()));
                TRY(link->SetArguments(arguments));
                TRY(link->SetWorkingDirectory(workingDirectory.c_str()));
                TRY(link->SetIconLocation(iconPath.c_str(), 0));
                TRY(link->QueryInterface(IID_PPV_ARGS(&properties)));
                TRY(InitPropVariantFromString(title.c_str(), &value));
                TRY(properties->SetValue(PKEY_Title, value));
                TRY(properties->Commit());
            }
            catch (const std::exception& error)
            {
                log.Error(error, "Cannot create JumpList item");
                FREE(link);
            }

            PropVariantClear(&value);
            FREE(properties);
            return link;
        }
    }

    bool RegisterJumpList()
    {
        const bool lightTheme = Registry::ReadDWORD(c::PersonalizeRegKey, c::SystemUsesLightThemeRegValue, 1) != 0;
        const wchar_t* fseIconFile = lightTheme ? c::FullscreenLightIconFile : c::FullscreenIconFile;
        const wchar_t* settingsIconFile = lightTheme ? c::SettingsLightIconFile : c::SettingsIconFile;
        HRESULT comResult = E_FAIL;
        IObjectCollection* tasks = nullptr;
        IObjectArray* taskArray = nullptr;
        IObjectArray* removedItems = nullptr;
        IShellLink* fseItem = nullptr;
        IShellLink* settingsItem = nullptr;
        ICustomDestinationList* jumpList = nullptr;
        UINT slots = 0;
        bool listStarted = false;

        try
        {
            TRY(SetCurrentProcessExplicitAppUserModelID(c::AppUserModelId));
            comResult = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
            if (comResult != RPC_E_CHANGED_MODE)
                TRY(comResult);
            TRY(CoCreateInstance(CLSID_EnumerableObjectCollection, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&tasks)));
            fseItem = CreateJumpListItem(c::EnterFseArgument, Translate(L"jumpListEnterFse"), fseIconFile);
            settingsItem = CreateJumpListItem(c::SettingsArgument, Translate(L"jumpListSettings"), settingsIconFile);
            TRY(fseItem && settingsItem ? S_OK : E_FAIL);
            TRY(tasks->AddObject(fseItem));
            TRY(tasks->AddObject(settingsItem));
            TRY(tasks->QueryInterface(IID_PPV_ARGS(&taskArray)));
            TRY(CoCreateInstance(CLSID_DestinationList, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&jumpList)));
            TRY(jumpList->SetAppID(c::AppUserModelId));
            TRY(jumpList->BeginList(&slots, IID_PPV_ARGS(&removedItems)));
            listStarted = true;
            TRY(jumpList->AddUserTasks(taskArray));
            TRY(jumpList->CommitList());
            listStarted = false;
        }
        catch (const std::exception& error)
        {
            if (listStarted)
                jumpList->AbortList();

            log.Error(error, "Cannot register JumpList");
        }

        FREE(removedItems);
        FREE(jumpList);
        FREE(taskArray);
        FREE(tasks);
        FREE(settingsItem);
        FREE(fseItem);
        UNITIALIZE(comResult);
        return false;
    }
}
