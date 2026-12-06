#pragma once

#include <windows.h>
#include <stdexcept>
#include <string>

#define TRY(call) do { \
    const HRESULT comCallResult = (call); \
    if (FAILED(comCallResult)) \
        throw std::runtime_error(std::string(#call) + ": " + std::to_string(static_cast<unsigned long>(comCallResult))); \
} while (false)

#define FREE(value) do { \
    if (value) { (value)->Release(); (value) = nullptr; } \
} while (false)

#define UNITIALIZE(COM_RESULT) do { \
    if (SUCCEEDED(COM_RESULT)) CoUninitialize(); \
} while (false)
