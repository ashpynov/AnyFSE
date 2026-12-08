#include "doctest.h"
#include <windows.h>
#include <string>
#include "Ally/ACSEfilter/State.hpp"

namespace
{
    int forwardedRequests = 0;
    BOOL WINAPI ForwardDeviceIoControl(HANDLE, DWORD, LPVOID, DWORD, LPVOID, DWORD, LPDWORD, LPOVERLAPPED)
    {
        ++forwardedRequests;
        SetLastError(ERROR_NOT_SUPPORTED);
        return FALSE;
    }
}

// Keep the Win32 replacement in this suite's executable only.
#define DeviceIoControl ForwardDeviceIoControl
#include "../src/Ally/ACSEfilter/DeviceIoControlFilter.cpp"
#undef DeviceIoControl

TEST_CASE("ACSE filter applies each suppression bit independently and observes mask changes")
{
    ACSEFilter::State writer;
    HANDLE mapping = CreateFileMapping(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0, sizeof(DWORD), nullptr);
    REQUIRE(mapping != nullptr);
    HANDLE reader = nullptr;
    REQUIRE(DuplicateHandle(GetCurrentProcess(), mapping, GetCurrentProcess(), &reader, FILE_MAP_READ, FALSE, 0));
    REQUIRE(writer.Attach(mapping, FILE_MAP_WRITE));
    REQUIRE(ACSEFilter::state.Attach(reader, FILE_MAP_READ));
    CHECK(ACSEFilter::state.Read() == 0);

    const DWORD codes[] = {0x38, 0x93, 0xA6, 0xA7, 0xA8};
    for (DWORD mask = 0; mask < 32; ++mask)
    {
        writer.Write(mask);
        for (DWORD bit = 0; bit < 5; ++bit)
        {
            ACSEFilter::AtkButtonRequest request = {0x53564544, 8, 0x00100021, codes[bit]};
            DWORD output = 0xFFFFFFFF;
            DWORD returned = sizeof(output);
            forwardedRequests = 0;
            const BOOL result = ACSEFilter::HookDeviceIoControl((HANDLE)1, 0x0022240C, &request, sizeof(request),
                &output, sizeof(output), &returned, nullptr);
            const bool suppressed = (mask & (1u << bit)) != 0;
            CHECK((result != FALSE) == suppressed);
            CHECK(forwardedRequests == (suppressed ? 0 : 1));
            CHECK(returned == (suppressed ? 0 : sizeof(output)));
            CHECK(output == 0xFFFFFFFF);
        }
    }

    writer.Write(0xFFFFFFE0); // Unknown bits must not suppress a recognized button.
    ACSEFilter::AtkButtonRequest request = {0x53564544, 8, 0x00100021, 0x38};
    DWORD output = 0;
    DWORD returned = sizeof(output);
    CHECK_FALSE(ACSEFilter::HookDeviceIoControl((HANDLE)1, 0x0022240C, &request, sizeof(request),
        &output, sizeof(output), &returned, nullptr));

    writer.Write(ACSEFilter::Config::AllSuppressionOptions);
    SUBCASE("Other button") { request.buttonCode = 0xA5; }
    SUBCASE("Other method") { request.method = 0; }
    SUBCASE("Other device") { request.deviceId = 0; }
    SUBCASE("Other argument size") { request.argumentSize = 0; }
    forwardedRequests = 0;
    CHECK_FALSE(ACSEFilter::HookDeviceIoControl((HANDLE)1, 0x0022240C, &request, sizeof(request),
        &output, sizeof(output), &returned, nullptr));
    CHECK(forwardedRequests == 1);
}

TEST_CASE("Shared suppression state survives its creator and can be reopened without resetting the mask")
{
    const std::wstring name = L"Local\\AnyFSE.ACSEFilter.Test." + std::to_wstring(GetCurrentProcessId());
    ACSEFilter::State reader;
    {
        ACSEFilter::State creator;
        HANDLE mapping = CreateFileMapping(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0, sizeof(DWORD), name.c_str());
        REQUIRE(mapping != nullptr);
        REQUIRE(creator.Attach(mapping, FILE_MAP_WRITE));
        REQUIRE(reader.Attach(OpenFileMapping(FILE_MAP_READ, FALSE, name.c_str()), FILE_MAP_READ));
        CHECK(reader.Read() == 0);
        creator.Write(ACSEFilter::Config::COMMAND_CENTER);
    }
    CHECK(reader.Read() == ACSEFilter::Config::COMMAND_CENTER);
    {
        ACSEFilter::State replacement;
        HANDLE mapping = CreateFileMapping(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0, sizeof(DWORD), name.c_str());
        REQUIRE(mapping != nullptr);
        CHECK(GetLastError() == ERROR_ALREADY_EXISTS);
        REQUIRE(replacement.Attach(mapping, FILE_MAP_WRITE));
        CHECK(replacement.Read() == ACSEFilter::Config::COMMAND_CENTER);
        replacement.Write(ACSEFilter::Config::LIBRARY);
    }
    CHECK(reader.Read() == ACSEFilter::Config::LIBRARY);
}
