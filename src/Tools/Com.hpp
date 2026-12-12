#pragma once

#include <objbase.h>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>

#define TRY(expression) AnyFSE::Tools::Com::CheckResult((expression))
#define TRY_IGNORE(command, error) AnyFSE::Tools::Com::CheckResult((command), HRESULT_FROM_WIN32(error))

namespace AnyFSE::Tools::Com
{
    inline void CheckResult(HRESULT result)
    {
        if (FAILED(result))
            throw std::runtime_error("HRESULT error: " + std::to_string(static_cast<unsigned long>(result)));
    }

    inline void CheckResult(HRESULT result, HRESULT ignoredResult)
    {
        if (result != ignoredResult) CheckResult(result);
    }

    template <typename T>
    class Ptr
    {
        T *m_pointer = nullptr;

    public:
        Ptr() = default;
        ~Ptr() { if (m_pointer) m_pointer->Release(); }

        Ptr(const Ptr &) = delete;
        Ptr &operator=(const Ptr &) = delete;

        Ptr(Ptr &&other) noexcept : m_pointer(std::exchange(other.m_pointer, nullptr)) {}

        Ptr &operator=(Ptr &&other) noexcept
        {
            if (this != std::addressof(other))
            {
                if (m_pointer) m_pointer->Release();
                m_pointer = std::exchange(other.m_pointer, nullptr);
            }
            return *this;
        }

        T *Get() const noexcept { return m_pointer; }
        T *operator->() const noexcept { return m_pointer; }
        explicit operator bool() const noexcept { return m_pointer != nullptr; }

        // COM output parameter: release the previous interface before receiving another one.
        T **operator&() noexcept
        {
            if (m_pointer) m_pointer->Release();
            m_pointer = nullptr;
            return &m_pointer;
        }

        template <typename U>
        HRESULT As(U **result) const noexcept
        {
            if (!result) return E_POINTER;
            *result = nullptr;
            return m_pointer ? m_pointer->QueryInterface(IID_PPV_ARGS(result)) : E_POINTER;
        }
    };

    class Scope
    {
        HRESULT m_result;

    public:
        Scope() : m_result(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED))
        {
            if (m_result != RPC_E_CHANGED_MODE)
                TRY(m_result);
        }

        ~Scope()
        {
            if (SUCCEEDED(m_result))
                CoUninitialize();
        }

        Scope(const Scope &) = delete;
        Scope &operator=(const Scope &) = delete;
    };
}

namespace Com = AnyFSE::Tools::Com;
