#pragma once

#include "Wizzard.hpp"

namespace AnyFSE::Wizzard::ABI
{
    // Each module constructs and destroys its own C++ objects. All pointers are borrowed for the synchronous call.
    typedef void (WINAPI *Status)(void*, BOOL, const wchar_t*);
    typedef HRESULT (WINAPI *Action)(const void*, WizzardStage, Status, void*);
    typedef HRESULT (WINAPI *Show)(WizzardId, WizzardOption, Action, const void*);
}
