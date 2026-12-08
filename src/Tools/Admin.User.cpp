#include "Admin.hpp"
#include <system_error>

namespace AnyFSE::Tools::Admin
{
    bool IsAdminGroupUser()
    {
        HANDLE tokenHandle = nullptr;
        if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &tokenHandle))
            throw std::system_error(static_cast<int>(GetLastError()), std::system_category(), "Cannot open the current user token");

        TOKEN_ELEVATION_TYPE elevationType = TokenElevationTypeDefault;
        TOKEN_ELEVATION elevation{};
        DWORD size = 0;
        const BOOL success = GetTokenInformation(tokenHandle, TokenElevationType, &elevationType, sizeof(elevationType), &size)
            && GetTokenInformation(tokenHandle, TokenElevation, &elevation, sizeof(elevation), &size);
        const DWORD error = success ? ERROR_SUCCESS : GetLastError();
        CloseHandle(tokenHandle);
        if (!success)
            throw std::system_error(static_cast<int>(error), std::system_category(), "Cannot read user token elevation");

        return elevationType == TokenElevationTypeLimited || elevationType == TokenElevationTypeFull || elevation.TokenIsElevated != 0;
    }
}
