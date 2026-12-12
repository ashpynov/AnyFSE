#pragma once

#include <windows.h>

namespace AnyFSE::App
{
    bool IsRegistered();
    bool Register(bool startBackground = true);
    // Returns IDOK only after successful registration and acknowledgment of Done.
    INT_PTR ShowRegisterDialog(HWND parent = nullptr);
}
