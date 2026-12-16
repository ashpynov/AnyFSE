#pragma once

#include <windows.h>

namespace AnyFSE::Installer
{
    bool IsRegistered();
    bool Register(bool startBackground = true);
}
