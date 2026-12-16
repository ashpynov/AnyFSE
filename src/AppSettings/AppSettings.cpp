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
#include <exception>
#include "Installer/AppRegister/AppRegister.hpp"
#include "Installer/Wizzard.hpp"
#include "Logging/LogManager.hpp"
#include "Options/Options.hpp"

#pragma comment(lib, "comctl32.lib")
#pragma comment(linker, "\"/manifestdependency:type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")

namespace AnyFSE::App::AppSettings::Settings
{
    int ShowSettings(HINSTANCE hInstance);
}

namespace
{
    namespace w = AnyFSE::Wizzard;

    int RegisterUser()
    {
        const HRESULT result = w::ShowWizzard(w::WizzardId::Register, [](w::WizzardStage stage, const w::StatusCallback& setStatus)
        {
            if (stage != w::WizzardStage::RegisterUser)
                return E_INVALIDARG;
            setStatus(true, L"progressRegisterPackage");
            try
            {
                if (AnyFSE::Installer::Register())
                {
                    setStatus(true, L"");
                    return S_OK;
                }
                LogManager::GetLogger("Register").Error("Registration failed: %lu", GetLastError());
            }
            catch (const std::exception& error)
            {
                LogManager::GetLogger("Register").Error(error, "Registration failed");
            }
            catch (...)
            {
                LogManager::GetLogger("Register").Error("Registration failed");
            }
            setStatus(false, L"");
            return w::E_INSTALATION_ERROR;
        });
        return result == S_OK ? IDOK : result == S_FALSE ? IDCANCEL : -1;
    }
}

__declspec(dllexport)
int WINAPI Main(HINSTANCE hInstance, HINSTANCE, LPWSTR lpCmdLine, int)
{
    try
    {
        opt::Parse(lpCmdLine ? lpCmdLine : L"");
        if (opt::Register())
        {
            if (opt::Silent())
                return AnyFSE::Installer::Register(false) ? ERROR_SUCCESS : (int)GetLastError();
            return RegisterUser();
        }

        if (!AnyFSE::Installer::IsRegistered())
        {
            const int result = RegisterUser();
            if (result != IDOK || !AnyFSE::Installer::IsRegistered())
                return result == -1 ? 1 : IDCANCEL;
        }
        return AnyFSE::App::AppSettings::Settings::ShowSettings(hInstance);
    }
    catch (const std::exception &error)
    {
        LogManager::GetLogger("AnyFSE.UI").Error(error, "UI command failed");
        return ERROR_INSTALL_FAILURE;
    }
    catch (...)
    {
        LogManager::GetLogger("AnyFSE.UI").Error("UI command failed");
        return ERROR_INSTALL_FAILURE;
    }
}

