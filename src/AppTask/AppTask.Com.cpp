#include "AppTask.hpp"
#include "Constants.hpp"

#include <taskschd.h>
#include <atomic>
#include <memory>
#include <new>
#include "Tools/Com.hpp"

#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "oleaut32.lib")

namespace AnyFSE::AppTask
{
    static std::atomic<ULONG> s_objects{0};
    static std::atomic<ULONG> s_serverLocks{0};

    class TaskHandler final : public ITaskHandler
    {
        std::atomic<ULONG> m_references{1};
        std::atomic<bool> m_started{false};
        std::atomic<bool> m_cancelled{false};
        std::atomic<HRESULT> m_result{E_PENDING};

        struct Work
        {
            TaskHandler *handler;
            Com::Ptr<IGlobalInterfaceTable> interfaces;
            DWORD statusCookie = 0;
            HMODULE module = nullptr;
            bool ownsReference = false;
            std::wstring data;

            explicit Work(TaskHandler *owner) : handler(owner) {}
            ~Work()
            {
                if (statusCookie) interfaces->RevokeInterfaceFromGlobal(statusCookie);
                if (ownsReference) handler->Release();
                if (module) FreeLibrary(module);
            }
        };

        static void CALLBACK Execute(PTP_CALLBACK_INSTANCE instance, void *context)
        {
            Work *rawWork = static_cast<Work *>(context);
            // Keep the DLL loaded until the thread-pool callback has completely returned.
            FreeLibraryWhenCallbackReturns(instance, rawWork->module);
            rawWork->module = nullptr;
            bool workOwned = false;
            try
            {
                Com::Scope com;
                const std::unique_ptr<Work> work(rawWork);
                workOwned = true;
                Com::Ptr<ITaskHandlerStatus> status;
                HRESULT result = E_FAIL;

                TRY(work->interfaces->GetInterfaceFromGlobal(work->statusCookie, IID_PPV_ARGS(&status)));
                try
                {
                    result = work->handler->m_cancelled ? HRESULT_FROM_WIN32(ERROR_CANCELLED)
                        : HRESULT_FROM_WIN32(Run(work->data));
                    if (work->handler->m_cancelled) result = HRESULT_FROM_WIN32(ERROR_CANCELLED);
                }
                catch (...) { result = E_FAIL; }
                work->handler->m_result = result;
                TRY(status->TaskCompleted(result));
            }
            catch (...)
            {
                if (!workOwned)
                {
                    const std::unique_ptr<Work> cleanup(rawWork);
                }
            }
        }

    public:
        TaskHandler() { ++s_objects; }
        ~TaskHandler() { --s_objects; }

        HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid, void **result) override
        {
            if (!result) return E_POINTER;
            *result = nullptr;
            if (iid != IID_IUnknown && iid != __uuidof(ITaskHandler)) return E_NOINTERFACE;
            *result = static_cast<ITaskHandler *>(this);
            AddRef();
            return S_OK;
        }

        ULONG STDMETHODCALLTYPE AddRef() override { return ++m_references; }
        ULONG STDMETHODCALLTYPE Release() override
        {
            const ULONG references = --m_references;
            if (!references) delete this;
            return references;
        }

        HRESULT STDMETHODCALLTYPE Start(IUnknown *handlerServices, BSTR data) override
        {
            if (!handlerServices) return E_POINTER;
            bool expected = false;
            if (!m_started.compare_exchange_strong(expected, true)) return HRESULT_FROM_WIN32(ERROR_ALREADY_INITIALIZED);
            try
            {
                Com::Ptr<ITaskHandlerStatus> status;
                std::unique_ptr<Work> work(new Work(this));

                TRY(handlerServices->QueryInterface(IID_PPV_ARGS(&status)));
                TRY(CoCreateInstance(CLSID_StdGlobalInterfaceTable, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&work->interfaces)));
                TRY(work->interfaces->RegisterInterfaceInGlobal(status.Get(), __uuidof(ITaskHandlerStatus), &work->statusCookie));
                work->data = data ? std::wstring(data, SysStringLen(data)) : std::wstring();
                TRY(GetModuleHandleEx(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS, reinterpret_cast<LPCWSTR>(&s_objects), &work->module)
                    ? S_OK : HRESULT_FROM_WIN32(GetLastError()));
                AddRef();
                work->ownsReference = true;
                TRY(TrySubmitThreadpoolCallback(Execute, work.get(), nullptr) ? S_OK : HRESULT_FROM_WIN32(GetLastError()));
                work.release();
                return S_OK;
            }
            catch (const std::bad_alloc &)
            {
                m_started = false;
                return E_OUTOFMEMORY;
            }
            catch (...)
            {
                m_started = false;
                return E_FAIL;
            }
        }

        HRESULT STDMETHODCALLTYPE Stop(HRESULT *result) override
        {
            if (!result) return E_POINTER;
            m_cancelled = true;
            *result = m_result == E_PENDING ? HRESULT_FROM_WIN32(ERROR_CANCELLED) : m_result.load();
            return S_OK;
        }

        HRESULT STDMETHODCALLTYPE Pause() override { return E_NOTIMPL; }
        HRESULT STDMETHODCALLTYPE Resume() override { return E_NOTIMPL; }
    };

    class TaskClassFactory final : public IClassFactory
    {
        std::atomic<ULONG> m_references{1};

    public:
        TaskClassFactory() { ++s_objects; }
        ~TaskClassFactory() { --s_objects; }

        HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid, void **result) override
        {
            if (!result) return E_POINTER;
            *result = nullptr;
            if (iid != IID_IUnknown && iid != IID_IClassFactory) return E_NOINTERFACE;
            *result = static_cast<IClassFactory *>(this);
            AddRef();
            return S_OK;
        }

        ULONG STDMETHODCALLTYPE AddRef() override { return ++m_references; }
        ULONG STDMETHODCALLTYPE Release() override
        {
            const ULONG references = --m_references;
            if (!references) delete this;
            return references;
        }

        HRESULT STDMETHODCALLTYPE CreateInstance(IUnknown *outer, REFIID iid, void **result) override
        {
            if (!result) return E_POINTER;
            *result = nullptr;
            if (outer) return CLASS_E_NOAGGREGATION;
            TaskHandler *handler = new (std::nothrow) TaskHandler;
            if (!handler) return E_OUTOFMEMORY;
            const HRESULT status = handler->QueryInterface(iid, result);
            handler->Release();
            return status;
        }

        HRESULT STDMETHODCALLTYPE LockServer(BOOL lock) override
        {
            if (lock) ++s_serverLocks;
            else --s_serverLocks;
            return S_OK;
        }
    };
}

extern "C" HRESULT STDAPICALLTYPE DllGetClassObject(REFCLSID classId, REFIID iid, void **result)
{
    namespace task = AnyFSE::AppTask;
    if (!result) return E_POINTER;
    *result = nullptr;
    if (classId != task::Constants::TaskHandlerClassId)
        return CLASS_E_CLASSNOTAVAILABLE;
    task::TaskClassFactory *factory = new (std::nothrow) task::TaskClassFactory;
    if (!factory) return E_OUTOFMEMORY;
    const HRESULT status = factory->QueryInterface(iid, result);
    factory->Release();
    return status;
}

extern "C" HRESULT STDAPICALLTYPE DllCanUnloadNow()
{
    return AnyFSE::AppTask::s_objects == 0 && AnyFSE::AppTask::s_serverLocks == 0 ? S_OK : S_FALSE;
}
