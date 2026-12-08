#pragma once

#include <string>

namespace AnyFSE::ToolsEx::ScheduledTask
{
    void Register(const std::wstring &taskName, const std::wstring &installPath, const std::wstring &arguments, bool runAsSystem = false);
    void Delete(const std::wstring &taskName);
    bool Exists(const std::wstring &taskName);
}
