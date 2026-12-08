// MIT License
//
// Copyright (c) 2025 Artem Shpynov
//
// Permission is hereby granted, free of charge, to any person obtaining a copy
// of this software and associated documentation files (the "Software"), to deal
// in the Software without restriction, including without limitation the rights
// to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
// copies of the Software, and to permit persons to whom the Software is
// furnished to do so, subject to the following conditions:
//
// The above copyright notice and this permission notice shall be included in all
// copies or substantial portions of the Software.
//
// THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
// IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
// FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
// AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
// LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
// OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
// SOFTWARE.
//


#include <windows.h>
#include <vector>
#include <string>
#include <system_error>
#include "Registry.hpp"

namespace AnyFSE::Tools::Registry
{
    bool KeyExists(const std::wstring &subKey)
    {
        std::wstring actualPath;
        const HKEY root = GetRootKey(subKey, actualPath);
        HKEY key = nullptr;
        const LSTATUS error = RegOpenKeyEx(root, actualPath.c_str(), 0, KEY_QUERY_VALUE, &key);
        if (error == ERROR_FILE_NOT_FOUND || error == ERROR_PATH_NOT_FOUND) return false;
        if (error != ERROR_SUCCESS) throw std::system_error(error, std::system_category(), "Cannot open registry key");
        RegCloseKey(key);
        return true;
    }

    bool HasValues(const std::wstring &subKey)
    {
        std::wstring actualPath;
        const HKEY root = GetRootKey(subKey, actualPath);
        HKEY key = nullptr;
        LSTATUS error = RegOpenKeyEx(root, actualPath.c_str(), 0, KEY_QUERY_VALUE, &key);
        if (error == ERROR_FILE_NOT_FOUND || error == ERROR_PATH_NOT_FOUND) return false;
        if (error != ERROR_SUCCESS) throw std::system_error(error, std::system_category(), "Cannot open registry key");
        DWORD count = 0;
        error = RegQueryInfoKey(key, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, &count, nullptr, nullptr, nullptr, nullptr);
        RegCloseKey(key);
        if (error != ERROR_SUCCESS) throw std::system_error(error, std::system_category(), "Cannot count registry values");
        return count != 0;
    }

    std::vector<std::wstring> ValueNames(const std::wstring &subKey)
    {
        std::wstring actualPath;
        const HKEY root = GetRootKey(subKey, actualPath);
        HKEY key = nullptr;
        std::vector<std::wstring> names;
        if (RegOpenKeyEx(root, actualPath.c_str(), 0, KEY_QUERY_VALUE, &key) != ERROR_SUCCESS) return names;
        for (DWORD index = 0;; ++index)
        {
            wchar_t name[16384]{};
            DWORD length = (DWORD)std::size(name);
            if (RegEnumValue(key, index, name, &length, nullptr, nullptr, nullptr, nullptr) != ERROR_SUCCESS) break;
            names.emplace_back(name, length);
        }
        RegCloseKey(key);
        return names;
    }

    std::vector<std::wstring> SubKeys(const std::wstring &subKey)
    {
        std::vector<std::wstring> result;
        std::wstring actualPath;
        HKEY root = GetRootKey(subKey, actualPath);
        HKEY key = nullptr;
        if (RegOpenKeyEx(root, actualPath.c_str(), 0, KEY_ENUMERATE_SUB_KEYS, &key) != ERROR_SUCCESS) return result;
        for (DWORD index = 0;; ++index)
        {
            wchar_t name[256]{};
            DWORD length = (DWORD)std::size(name);
            const LSTATUS error = RegEnumKeyEx(key, index, name, &length, nullptr, nullptr, nullptr, nullptr);
            if (error == ERROR_NO_MORE_ITEMS) break;
            if (error == ERROR_SUCCESS) result.emplace_back(name, length);
            else break;
        }
        RegCloseKey(key);
        return result;
    }

    HKEY GetRootKey(const std::wstring &subKey, std::wstring &actualPath)
    {
        // Extract root key from subKey (e.g., "HKEY_CURRENT_USER\\Software\\MyApp" -> HKEY_CURRENT_USER)
        size_t pos = subKey.find('\\');
        if (pos == std::wstring::npos)
        {
            actualPath = L"";
            return HKEY_CURRENT_USER; // Default root
        }

        std::wstring root = subKey.substr(0, pos);
        actualPath = subKey.substr(pos + 1);

        if (root == L"HKEY_CURRENT_USER" || root == L"HKCU")
            return HKEY_CURRENT_USER;
        if (root == L"HKEY_LOCAL_MACHINE" || root == L"HKLM")
            return HKEY_LOCAL_MACHINE;
        if (root == L"HKEY_CLASSES_ROOT" || root == L"HKCR")
            return HKEY_CLASSES_ROOT;
        if (root == L"HKEY_USERS")
            return HKEY_USERS;
        if (root == L"HKEY_CURRENT_CONFIG")
            return HKEY_CURRENT_CONFIG;

        // Default to HKEY_CURRENT_USER
        actualPath = subKey;
        return HKEY_CURRENT_USER;
    }

    // Read string from registry
    // static
    std::wstring ReadString(const std::wstring &subKey, const std::wstring &valueName, const std::wstring &defaultValue )
    {
        HKEY hOpenedKey;
        std::wstring result = defaultValue;
        std::wstring actualPath;
        HKEY rootKey = GetRootKey(subKey, actualPath);

        if (RegOpenKeyEx(rootKey, actualPath.c_str(), 0, KEY_READ, &hOpenedKey) == ERROR_SUCCESS)
        {
            DWORD size = 0;
            // Get required buffer size
            if (RegQueryValueEx(hOpenedKey, valueName.c_str(), NULL, NULL, NULL, &size) == ERROR_SUCCESS)
            {
                wchar_t *buffer = new wchar_t[size / sizeof(wchar_t) + 1];
                if (RegQueryValueEx(hOpenedKey, valueName.c_str(), NULL, NULL, (LPBYTE)buffer, &size) == ERROR_SUCCESS)
                {
                    result = buffer;
                }
                delete[] buffer;
            }
            RegCloseKey(hOpenedKey);
        }
        return result;
    }

    // Read DWORD from registry
    //static
    DWORD ReadDWORD(const std::wstring &subKey, const std::wstring &valueName, DWORD defaultValue)
    {
        HKEY hOpenedKey;
        DWORD result = defaultValue;
        DWORD size = sizeof(DWORD);

        std::wstring actualPath;
        HKEY rootKey = GetRootKey(subKey, actualPath);

        if (RegOpenKeyEx(rootKey, actualPath.c_str(), 0, KEY_READ, &hOpenedKey) == ERROR_SUCCESS)
        {
            RegQueryValueEx(hOpenedKey, valueName.c_str(), NULL, NULL, (LPBYTE)&result, &size);
            RegCloseKey(hOpenedKey);
        }
        return result;
    }

    // Read boolean from registry
    //static
    bool ReadBool(const std::wstring &subKey, const std::wstring &valueName, bool defaultValue)
    {
        return ReadDWORD(subKey, valueName, defaultValue ? 1 : 0) != 0;
    }

    bool ValueExists(const std::wstring &subKey, const std::wstring &valueName)
    {
        std::wstring actualPath;
        HKEY rootKey = GetRootKey(subKey, actualPath);
        HKEY hOpenedKey;

        if (RegOpenKeyExW(rootKey, actualPath.c_str(), 0, KEY_QUERY_VALUE, &hOpenedKey) != ERROR_SUCCESS)
        {
            return false;
        }

        LONG result = RegQueryValueExW(hOpenedKey, valueName.c_str(), NULL, NULL, NULL, NULL);
        RegCloseKey(hOpenedKey);
        return result == ERROR_SUCCESS;
    }

    bool WriteString(const std::wstring &subKey, const std::wstring &valueName, const std::wstring &value)
    {
        std::wstring actualPath;
        HKEY rootKey = GetRootKey(subKey, actualPath);

        HKEY hKey;
        LONG result = RegCreateKeyExW(rootKey, actualPath.c_str(), 0, nullptr,
                                      REG_OPTION_NON_VOLATILE, KEY_WRITE, nullptr, &hKey, nullptr);
        if (result != ERROR_SUCCESS)
            return false;

        result = RegSetValueExW(hKey, valueName.c_str(), 0, REG_SZ,
                                reinterpret_cast<const BYTE *>(value.c_str()),
                                (DWORD)((value.size() + 1) * sizeof(wchar_t)));
        RegCloseKey(hKey);

        return (result == ERROR_SUCCESS);
    }

    bool WriteDWORD(const std::wstring &subKey, const std::wstring &valueName, DWORD value, DWORD options)
    {
        std::wstring actualPath;
        HKEY rootKey = GetRootKey(subKey, actualPath);

        HKEY hKey;
        LONG result = RegCreateKeyEx(rootKey, actualPath.c_str(), 0, nullptr, options, KEY_SET_VALUE, nullptr, &hKey, nullptr);
        if (result != ERROR_SUCCESS)
        {
            SetLastError(result);
            return false;
        }

        result = RegSetValueEx(hKey, valueName.c_str(), 0, REG_DWORD,
                                reinterpret_cast<const BYTE *>(&value), sizeof(DWORD));
        RegCloseKey(hKey);
        SetLastError(result);

        return (result == ERROR_SUCCESS);
    }

    bool WriteBool(const std::wstring &subKey, const std::wstring &valueName, bool value)
    {
        return WriteDWORD(subKey, valueName, value ? 1 : 0);
    }

    bool WriteBinary(const std::wstring &subKey, const std::wstring &valueName, const BYTE *data, DWORD size)
    {
        std::wstring actualPath;
        HKEY rootKey = GetRootKey(subKey, actualPath);

        HKEY hKey;
        LONG result = RegCreateKeyExW(rootKey, actualPath.c_str(), 0, nullptr,
                                      REG_OPTION_NON_VOLATILE, KEY_WRITE, nullptr, &hKey, nullptr);
        if (result != ERROR_SUCCESS)
            return false;

        result = RegSetValueExW(hKey, valueName.c_str(), 0, REG_BINARY, data, size);
        RegCloseKey(hKey);

        return (result == ERROR_SUCCESS);
    }

    bool DeleteValue(const std::wstring &subKey, const std::wstring &valueName)
    {
        std::wstring actualPath;
        HKEY rootKey = GetRootKey(subKey, actualPath);

        HKEY hKey;
        LONG result = RegOpenKeyExW(rootKey, actualPath.c_str(), 0, KEY_WRITE, &hKey);
        if (result != ERROR_SUCCESS)
            return false;

        result = RegDeleteValueW(hKey, valueName.c_str());
        RegCloseKey(hKey);

        return (result == ERROR_SUCCESS);
    }

    bool DeleteKey(const std::wstring &subKey)
    {
        std::wstring actualPath;
        HKEY rootKey = GetRootKey(subKey, actualPath);

        // Recursive delete for the key and all subkeys
        return (RegDeleteTreeW(rootKey, actualPath.c_str()) == ERROR_SUCCESS);
    }

}
