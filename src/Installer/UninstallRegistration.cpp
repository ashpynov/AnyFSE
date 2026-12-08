#include "UninstallRegistration.hpp"
#include <filesystem>
#include "Constants.hpp"
#include "App/Constants.hpp"
#include "Tools/Paths.hpp"
#include "Tools/Process.hpp"
#include "Tools/Registry.hpp"
#include "Tools/Unicode.hpp"

#ifndef VER_PRODUCT_NAME
#define VER_PRODUCT_NAME "AnyFSE"
#endif
#ifndef VER_COMPANY_NAME
#define VER_COMPANY_NAME "Artem Shpynov"
#endif

namespace AnyFSE::Installer
{
    namespace
    {
        uint64_t GetDirectorySize(const std::filesystem::path &directory)
        {
            uint64_t total = 0;
            std::error_code error;
            for (std::filesystem::recursive_directory_iterator it(directory, error), end; it != end; it.increment(error))
            {
                if (!error && it->is_regular_file(error)) total += it->file_size(error);
            }
            return total;
        }
    }

    void RegisterUninstall(bool installForAllUsers)
    {
        const wchar_t *key = installForAllUsers ? App::Constants::UninstallAnyFseRegKey : Constants::UninstallUserAnyFseRegKey;
        const std::wstring executable = (Paths::InstallPath() / App::Constants::AnyFseExe).native();
        const std::wstring uninstaller = L"\"" + (Paths::InstallPath() / L"unins000.exe").native() + L"\"";
        const DWORD estimatedSizeKb = (DWORD)((GetDirectorySize(Paths::InstallPath()) + 1023) / 1024);
        Registry::WriteString(key, L"DisplayName", Unicode::to_wstring(VER_PRODUCT_NAME));
        Registry::WriteString(key, L"DisplayVersion", Process::GetFileVersion(executable));
        Registry::WriteString(key, L"Publisher", Unicode::to_wstring(VER_COMPANY_NAME));
        Registry::WriteString(key, L"InstallLocation", Paths::InstallPath());
        Registry::WriteString(key, L"DisplayIcon", executable);
        Registry::WriteString(key, L"UninstallString", uninstaller);
        Registry::WriteString(key, L"QuietUninstallString", uninstaller + L" /s");
        Registry::WriteDWORD(key, L"EstimatedSize", estimatedSizeKb);
        Registry::WriteDWORD(key, L"NoModify", 1);
        Registry::WriteDWORD(key, L"NoRepair", 1);
    }
}
