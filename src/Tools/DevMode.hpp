#pragma once

namespace AnyFSE::ToolsEx::DevMode
{
    void SystemSetDevMode(bool enable);
    void SetDevMode(bool enable);

    class Scope
    {
    public:
        Scope();
        ~Scope();
        Scope(const Scope &) = delete;
        Scope &operator=(const Scope &) = delete;
    private:
        bool m_wasEnabled;
    };
}
