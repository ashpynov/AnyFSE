#pragma once

#include <string>

namespace AnyFSE::Installer::ScheduledTask
{
    void Register(const std::wstring &taskName, const std::wstring &installPath, bool runAsSystem = false);
    void Delete(const std::wstring &taskName);
    bool Exists(const std::wstring &taskName);
}
