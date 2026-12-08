#include "DevMode.hpp"

#include <stdexcept>
#include "App/Constants.hpp"
#include "Tools/Admin.hpp"
#include "Tools/Elevated.hpp"
#include "Tools/Registry.hpp"
#include "Logging/LogManager.hpp"

namespace AnyFSE::ToolsEx::DevMode
{
    namespace c = App::Constants;

    Scope::Scope()
        : m_wasEnabled(Registry::ReadDWORD(c::AppModelUnlockRegKey, c::AllowDevelopmentRegValue) == 1)
    {
        SetDevMode(true);
    }

    Scope::~Scope()
    {
        if (m_wasEnabled)
            return;
        const DWORD errorCode = GetLastError();
        try
        {
            SetDevMode(false);
        }
        catch (const std::exception &error)
        {
            LogManager::GetLogger("DevMode").Error(error, "Cannot restore Developer Mode after package registration");
        }
        SetLastError(errorCode);
    }

    void SystemSetDevMode(bool enable)
    {
        if (!Registry::WriteDWORD(c::AppModelUnlockRegKey, c::AllowDevelopmentRegValue, enable ? 1 : 0))
            throw std::runtime_error("Cannot set Developer Mode");
    }

    void SetDevMode(bool enable)
    {
        if (Registry::ReadDWORD(c::AppModelUnlockRegKey, c::AllowDevelopmentRegValue) == (enable ? 1u : 0u))
            return;

        if (Admin::IsRunningAsAdministrator())
            SystemSetDevMode(enable);
        else if (!Elevated::Call(enable ? c::SystemDevModeEnable : c::SystemDevModeDisable, true))
            throw std::runtime_error("Cannot run Developer Mode task");
    }
}
