#pragma once

#include <windows.h>

namespace AnyFSE::App::ShellWindow
{
    // Undocumented ImmersiveShell API. Requires COM initialized on the calling thread.
    HRESULT SwitchTo(HWND window);
}

namespace ShellWindow = AnyFSE::App::ShellWindow;
