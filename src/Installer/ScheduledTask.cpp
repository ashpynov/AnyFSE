#include "ScheduledTask.hpp"

#include <windows.h>
#include <taskschd.h>
#include <comdef.h>
#include <filesystem>
#include <stdexcept>
#include "App/Constants.hpp"
#include "Tools/Com.hpp"
#include "Logging/LogManager.hpp"

#pragma comment(lib, "taskschd.lib")
#pragma comment(lib, "comsuppw.lib")
#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "oleaut32.lib")

namespace AnyFSE::Installer::ScheduledTask
{
    namespace c = App::Constants;

    constexpr wchar_t AnyFseTaskArgument[] = L"/task=$(Arg0) /event=$(Arg1)";
    constexpr wchar_t SystemAccountSid[] = L"S-1-5-18";
    constexpr wchar_t UsersGroupSid[] = L"S-1-5-32-545";
    constexpr wchar_t TaskSecurityDescriptor[] = L"D:P(A;;GA;;;SY)(A;;GA;;;BA)(A;;GRGX;;;BU)";

    static Com::Ptr<ITaskService> Connect()
    {
        Com::Ptr<ITaskService> service;
        TRY(CoCreateInstance(CLSID_TaskScheduler, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&service)));
        TRY(service->Connect(_variant_t(), _variant_t(), _variant_t(), _variant_t()));
        return service;
    }

    static void ConfigureDefinition(ITaskDefinition *task, const std::wstring &installPath, bool runAsSystem)
    {
        const wchar_t *accountSid = runAsSystem ? SystemAccountSid : UsersGroupSid;
        const TASK_LOGON_TYPE logonType = runAsSystem ? TASK_LOGON_SERVICE_ACCOUNT : TASK_LOGON_GROUP;
        const std::wstring executable = (std::filesystem::path(installPath) / c::AnyFseExe).wstring();
        Com::Ptr<IPrincipal> principal;
        Com::Ptr<ITaskSettings> settings;
        Com::Ptr<ITriggerCollection> triggers;
        Com::Ptr<ITrigger> trigger;
        Com::Ptr<ISessionStateChangeTrigger> session;
        Com::Ptr<IActionCollection> actions;
        Com::Ptr<IAction> action;
        Com::Ptr<IExecAction> executableAction;

        TRY(task->get_Principal(&principal));
        if (runAsSystem)
        {
            TRY(principal->put_UserId(_bstr_t(accountSid)));
            TRY(principal->put_LogonType(logonType));
        }
        else
            TRY(principal->put_GroupId(_bstr_t(accountSid)));

        TRY(principal->put_RunLevel(TASK_RUNLEVEL_HIGHEST));

        TRY(task->get_Settings(&settings));
        TRY(settings->put_Priority(4));
        TRY(settings->put_Enabled(VARIANT_TRUE));
        TRY(settings->put_AllowDemandStart(VARIANT_TRUE));
        TRY(settings->put_DisallowStartIfOnBatteries(VARIANT_FALSE));
        TRY(settings->put_StopIfGoingOnBatteries(VARIANT_FALSE));
        TRY(settings->put_MultipleInstances(TASK_INSTANCES_QUEUE));

        if (!runAsSystem)
        {
            TRY(task->get_Triggers(&triggers));
            TRY(triggers->Create(TASK_TRIGGER_LOGON, &trigger));
            TRY(triggers->Create(TASK_TRIGGER_SESSION_STATE_CHANGE, &trigger));
            TRY(trigger.As(&session));
            TRY(session->put_StateChange(TASK_CONSOLE_CONNECT));
        }

        TRY(task->get_Actions(&actions));
        TRY(actions->Create(TASK_ACTION_EXEC, &action));
        TRY(action.As(&executableAction));
        TRY(executableAction->put_Path(_bstr_t(executable.c_str())));
        TRY(executableAction->put_Arguments(_bstr_t(AnyFseTaskArgument)));
        TRY(executableAction->put_WorkingDirectory(_bstr_t(installPath.c_str())));
    }

    bool Register(const std::wstring &taskName, const std::wstring &installPath, bool runAsSystem)
    {
        try
        {
            const wchar_t *accountSid = runAsSystem ? SystemAccountSid : UsersGroupSid;
            const TASK_LOGON_TYPE logonType = runAsSystem ? TASK_LOGON_SERVICE_ACCOUNT : TASK_LOGON_GROUP;

            Com::Scope com;
            Com::Ptr<ITaskFolder> folder;
            Com::Ptr<ITaskDefinition> task;
            Com::Ptr<IRegisteredTask> registered;

            const Com::Ptr<ITaskService> service = Connect();
            TRY(service->GetFolder(_bstr_t(c::TaskSchedulerRoot), &folder));
            TRY(service->NewTask(0, &task));

            ConfigureDefinition(task.Get(), installPath, runAsSystem);

            // Users may read/run either task; only administrators and SYSTEM may change them.
            TRY(folder->RegisterTaskDefinition(_bstr_t(taskName.c_str()), task.Get(), TASK_CREATE_OR_UPDATE | TASK_DONT_ADD_PRINCIPAL_ACE,
                _variant_t(accountSid), _variant_t(), logonType, _variant_t(TaskSecurityDescriptor), &registered));
            return true;
        }
        catch (const _com_error &error)
        {
            LogManager::GetLogger("ScheduledTask").Error("Cannot register task %ls: HRESULT 0x%08lX", taskName.c_str(), (unsigned long)error.Error());
        }
        catch (const std::exception &error)
        {
            LogManager::GetLogger("ScheduledTask").Error(error, "Cannot register task %ls", taskName.c_str());
        }
        catch (...)
        {
            LogManager::GetLogger("ScheduledTask").Error("Cannot register task %ls: unknown exception", taskName.c_str());
        }
        SetLastError(ERROR_INSTALL_FAILURE);
        return false;
    }

    bool Exists(const std::wstring &taskName)
    {
        Com::Scope com;
        Com::Ptr<ITaskFolder> folder;
        Com::Ptr<IRegisteredTask> task;
        const Com::Ptr<ITaskService> service = Connect();

        TRY(service->GetFolder(_bstr_t(c::TaskSchedulerRoot), &folder));
        TRY_IGNORE(folder->GetTask(_bstr_t(taskName.c_str()), &task), ERROR_FILE_NOT_FOUND);
        return (bool)task;
    }

    void Delete(const std::wstring &taskName)
    {
        Com::Scope com;
        Com::Ptr<ITaskFolder> folder;

        const Com::Ptr<ITaskService> service = Connect();

        TRY(service->GetFolder(_bstr_t(c::TaskSchedulerRoot), &folder));
        TRY_IGNORE(folder->DeleteTask(_bstr_t(taskName.c_str()), 0), ERROR_FILE_NOT_FOUND);
    }

}
