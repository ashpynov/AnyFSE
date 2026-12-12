#pragma once

#include <guiddef.h>
#include <string_view>

namespace AnyFSE::AppTask::Constants
{
    inline constexpr std::wstring_view EventArgument = L" /event-";
    inline constexpr GUID TaskHandlerClassId = {0x7373905f, 0xbbc8, 0x4fbc, {0xa4, 0x41, 0xb0, 0x59, 0x19, 0x43, 0xcb, 0xc5}};
    inline constexpr wchar_t TaskHandlerClassIdText[] = L"{7373905F-BBC8-4FBC-A441-B0591943CBC5}";
    inline constexpr wchar_t TaskHandlerRegKey[] = L"HKEY_LOCAL_MACHINE\\SOFTWARE\\Classes\\CLSID\\{7373905F-BBC8-4FBC-A441-B0591943CBC5}";
    inline constexpr wchar_t TaskHandlerAppIdRegKey[] = L"HKEY_LOCAL_MACHINE\\SOFTWARE\\Classes\\AppID\\{7373905F-BBC8-4FBC-A441-B0591943CBC5}";
    inline constexpr wchar_t AppIdRegValue[] = L"AppID";
    inline constexpr wchar_t DllSurrogateRegValue[] = L"DllSurrogate";
    inline constexpr wchar_t InprocServerSubKey[] = L"\\InprocServer32";
    inline constexpr wchar_t ThreadingModelRegValue[] = L"ThreadingModel";
    inline constexpr wchar_t ThreadingModel[] = L"Both";
}
