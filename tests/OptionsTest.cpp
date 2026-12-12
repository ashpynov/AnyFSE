#include "doctest.h"
#include "Options/Options.hpp"
#include "App/Constants.hpp"

TEST_CASE("Installer and uninstaller flags match complete parameter names")
{
    opt::Parse(AnyFSE::App::Constants::UninstallerUpdateArguments);
    CHECK(opt::Silent());
    CHECK(opt::Update());
    CHECK(opt::Version1());
    opt::Parse(L"/S /AUTOUPDATE");
    CHECK(opt::Silent());
    CHECK(opt::Update());
    opt::Parse(L"/ s / u");
    CHECK(opt::Silent());
    CHECK(opt::Update());
    opt::Parse(L"/silent");
    CHECK(opt::Silent());
    opt::Parse(L"/settings /unknown /v10 /autoupdateExtra");
    CHECK_FALSE(opt::Silent());
    CHECK_FALSE(opt::Update());
    CHECK_FALSE(opt::Version1());
}

TEST_CASE("FSE options distinguish confirmation, immediate entry and reboot")
{
    opt::Parse(L"/FSE");
    CHECK(opt::FSE());
    CHECK_FALSE(opt::FSENow());
    CHECK_FALSE(opt::FSEReboot());
    opt::Parse(L"anyfse:///FSENow?extra");
    CHECK_FALSE(opt::FSE());
    CHECK(opt::FSENow());
    CHECK_FALSE(opt::FSEReboot());
    opt::Parse(L"/FSEReboot");
    CHECK_FALSE(opt::FSE());
    CHECK_FALSE(opt::FSENow());
    CHECK(opt::FSEReboot());
}

TEST_CASE("Named application options and task values share parsed state")
{
    opt::Parse(L"/Register /Settings /Launcher /AdminApps /Background /TASK=HasRegistration /EVENT=Request");
    CHECK(opt::Register());
    CHECK(opt::Settings());
    CHECK(opt::Launcher());
    CHECK(opt::AdminApps());
    CHECK(opt::Background());
    CHECK(opt::Task() == L"HasRegistration");
    CHECK(opt::Event() == L"Request");
    opt::Parse(L"");
    CHECK(opt::Empty());
    CHECK_FALSE(opt::Register());
    CHECK_FALSE(opt::Settings());
    CHECK_FALSE(opt::Launcher());
    CHECK_FALSE(opt::AdminApps());
    CHECK_FALSE(opt::Background());
    CHECK(opt::Task().empty());
    CHECK(opt::Event().empty());
    opt::Parse(L"/unrelated");
    CHECK_FALSE(opt::Empty());
}

TEST_CASE("Options distinguish flags, empty values and absent names")
{
    opt::Parse(L"/param=value /param2 /param3 /param4=");
    CHECK(opt::GetParam(L"param") == L"value");
    for (const wchar_t *name : {L"param2", L"param3", L"param4"})
    {
        CHECK(opt::HasParam(name));
        CHECK(opt::GetParam(name).empty());
    }
    CHECK_FALSE(opt::HasParam(L"missing"));
    CHECK(opt::GetParam(L"missing").empty());
}

TEST_CASE("Protocol prefixes and slash, query and ampersand delimiters are accepted")
{
    opt::Parse(L"anyfse:///param?second=two&third=three/fourth");
    CHECK(opt::HasParam(L"param"));
    CHECK(opt::GetParam(L"second") == L"two");
    CHECK(opt::GetParam(L"third") == L"three");
    CHECK(opt::HasParam(L"fourth"));
    CHECK_FALSE(opt::HasParam(L"anyfse:"));
    CHECK_FALSE(opt::HasParam(L""));
    opt::Parse(L"anyfse:///param");
    CHECK(opt::HasParam(L"param"));
}

TEST_CASE("Whitespace is trimmed and empty names are discarded")
{
    opt::Parse(L" / \t name \r\n = \t value with spaces \r\n & flag \t / =ignored ? /empty= \t &");
    CHECK(opt::GetParam(L"name") == L"value with spaces");
    CHECK(opt::HasParam(L"flag"));
    CHECK(opt::HasParam(L"empty"));
    CHECK(opt::GetParam(L"empty").empty());
    CHECK_FALSE(opt::HasParam(L""));
    CHECK_FALSE(opt::HasParam(L" \t "));
    CHECK_FALSE(opt::HasParam(L"ignored"));
}

TEST_CASE("Names ignore case, values preserve case and equals signs, and last occurrence wins")
{
    opt::Parse(L"/Name=First&NAME=Second=A=B/flag=value/FLAG");
    CHECK(opt::HasParam(L"nAmE"));
    CHECK(opt::GetParam(L" name ") == L"Second=A=B");
    CHECK(opt::HasParam(L"flag"));
    CHECK(opt::GetParam(L"flag").empty());
}

TEST_CASE("Wide parameters preserve Unicode and text before the first delimiter is ignored")
{
    opt::Parse(L"ignored /\u0438\u043c\u044f=\u0437\u043d\u0430\u0447\u0435\u043d\u0438\u0435");
    CHECK(opt::GetParam(L"\u0438\u043c\u044f") == L"\u0437\u043d\u0430\u0447\u0435\u043d\u0438\u0435");
    CHECK_FALSE(opt::HasParam(L"ignored"));
    for (const wchar_t *text : {L"", L"name=value", L"///??&&"})
    {
        opt::Parse(text);
        CHECK_FALSE(opt::HasParam(L""));
        CHECK_FALSE(opt::HasParam(L"name"));
    }
}
