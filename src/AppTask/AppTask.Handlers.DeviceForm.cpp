#include "AppTask.hpp"
#include "App/Constants.hpp"
#include "Tools/Registry.hpp"

namespace AnyFSE::AppTask
{
    namespace c = App::Constants;

    HRESULT EnableGamingHandheld()
    {
        const DWORD deviceForm = Registry::ReadDWORD(c::DeviceFormRegKey, c::DeviceFormRegValue, 0);
        if (deviceForm != c::HandheldDeviceForm)
        {
            Registry::WriteDWORD(c::DeviceFormRegKey, c::DeviceFormBackupRegValue, deviceForm);
            Registry::WriteDWORD(c::DeviceFormRegKey, c::DeviceFormRegValue, c::HandheldDeviceForm);
        }
        return S_OK;
    }

    HRESULT RestoreGamingPC()
    {
        if (Registry::ReadDWORD(c::DeviceFormRegKey, c::DeviceFormRegValue) != c::HandheldDeviceForm
            || !Registry::ValueExists(c::DeviceFormRegKey, c::DeviceFormBackupRegValue))
            return S_FALSE;

        const DWORD deviceForm = Registry::ReadDWORD(c::DeviceFormRegKey, c::DeviceFormBackupRegValue, 0);
        if (deviceForm == 0)
            Registry::DeleteValue(c::DeviceFormRegKey, c::DeviceFormRegValue);
        else
            Registry::WriteDWORD(c::DeviceFormRegKey, c::DeviceFormRegValue, deviceForm);

        Registry::DeleteValue(c::DeviceFormRegKey, c::DeviceFormBackupRegValue);
        return S_OK;
    }
}
