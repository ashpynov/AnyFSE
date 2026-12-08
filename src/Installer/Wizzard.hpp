#pragma once

#include <windows.h>
#include <filesystem>
#include <functional>
#include <string>

namespace AnyFSE::Wizzard
{
    enum class WizzardId { Register, Uninstall, UninstallProgress, Install, Update };
    enum class WizzardStage { InstallAll, UninstallUser, UninstallAll, RegisterUser, InstallUser };
    enum class WizzardOption { None, OnlyAll, InstallForAllUsers };

    inline constexpr HRESULT E_INSTALATION_ERROR = HRESULT_FROM_WIN32(ERROR_INSTALL_FAILURE);

    // A new key starts a step. An empty key completes the active step with the supplied status.
    typedef std::function<void(bool, const std::wstring&)> StatusCallback;
    typedef std::function<HRESULT(WizzardStage, const StatusCallback&)> ActionCallback;

    // S_OK: done, S_FALSE: close without a completion page, E_INSTALATION_ERROR: show failure.
    HRESULT ShowWizzard(WizzardId id, const ActionCallback& action, WizzardOption option = WizzardOption::None);
    HRESULT ShowWizzard(const std::filesystem::path& directory, WizzardId id, const ActionCallback& action, WizzardOption option = WizzardOption::None);
}
