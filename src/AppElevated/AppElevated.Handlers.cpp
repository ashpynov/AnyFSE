#include "AppElevated.hpp"
#include <stdexcept>
#include "App/Constants.hpp"
#include "Tools/Registry.hpp"

namespace AnyFSE::AppElevated
{
    namespace c = App::Constants;

    void SystemSetDevMode(bool enable)
    {
        if (!Registry::WriteDWORD(c::AppModelUnlockRegKey, c::AllowDevelopmentRegValue, enable ? 1 : 0))
            throw std::runtime_error("Cannot set Developer Mode");
    }

    bool EnableGamingHandheld()
    {
        const DWORD deviceForm = Registry::ReadDWORD(c::DeviceFormRegKey, c::DeviceFormRegValue, 0);
        if (deviceForm == c::HandheldDeviceForm)
            return true;

        Registry::WriteDWORD(c::DeviceFormRegKey, c::DeviceFormBackupRegValue, deviceForm);
        Registry::WriteDWORD(c::DeviceFormRegKey, c::DeviceFormRegValue, c::HandheldDeviceForm);
        return true;
    }

    bool RestoreGamingPC()
    {
        if (Registry::ReadDWORD(c::DeviceFormRegKey, c::DeviceFormRegValue) != c::HandheldDeviceForm
            || !Registry::ValueExists(c::DeviceFormRegKey, c::DeviceFormBackupRegValue))
            return false;

        const DWORD deviceForm = Registry::ReadDWORD(c::DeviceFormRegKey, c::DeviceFormBackupRegValue, 0);
        if (deviceForm == 0)
            Registry::DeleteValue(c::DeviceFormRegKey, c::DeviceFormRegValue);
        else
            Registry::WriteDWORD(c::DeviceFormRegKey, c::DeviceFormRegValue, deviceForm);

        Registry::DeleteValue(c::DeviceFormRegKey, c::DeviceFormBackupRegValue);
        return true;
    }

    
}
