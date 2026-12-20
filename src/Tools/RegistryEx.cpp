#include "Registry.hpp"
#include <sddl.h>

namespace AnyFSE::Tools::Registry
{
    void CreateKey(const std::wstring &subKey, bool shared)
    {
        std::wstring actualPath;
        const HKEY root = GetRootKey(subKey, actualPath);
        PSECURITY_DESCRIPTOR descriptor = nullptr;
        // Both descriptors block inherited permissions; SYSTEM and administrators have full access.
        ConvertStringSecurityDescriptorToSecurityDescriptor(shared
            ? L"D:P(A;;KA;;;SY)(A;;KA;;;BA)(A;;KRKW;;;WD)" // Everyone can read and write this key.
            : L"O:BAG:BAD:P(A;CI;KA;;;SY)(A;CI;KA;;;BA)(A;CI;KR;;;BU)(A;CI;KR;;;OW)", // Administrators own it; users and owners inherit read access.
            SDDL_REVISION_1, &descriptor, nullptr);
        SECURITY_ATTRIBUTES security{ sizeof(security), descriptor, FALSE };
        HKEY key = nullptr;
        RegCreateKeyEx(root, actualPath.c_str(), 0, nullptr, 0, KEY_ALL_ACCESS, &security, &key, nullptr);
        const SECURITY_INFORMATION information = DACL_SECURITY_INFORMATION | PROTECTED_DACL_SECURITY_INFORMATION
            | (shared ? 0 : OWNER_SECURITY_INFORMATION);
        RegSetKeySecurity(key, information, descriptor);
        RegCloseKey(key);
        LocalFree(descriptor);
    }

}
