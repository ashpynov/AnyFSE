#include "ScheduledTask.hpp"

#include <windows.h>
#include <taskschd.h>
#include <comdef.h>
#include <wrl/client.h>
#include <filesystem>
#include <stdexcept>
#include "App/Constants.hpp"

#pragma comment(lib, "taskschd.lib")
#pragma comment(lib, "comsuppw.lib")
#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "oleaut32.lib")

namespace AnyFSE::ToolsEx::ScheduledTask
{
    namespace c = App::Constants;
    namespace wrl = Microsoft::WRL;

    namespace
    {
        void Check(HRESULT result)
        {
            if (FAILED(result))
            {
                throw std::runtime_error("AnyFSE scheduled task error: " + std::to_string(static_cast<unsigned long>(result)));
            }
        }

        class ComScope
        {
            HRESULT m_result;

        public:
            ComScope() : m_result(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED))
            {
                if (m_result != RPC_E_CHANGED_MODE)
                {
                    Check(m_result);
                }
            }

            ~ComScope()
            {
                if (SUCCEEDED(m_result))
                {
                    CoUninitialize();
                }
            }
        };

        wrl::ComPtr<ITaskService> Connect()
        {
            wrl::ComPtr<ITaskService> service;
            Check(CoCreateInstance(CLSID_TaskScheduler, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&service)));
            Check(service->Connect(_variant_t(), _variant_t(), _variant_t(), _variant_t()));
            return service;
        }
    }

    void RegisterAnyFSETask(const std::wstring &installPath)
    {
        ComScope com;
        auto service = Connect();
        wrl::ComPtr<ITaskFolder> folder;
        Check(service->GetFolder(_bstr_t(c::TaskSchedulerRoot), &folder));

        wrl::ComPtr<ITaskDefinition> task;
        Check(service->NewTask(0, &task));

        wrl::ComPtr<IPrincipal> principal;
        Check(task->get_Principal(&principal));
        Check(principal->put_GroupId(_bstr_t(c::AnyFseTaskGroupSid)));
        Check(principal->put_RunLevel(TASK_RUNLEVEL_HIGHEST));

        // No triggers: RunEx selects the requesting user's session.
        wrl::ComPtr<ITaskSettings> settings;
        Check(task->get_Settings(&settings));
        Check(settings->put_Priority(4)); // Normal process priority.
        Check(settings->put_Enabled(VARIANT_TRUE));
        Check(settings->put_AllowDemandStart(VARIANT_TRUE));
        Check(settings->put_DisallowStartIfOnBatteries(VARIANT_FALSE));
        Check(settings->put_StopIfGoingOnBatteries(VARIANT_FALSE));
        Check(settings->put_MultipleInstances(TASK_INSTANCES_IGNORE_NEW));

        wrl::ComPtr<IActionCollection> actions;
        Check(task->get_Actions(&actions));
        wrl::ComPtr<IAction> action;
        Check(actions->Create(TASK_ACTION_EXEC, &action));
        wrl::ComPtr<IExecAction> exec;
        Check(action.As(&exec));
        const std::wstring executable = (std::filesystem::path(installPath) / c::AnyFseExe).wstring();
        Check(exec->put_Path(_bstr_t(executable.c_str())));
        Check(exec->put_Arguments(_bstr_t(c::AnyFseTaskArgument)));
        Check(exec->put_WorkingDirectory(_bstr_t(installPath.c_str())));

        // Users may read/run the task; only administrators and SYSTEM may change it.
        wrl::ComPtr<IRegisteredTask> registered;
        Check(folder->RegisterTaskDefinition(_bstr_t(c::AnyFseTaskName), task.Get(), TASK_CREATE_OR_UPDATE | TASK_DONT_ADD_PRINCIPAL_ACE,
            _variant_t(c::AnyFseTaskGroupSid), _variant_t(), TASK_LOGON_GROUP, _variant_t(c::AnyFseTaskSecurityDescriptor), &registered));
    }

    void DeleteAnyFSETask()
    {
        ComScope com;
        auto service = Connect();
        wrl::ComPtr<ITaskFolder> folder;
        Check(service->GetFolder(_bstr_t(c::TaskSchedulerRoot), &folder));
        const HRESULT result = folder->DeleteTask(_bstr_t(c::AnyFseTaskName), 0);
        if (result != HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND))
        {
            Check(result);
        }
    }
}
