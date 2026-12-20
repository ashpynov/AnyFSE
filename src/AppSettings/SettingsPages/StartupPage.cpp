#include "Tools/Event.hpp"
#include "AppSettings/SettingsLayout.hpp"
#include "AppSettings/SettingsDialog.hpp"
#include "AppSettings/SettingsPages/StartupEditDlg.hpp"
#include "StartupPage.hpp"
#include "Tools/Localization.hpp"
#include "App/Constants.hpp"

namespace c = AnyFSE::App::Constants;

namespace AnyFSE::App::AppSettings::Settings::Page
{
    void StartupPage::AddPage(std::list<SettingsLine>& settingPageList, ULONG &top)
    {
        ULONG pageTop = 0;
        m_dialog.AddSettingsLine(m_pageLinesList, pageTop,
                Translate(L"settingsNativeStartupSettings"),
                Translate(L"settingsNativeStartupSettingsDescription"),
                Layout::LineHeight, Layout::LinePadding, 0)
            .SetState(FluentDesign::SettingsLine::Link)
            .SetIcon(L'\xE18C')
            .OnChanged += delegate(OpenMSSettingsStartupApps);

        m_pStartupPageAppsHeader = &m_dialog.AddSettingsLine(m_pageLinesList, pageTop,
                Translate(L"settingsAdditionalStartupApplications"),
                Translate(L"settingsAdditionalStartupApplicationsDescription"),
                Layout::LineHeight, 0, 0)
            .SetState(FluentDesign::SettingsLine::Caption);

        m_dialog.AddSettingsLine(m_pageLinesList, pageTop,
                L"",
                L"",
                m_startupAddButton,
                Layout::LineHeightSmall, Layout::LinePadding, Layout::LineSmallMargin,
                Layout::StartupAddWidth, Layout::StartupAddHeight)
            .SetState(FluentDesign::SettingsLine::Caption);

        m_startupAddButton.SetText(Translate(L"addBtn"));
        m_startupAddButton.OnChanged = delegate(OnStartupAdd);
    }

    void StartupPage::LoadControls()
    {
        m_approval.Load();
        for (const StartupApp &app : Config::StartupApps)
        {
            AddStartupAppLine(app.Path, app.Args, app.Enabled, app.AsAdmin);
        }
        UpdateApproval();
    }

    void StartupPage::SaveControls()
    {
        Config::StartupApps.clear();
        for (SettingsLine *line : m_pStartupAppLines)
            Config::StartupApps.push_back(GetStartupApp(line));
    }

    StartupApp StartupPage::GetStartupApp(SettingsLine *line)
    {
        Toggle *toggle = GetStartupLineToggle(line);
        return StartupApp{line->GetData(0), line->GetData(1), toggle ? toggle->GetCheck() : true, line->GetData(2) == L"1"};
    }

    void StartupPage::AcceptApproval()
    {
        m_approval.Load();
        UpdateApproval();
    }

    void StartupPage::RevertApproval()
    {
        for (SettingsLine *line : m_pStartupAppLines)
        {
            StartupApp app = GetStartupApp(line);
            m_approval.Revert(app);
            line->SetData(2, app.AsAdmin ? L"1" : L"0");
        }
        UpdateApproval();
    }

    void StartupPage::UpdateApproval()
    {
        bool required = false;
        for (SettingsLine *line : m_pStartupAppLines)
        {
            const StartupApp app = GetStartupApp(line);
            const bool pending = m_approval.Required(app);
            required = required || pending;
            line->SetIcon(pending ? c::ShieldIconPath : app.Path);
            line->SetOverlayIcon(!pending && app.AsAdmin ? c::ShieldIconPath : L"");
        }
        if (m_pStartupPageLine)
        {
            if (required)
                m_pStartupPageLine->SetIcon(c::ShieldIconPath);
            else
                m_pStartupPageLine->SetIcon(L'\xE18C');
        }
        m_approvalRequired = required;
        m_dialog.UpdateApproval();
    }

    void StartupPage::OpenMSSettingsStartupApps()
    {
        Process::StartProtocol(L"ms-settings:startupapps");
    }

    void StartupPage::AddStartupAppLine(const std::wstring& path, const std::wstring& args, bool enabled, bool asAdmin)
    {
        ULONG top = 0;
        m_startupToggles.emplace_back(m_theme);
        Toggle &startToggle = m_startupToggles.back();

        SettingsLine & line = m_dialog.AddSettingsLine(m_pageLinesList, top,
            L"",
            L"",
            startToggle,
            Layout::LineHeight, Layout::LinePaddingSmall, 0,
            Layout::StartupMenuButtonWidth, Layout::StartupMenuButtonHeight
        );

        SetStartupAppLine(&line, path, args, asAdmin);

        line.SetMenu(
            std::vector<FluentDesign::Popup::PopupItem>
            {
                FluentDesign::Popup::PopupItem(L"\xE13E", Translate(L"modifyBtn"),[This = this, pLine = &line](){This->OnStartupModify(pLine);}),
                FluentDesign::Popup::PopupItem(L"\xE107", Translate(L"deleteBtn"),[This = this, pLine = &line](){This->OnStartupDelete(pLine);})
            }
        );
        startToggle.SetCheck(enabled);
        m_pStartupPageAppsHeader->AddGroupItem(&line);

        m_pStartupAppLines.push_back(&line);
        startToggle.OnChanged += delegate(UpdateApproval);
    }

    Toggle * StartupPage::GetStartupLineToggle(SettingsLine * pLine)
    {
        auto it = std::find_if(m_startupToggles.begin(), m_startupToggles.end(),
            [pLine](const Toggle& obj)
            {
                return obj.GetHwnd() == pLine->GetChildControl();
            }
        );

        return it != m_startupToggles.end() ? &(*it) : nullptr;
    }

    void StartupPage::SetStartupAppLine(SettingsLine *pLine, const std::wstring& path, const std::wstring& args, bool asAdmin)
    {
        pLine->SetData(0, path)
            .SetData(1, args)
            .SetData(2, asAdmin ? L"1" : L"0")
            .SetName(Config::GetApplicationName(path))
            .SetDescription(path + L" " + args);
    }

    void StartupPage::OnStartupAdd()
    {
        OnStartupModify(NULL);
    }

    void StartupPage::OnStartupModify(SettingsLine * pLine)
    {
        std::wstring path = pLine ? pLine->GetData(0) : L"";
        std::wstring args = pLine ? pLine->GetData(1) : L"";
        bool asAdmin = pLine && pLine->GetData(2) == L"1";
        if (IDOK == StartupEditDlg::EditApp(m_dialog.GetHwnd(), path, args, asAdmin))
        {
            pLine ? SetStartupAppLine(pLine, path, args, asAdmin) : AddStartupAppLine(path, args, true, asAdmin);
            UpdateApproval();
            m_dialog.UpdateLayout();
        }
    }

    void StartupPage::OnStartupDelete(SettingsLine * pLine)
    {
        if (pLine->GetGroupHeader())
        {
            pLine->GetGroupHeader()->DeleteGroupItem(pLine);
        }
        m_startupToggles.remove_if([pLine](const Toggle& obj) {return obj.GetHwnd() == pLine->GetChildControl();});
        m_pStartupAppLines.remove_if([pLine](const SettingsLine* obj) {return obj == pLine;});
        m_pageLinesList.remove_if([pLine](const SettingsLine& obj) {return &obj == pLine;});
        UpdateApproval();
        m_dialog.UpdateLayout();
    }

};
