#pragma once

#include <string>
#include <string_view>

namespace AnyFSE::Options
{
    // Parse once at startup. Parsing again replaces all previously stored options.
    void Parse(std::wstring_view commandLine);
    bool HasParam(const std::wstring &name);
    std::wstring GetParam(const std::wstring &name);

    bool Empty();
    bool Silent();
    bool Update();
    bool Version1();
    bool FSE();
    bool FSENow();
    bool FSEReboot();
    bool Settings();
    bool Register();
    bool Launcher();
    bool AdminApps();
    bool Background();
    std::wstring Event();
    std::wstring Task();
}

namespace opt = AnyFSE::Options;
