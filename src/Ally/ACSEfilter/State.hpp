#pragma once

#include <windows.h>
#include "../../App/Constants.hpp"

namespace ACSEFilter
{
    // The mapping contains one aligned DWORD, not a serialized structure.
    // MSVC x64 volatile accesses perform actual aligned loads/stores; the mask publishes no other data.
    class State
    {
    private:
        HANDLE mapping = nullptr;
        volatile DWORD* mask = nullptr;

    public:
        State() = default;
        State(const State&) = delete;
        State& operator=(const State&) = delete;

        ~State()
        {
            if (mask) UnmapViewOfFile((const void*)mask);
            if (mapping) CloseHandle(mapping);
        }

        // Takes ownership of the handle, including on failure.
        bool Attach(HANDLE handle, DWORD access)
        {
            if (!handle) return false;
            volatile DWORD* view = (volatile DWORD*)MapViewOfFile(handle, access, 0, 0, sizeof(DWORD));
            if (!view)
            {
                const DWORD error = GetLastError();
                CloseHandle(handle);
                SetLastError(error);
                return false;
            }
            if (mask) UnmapViewOfFile((const void*)mask);
            if (mapping) CloseHandle(mapping);
            mapping = handle;
            mask = view;
            return true;
        }

        bool Open(DWORD access)
        {
            return Attach(OpenFileMapping(access, FALSE, Constants::AcseFilterStateName), access);
        }

        DWORD Read() const { return mask ? *mask : 0; }
        void Write(DWORD value) { *mask = value; }
    };
}
