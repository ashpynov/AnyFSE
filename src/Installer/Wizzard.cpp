#include "Wizzard.ABI.hpp"
#include "App/Constants.hpp"
#include "Tools/Paths.hpp"

namespace AnyFSE::Wizzard
{
    namespace
    {
        constexpr char EntryPoint[] = "ShowWizzard";

        HRESULT WINAPI Invoke(const void* context, WizzardStage stage, ABI::Status status, void* receiver) noexcept
        {
            try
            {
                const ActionCallback& action = *(const ActionCallback*)context;
                return action(stage, [=](bool success, const std::wstring& key) { status(receiver, success, key.c_str()); });
            }
            catch (...)
            {
                return E_INSTALATION_ERROR;
            }
        }
    }

    HRESULT ShowWizzard(WizzardId id, const ActionCallback& action, WizzardOption option)
    {
        return ShowWizzard(Paths::ExePath(), id, action, option);
    }

    HRESULT ShowWizzard(const std::filesystem::path& directory, WizzardId id, const ActionCallback& action, WizzardOption option)
    {
        if (!action || !directory.is_absolute())
            return E_INVALIDARG;

        const std::filesystem::path path = directory / App::Constants::AnyFseUiDll;
        HMODULE module = LoadLibraryEx(path.c_str(), nullptr, LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_SYSTEM32);
        if (!module)
            return HRESULT_FROM_WIN32(GetLastError());

        const ABI::Show show = (ABI::Show)GetProcAddress(module, EntryPoint);
        const HRESULT result = show ? show(id, option, Invoke, &action) : HRESULT_FROM_WIN32(GetLastError());
        FreeLibrary(module);
        return result;
    }
}
