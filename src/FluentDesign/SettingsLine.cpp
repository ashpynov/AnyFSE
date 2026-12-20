// MIT License
//
// Copyright (c) 2025 Artem Shpynov
//
// Permission is hereby granted, free of charge, to any person obtaining a copy
// of this software and associated documentation files (the "Software"), to deal
// in the Software without restriction, including without limitation the rights
// to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
// copies of the Software, and to permit persons to whom the Software is
// furnished to do so, subject to the following conditions:
//
// The above copyright notice and this permission notice shall be included in all
// copies or substantial portions of the Software.
//
// THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
// IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
// FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
// AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
// LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
// OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
// SOFTWARE.
//


#include "SettingsLine.hpp"
#include "Logging/LogManager.hpp"
#include "Tools/DoubleBufferedPaint.hpp"
#include "Tools/GdiPlus.hpp"
#include "Tools/List.hpp"
#include "Tools/Window.hpp"
#include "App/Constants.hpp"
#include "Tools/Icon.hpp"
#include <filesystem>
#include <commctrl.h>
#include <uxtheme.h>
#include <dwmapi.h>
#include <vssym32.h>

#pragma comment(lib, "Msimg32.lib")

namespace FluentDesign
{
    static Logger log = LogManager::GetLogger("SettingsLine");

    // Window class registration
    static const wchar_t *SETTINGS_LINE_CLASS = Constants::SettingsLineClass;
    static bool IsSelfVisible(HWND hwnd);

    static std::wstring WrapPathText(HDC hdc, const std::wstring &text, int width)
    {
        if (width <= 0 || text.find(L'\\') == std::wstring::npos)
            return text;

        std::wstring wrapped;
        size_t start = 0;
        while (start < text.size())
        {
            size_t end = text.find_first_of(L"\r\n", start);
            if (end == std::wstring::npos)
                end = text.size();

            if (text.find(L'\\', start) >= end)
            {
                wrapped.append(text, start, end - start);
                start = end;
            }

            while (start < end)
            {
                int fit = 0;
                SIZE extent{};
                if (!GetTextExtentExPointW(hdc, text.data() + start, (int)(end - start), width, &fit, nullptr, &extent)
                    || fit >= (int)(end - start))
                {
                    wrapped.append(text, start, end - start);
                    start = end;
                    break;
                }

                size_t split = std::wstring::npos;
                size_t next = start;
                for (size_t i = start; i < end && i <= start + fit; ++i)
                {
                    if (text[i] == L' ' || text[i] == L'\t')
                    {
                        split = i;
                        next = i + 1;
                    }
                    else if (text[i] == L'\\' && i < start + fit)
                    {
                        split = i + 1;
                        next = split;
                    }
                }

                // Keep an individual word/path component intact if it exceeds the available width.
                if (split == std::wstring::npos)
                {
                    size_t separator = text.find_first_of(L" \t\\", start);
                    if (separator == std::wstring::npos || separator >= end)
                    {
                        wrapped.append(text, start, end - start);
                        start = end;
                        break;
                    }
                    split = separator + (text[separator] == L'\\' ? 1 : 0);
                    next = separator + 1;
                }

                wrapped.append(text, start, split - start);
                while (next < end && (text[next] == L' ' || text[next] == L'\t'))
                    ++next;
                if (next < end)
                    wrapped.append(L"\r\n");
                start = next;
            }

            // Preserve explicit line endings, including empty lines.
            if (start < text.size())
            {
                wrapped += text[start++];
                if (wrapped.back() == L'\r' && start < text.size() && text[start] == L'\n')
                    wrapped += text[start++];
            }
        }
        return wrapped;
    }

    static int MeasureSettingsTextHeight(const std::wstring &text, HFONT font, int width)
    {
        if (text.empty() || !font || width <= 0)
            return 0;
        HDC hdc = GetDC(nullptr);
        if (!hdc)
            return 0;
        HGDIOBJ oldFont = SelectObject(hdc, font);
        const std::wstring wrapped = WrapPathText(hdc, text, width);
        RECT rect{ 0, 0, width, 0 };
        DrawTextW(hdc, wrapped.c_str(), -1, &rect, DT_LEFT | DT_WORDBREAK | DT_NOPREFIX | DT_CALCRECT);
        SelectObject(hdc, oldFont);
        ReleaseDC(nullptr, hdc);
        return rect.bottom - rect.top;
    }

    static std::wstring NormalizeLineFeeds(const std::wstring &text)
    {
        std::wstring normalized;
        normalized.reserve(text.size());

        for (size_t i = 0; i < text.size(); ++i)
        {
            if (text[i] == L'\n' && (i == 0 || text[i - 1] != L'\r'))
            {
                normalized += L'\r';
            }
            normalized += text[i];
        }

        return normalized;
    }

    SettingsLine::SettingsLine(FluentDesign::Theme& theme)
        : FluentControl(theme)
        , m_chevronButton(theme)
        , m_tooltip(theme)
        , m_enabled(true)
        , m_hovered(false)
        , m_linePadding(2)
        , m_leftMargin(16)
        , m_state(State::Normal)
        , m_frameFlags(Gdiplus::FrameFlags::CORNER_ALL | Gdiplus::FrameFlags::SIDE_ALL)
        , m_visible(true)
        , m_groupLine(nullptr)
        , m_icon(L'\0')
        , m_hIcon(nullptr)
        , m_secondaryTextRect{0}
    {

    }

    SettingsLine::SettingsLine(
            FluentDesign::Theme& theme,
            HWND hParent,
            const std::wstring &name,
            const std::wstring &description,
            int x, int y, int width, int height, int padding)
        : SettingsLine(theme)
    {
        m_designPadding = padding;
        Create(hParent, name, description, x, y, width, height);
    }

    SettingsLine::SettingsLine(
            FluentDesign::Theme& theme,
            HWND hParent,
            const std::wstring &name,
            const std::wstring &description,
            int x, int y, int width, int height, int padding,
            std::function<HWND(HWND)> createChild)
        : SettingsLine(theme, hParent, name, description, x,y, width, height, padding)
    {
        AddChildControl(createChild(GetHWnd()));
    }

    SettingsLine::~SettingsLine()
    {
        if (m_hOverlayIcon)
        {
            DestroyIcon(m_hOverlayIcon);
            m_hOverlayIcon = nullptr;
        }
        if (m_hIcon)
        {
            DestroyIcon(m_hIcon);
            m_hIcon = nullptr;
        }
        if (m_hWnd)
        {
            DestroyWindow(m_hWnd);
            m_hWnd = nullptr;
        }
    }

    HWND SettingsLine::Create(
        HWND hParent,
        const std::wstring &name,
        const std::wstring &description,
        int x, int y,
        int width, int height
    )
    {

        m_hParent = hParent;
        m_name = name;
        m_description = NormalizeLineFeeds(description);
        m_left = x;
        m_top = y;
        m_width = width;
        m_height = height;
        m_designHeight = m_theme.DpiUnscale(height);
        m_actualDesignHeight = m_designHeight;

        // Calculate position and size
        RECT parentRect;
        GetClientRect(m_hParent, &parentRect);

        // Create the window
        m_hWnd = CreateWindowEx(
            WS_EX_CONTROLPARENT,
            L"BUTTON",
            L"",
            WS_VISIBLE | WS_CHILD | WS_CLIPCHILDREN | WS_TABSTOP,
            m_left, m_top, m_width, m_height,
            m_hParent,
            NULL,
            GetModuleHandle(NULL),
            this);

        if (!m_hWnd)
        {
            return NULL;
        }
        SetWindowLongPtr(m_hWnd, GWLP_USERDATA, (LONG_PTR)this);
        SetWindowSubclass(m_hWnd, WndProc, 0, (DWORD_PTR)this);
        EnablePanGesture();
        OnClick += delegate(OnLButtonDown);

        return m_hWnd;
    }

    // Window procedure
    LRESULT CALLBACK SettingsLine::WndProc(HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam, UINT_PTR uIdSubclass, DWORD_PTR dwRefData)
    {
        SettingsLine *This = reinterpret_cast<SettingsLine *>(dwRefData);

        if (message == WM_NCDESTROY)
        {
            This->m_tooltip.Hide(false);
            RemoveWindowSubclass(hWnd, WndProc, uIdSubclass);
            return DefSubclassProc(hWnd, message, wParam, lParam);
        }
        return This->HandleMessage(message, wParam, lParam);
    }

    LRESULT SettingsLine::HandleMessage(UINT message, WPARAM wParam, LPARAM lParam)
    {
        FluentControl::HandleMouseEvents(m_hWnd, message, lParam);

        switch (message)
        {
        case WM_PAINT:
            OnPaint();
            return 0;
        case WM_PRINT:
            return DefWindowProc(m_hWnd, message, wParam, lParam);
        case WM_PRINTCLIENT:
            OnPaint((HDC)wParam);
            return 0;

        case WM_SIZE:
            OnSize(LOWORD(lParam), HIWORD(lParam));
            return 0;

        case WM_MOUSEMOVE:
            OnMouseMove();
            return 0;

        case WM_LBUTTONDOWN:
        case WM_LBUTTONUP:
            return 0;

        case WM_SETCURSOR:
            if (m_enabled && OnLink)
            {
                POINT pt;
                GetCursorPos(&pt);
                ScreenToClient(m_hWnd, &pt);
                if (PtInRect(&m_secondaryTextRect, pt))
                {
                    SetCursor(LoadCursor(NULL, IDC_HAND));
                    return TRUE;
                }
            }
            break;

        case WM_NCMOUSELEAVE:
        case WM_MOUSELEAVE:
            OnMouseLeave();
            return 0;

        case WM_SHOWWINDOW:
            if (!wParam)
                m_tooltip.Hide(false);
            break;

        case WM_ENABLE:
            OnEnable(wParam != 0);
            return 0;

        case WM_ERASEBKGND:
            {
                if(lParam)
                {
                    RECT childRect;
                    GetClientRect((HWND)lParam, &childRect);
                    DrawBackground((HDC)wParam, childRect, false);
                    for ( HWND hChild = GetWindow(m_hWnd, GW_CHILD); hChild; hChild = GetWindow(hChild, GW_HWNDNEXT))
                    {
                        m_theme.DrawChildFocus((HDC)wParam, (HWND)lParam, hChild);
                    }
                }
            }
            return 1; // We handle background in WM_PAINT

        case WM_SETFOCUS:
            {
                SetFocus(m_childControlsList.size() ? m_childControlsList.front() : m_chevronButton.GetHwnd());
                Invalidate();
            }
            break;

        }

        return DefSubclassProc(m_hWnd, message, wParam, lParam);
    }

    void SettingsLine::Invalidate(BOOL bErase)
    {
        RedrawWindow(m_hWnd, NULL, NULL, RDW_ALLCHILDREN | RDW_INVALIDATE);
    }

    void SettingsLine::OnPaint(HDC targetDC)
    {
        FluentDesign::DoubleBuferedPaint paint(m_hWnd, targetDC);
        // Draw background

        DrawBackground(paint.MemDC(), paint.ClientRect());

        DrawIcon(paint.MemDC());

        // Draw text
        DrawText(paint.MemDC());

        for ( HWND hChild = GetWindow(m_hWnd, GW_CHILD); hChild; hChild = GetWindow(hChild, GW_HWNDNEXT))
        {
            m_theme.DrawChildFocus(paint.MemDC(), m_hWnd, hChild);
        }
    }

    void SettingsLine::DrawBackground(HDC hdc, const RECT &rect, bool frame)
    {
        if (m_state == State::Caption)
        {
            return;
        }

        using namespace Gdiplus;
        Graphics graphics(hdc);

        RectF br = ToRectF(rect);

        graphics.SetSmoothingMode(SmoothingModeAntiAlias);
        graphics.SetPixelOffsetMode(PixelOffsetModeNone);

        SolidBrush backBrush(m_theme.GetColor(m_hovered? Theme::Colors::PanelHover : Theme::Colors::Panel));
        if (frame)
        {
            br.Offset(-0.5, -0.5);
            Pen borderPen(m_theme.GetColor(Theme::Colors::PanelBorder),m_theme.DpiScaleF(1));
            Gdiplus::RoundRect(graphics, br, (REAL)m_theme.GetSize_Corner(), &backBrush, borderPen, m_frameFlags);
        }
        else
        {
            br.Inflate(1, 1);
            graphics.FillRectangle(&backBrush, br);
        }
    }

    RECT SettingsLine::GetTextRect(const RECT &clientRect) const
    {
        RECT rect = clientRect;
        rect.left += (m_state != State::Caption) ? m_theme.DpiScale(m_leftMargin) : 0;

        if (m_icon || m_hIcon)
        {
            rect.left += m_theme.GetSize_Icon() + m_theme.DpiScale(m_leftMargin);
        }

        int rightPos = rect.right - ((m_state != State::Caption) ? m_theme.DpiScale(20) : 0);

        if (HasChevron())
        {
            rightPos -= m_theme.DpiScale(CHEVRON_SIZE + CHEVRON_SPACE);
        }

        for (auto it = m_childControlsList.rbegin(); it != m_childControlsList.rend(); ++it)
        {
            HWND hChildControl = *it;
            if (!IsSelfVisible(hChildControl))
            {
                continue;
            }

            RECT childRect;
            GetWindowRect(hChildControl, &childRect);
            rightPos -= (childRect.right - childRect.left) + m_theme.DpiScale(4);
        }

        rect.right = max(rect.left, rightPos);
        return rect;
    }

    int SettingsLine::GetTextBlockHeight(int maximumWidth) const
    {
        if (maximumWidth <= 0)
        {
            return 0;
        }

        HFONT nameFont = (m_state != State::Caption) ? m_theme.GetFont_Text() : m_theme.GetFont_TextBold();
        int height = max(m_theme.GetSize_Text(), MeasureSettingsTextHeight(m_name, nameFont, maximumWidth));

        if (!m_description.empty())
        {
            height += m_theme.DpiScale(m_linePadding);
            height += max(
                m_theme.GetSize_TextSecondary(),
                MeasureSettingsTextHeight(m_description, m_theme.GetFont_TextSecondary(), maximumWidth)
            );
        }

        return height;
    }

    int SettingsLine::GetActualDesignHeight() const
    {
        if (m_linkButtons.size())
        {
            return m_theme.DpiUnscale(m_height);
        }

        RECT clientRect{0, 0, m_width, m_theme.DpiScale(m_designHeight)};
        RECT textRect = GetTextRect(clientRect);
        int textWidth = textRect.right - textRect.left;
        if (textWidth <= 0)
        {
            return m_designHeight;
        }

        int singleLineBlockHeight = m_theme.GetSize_Text();
        if (!m_description.empty())
        {
            singleLineBlockHeight += m_theme.DpiScale(m_linePadding) + m_theme.GetSize_TextSecondary();
        }

        int verticalMargins = max(0, m_theme.DpiScale(m_designHeight) - singleLineBlockHeight);
        int actualHeight = verticalMargins + GetTextBlockHeight(textWidth);
        int designHeight = max(m_designHeight, m_theme.DpiUnscale(actualHeight));

        while (m_theme.DpiScale(designHeight) < actualHeight)
        {
            ++designHeight;
        }

        return designHeight;
    }

    void SettingsLine::DrawText(HDC hdc)
    {
        RECT rect;
        GetClientRect(m_hWnd, &rect);

        COLORREF textColor = m_enabled ? m_theme.GetColorRef(Theme::Colors::Text)
                                       : m_theme.GetColorRef(Theme::Colors::TextDisabled);

        SetBkMode(hdc, TRANSPARENT);

        rect = GetTextRect(rect);
        int textWidth = rect.right - rect.left;
        if (textWidth <= 0)
        {
            return;
        }

        SelectObject(hdc, (m_state != State::Caption) ? m_theme.GetFont_Text() : m_theme.GetFont_TextBold());
        SetTextColor(hdc, textColor);

        int height = GetTextBlockHeight(textWidth);

        RECT nameRect = rect;
        nameRect.top = (m_state != State::Caption)
            ? (rect.bottom - rect.top - height) / 2
            : (rect.bottom - height - m_theme.DpiScale(m_linePadding));

        nameRect.bottom = nameRect.top + max(
            m_theme.GetSize_Text(),
            MeasureSettingsTextHeight(
                m_name,
                (m_state != State::Caption) ? m_theme.GetFont_Text() : m_theme.GetFont_TextBold(),
                textWidth
            )
        );

        const std::wstring wrappedName = WrapPathText(hdc, m_name, textWidth);
        ::DrawText(hdc, wrappedName.c_str(), -1, &nameRect, DT_LEFT | DT_WORDBREAK | DT_NOPREFIX | DT_NOCLIP);

        if ( !m_description.empty())
        {
            COLORREF descColor = m_enabled && OnLink ? m_theme.GetColorRef(Theme::Colors::TextAccented)
                                                       : m_enabled  ? m_theme.GetColorRef(Theme::Colors::TextSecondary)
                                                                    : m_theme.GetColorRef(Theme::Colors::TextDisabled);
            // Draw description
            SelectObject(hdc, m_theme.GetFont_TextSecondary());
            SetTextColor(hdc, descColor);

            RECT descRect = rect;
            descRect.top = nameRect.bottom + m_theme.DpiScale(m_linePadding);
            descRect.bottom = descRect.top + max(
                m_theme.GetSize_TextSecondary(),
                MeasureSettingsTextHeight(m_description, m_theme.GetFont_TextSecondary(), textWidth)
            );

            const std::wstring wrappedDescription = WrapPathText(hdc, m_description, textWidth);
            ::DrawText(hdc, wrappedDescription.c_str(), -1, &descRect, DT_LEFT | DT_WORDBREAK | DT_NOPREFIX | DT_NOCLIP);

            m_secondaryTextRect = descRect;
        }
        else
        {
            m_secondaryTextRect = RECT{0};
        }
    }

    void SettingsLine::DrawIcon(HDC hdc)
    {
        if (!m_icon && !m_hIcon)
        {
            return;
        }

        RECT rect;
        GetClientRect(m_hWnd, &rect);

        rect.left += (m_state != State::Caption) ? m_theme.DpiScale(m_leftMargin) : 0;
        rect.top = (rect.bottom - rect.top - m_theme.GetSize_Icon()) / 2;
        rect.bottom = rect.top + m_theme.GetSize_Icon();


        const auto drawIconImage = [this, hdc](HICON icon, int x, int y, int size)
        {
            if (m_enabled)
            {
                ::DrawIconEx(hdc, x, y, icon, size, size, 0, nullptr, DI_NORMAL);
                return;
            }

            HDC iconDC = CreateCompatibleDC(hdc);
            if (!iconDC)
                return;

            HBITMAP bitmap = CreateCompatibleBitmap(hdc, size, size);
            if (!bitmap)
            {
                DeleteDC(iconDC);
                return;
            }

            HGDIOBJ oldBitmap = SelectObject(iconDC, bitmap);
            if (oldBitmap && oldBitmap != HGDI_ERROR)
            {
                // Draw over the existing background so both alpha and mask icons can be faded uniformly.
                if (BitBlt(iconDC, 0, 0, size, size, hdc, x, y, SRCCOPY)
                    && ::DrawIconEx(iconDC, 0, 0, icon, size, size, 0, nullptr, DI_NORMAL))
                {
                    BLENDFUNCTION blend = { AC_SRC_OVER, 0, 128, 0 };
                    AlphaBlend(hdc, x, y, size, size, iconDC, 0, 0, size, size, blend);
                }
                SelectObject(iconDC, oldBitmap);
            }
            DeleteObject(bitmap);
            DeleteDC(iconDC);
        };

        if (m_hIcon)
        {
            drawIconImage(m_hIcon, rect.left, rect.top, m_theme.GetSize_Icon());
        }
        else
        {
            SetBkMode(hdc, TRANSPARENT);
            SelectObject(hdc, m_theme.GetFont_Icon());
            SetTextColor(hdc, m_theme.GetColorRef(m_enabled ? FluentDesign::Theme::Text : FluentDesign::Theme::TextDisabled));


            ::DrawText(hdc, &m_icon, 1, &rect, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOCLIP);
        }

        if (m_hOverlayIcon)
        {
            const int iconSize = m_theme.GetSize_Icon();
            const int overlaySize = max(1, (iconSize + 1) / 2);
            drawIconImage(m_hOverlayIcon, rect.left + iconSize - overlaySize, rect.bottom - overlaySize, overlaySize);
        }
    }

    void SettingsLine::OnSize(int width, int height)
    {
        m_width = width;
        m_height = height;
        UpdateLayout();
    }

    void SettingsLine::OnMouseMove()
    {
        if (!m_hovered && (m_childControlsList.size() || HasChevron()) &&
            m_state != State::Normal && m_state != State::Menu && m_state != State::Info)
        {
            POINT pt;
            GetCursorPos(&pt);
            HWND hWndUnderCursor = WindowFromPoint(pt);

            if (hWndUnderCursor == m_hWnd)
            {
                m_hovered = true;
                Invalidate();
                TRACKMOUSEEVENT tme = {sizeof(TRACKMOUSEEVENT), TME_LEAVE, m_hWnd, 0};
                TrackMouseEvent(&tme);
            }
            else if (List::index_of(m_childControlsList, hWndUnderCursor) != List::npos
                || hWndUnderCursor == m_chevronButton.GetHwnd())
            {
                m_hovered = true;
                Invalidate();
            }
        }
    }

    void SettingsLine::OnMouseLeave()
    {
        if (!m_hovered)
            return;

        if ((m_childControlsList.size() || HasChevron()) &&
            m_state != State::Normal && m_state != State::Menu && m_state != State::Info)
        {
            POINT pt;
            GetCursorPos(&pt);
            HWND hWndUnderCursor = WindowFromPoint(pt);

            if (hWndUnderCursor == m_hWnd)
            {
                TRACKMOUSEEVENT tme = {sizeof(TRACKMOUSEEVENT), TME_LEAVE, m_hWnd, 0};
                TrackMouseEvent(&tme);
            }
            else if (List::index_of(m_childControlsList, hWndUnderCursor) == List::npos
                 && hWndUnderCursor != m_chevronButton.GetHwnd())
            {
                m_hovered = false;
                Invalidate();
            }
        }
        else
        {
            m_hovered = false;
            Invalidate();
        }
    }

    void SettingsLine::OnEnable(bool enabled)
    {
        m_enabled = enabled;
        if (!enabled)
            m_tooltip.Hide(false);
        for (auto hwnd: m_childControlsList)
        {
            SendMessage(hwnd, WM_SETREDRAW, FALSE, 0);
            EnableWindow(hwnd, enabled);
            SendMessage(hwnd, WM_SETREDRAW, TRUE, 0);
        }
        Invalidate();
    }

    void SettingsLine::OnLButtonDown()
    {
        if (m_enabled && OnLink)
        {
            POINT pt;
            GetCursorPos(&pt);
            ScreenToClient(m_hWnd, &pt);
            if (PtInRect(&m_secondaryTextRect, pt))
            {
                OnLink.Notify();
                return;
            }
        }

        // Focus the child control when clicked
        if (m_state == State::Opened || m_state == State::Closed )
        {
            SetState(m_state == State::Closed ?  State::Opened : State::Closed);
            OnChanged.Notify();
        }
        else if (m_state != State::Menu && m_state != State::Info && HasChevron())
        {
            OnChanged.Notify();
        }

        Invalidate();
    }

    void SettingsLine::OnChevronClick()
    {
        if (m_state != State::Info)
        {
            OnLButtonDown();
            return;
        }
        if (!m_enabled || m_infoText.empty())
            return;

        RECT rect;
        GetWindowRect(m_chevronButton.GetHwnd(), &rect);
        m_tooltip.Show(m_chevronButton.GetHwnd(), m_infoText, rect.right, rect.bottom + m_theme.DpiScale(4));
    }

    void SettingsLine::EnsureChevron()
    {
        if (m_state != State::Normal && m_state != State::Caption && !m_chevronButton.GetHwnd())
        {
            m_chevronButton.Create(
                m_hWnd,
                m_width - m_theme.DpiScale(20) - m_theme.DpiScale(CHEVRON_SIZE),
                (m_height - m_theme.DpiScale(CHEVRON_SIZE))/2,
                m_theme.DpiScale(CHEVRON_SIZE),
                m_theme.DpiScale(CHEVRON_SIZE)
            );
            m_chevronButton.SetFlat(true);
            m_chevronButton.OnClick += delegate(OnChevronClick);
        }
    }

    SettingsLine& SettingsLine::SetChevron(State state)
    {
        m_chevronButton.OnHover.Clear();
        bool bShow = state != State::Normal && state != State::Caption;
        if (bShow)
        {
            EnsureChevron();
            m_chevronButton.SetColors(
                Theme::Colors::Default, Theme::Colors::Default,
                Theme::Colors::Default, state == State::Info ? Theme::Colors::Transparent : Theme::Colors::PanelHover,
                Theme::Colors::Default, Theme::Colors::PanelHover
            );
            if (state == State::Info)
            {
                m_chevronButton.OnHover += [This = this]() {
                    if (GetForegroundWindow() == GetAncestor(This->m_hWnd, GA_ROOT))
                        This->OnChevronClick();
                };
            }
            std::wstring icon;
            switch (state)
            {
                case State::Closed:
                    icon = L"\xE70D";
                    break;
                case State::Opened:
                    icon = L"\xE70E";
                    break;
                case State::Link:
                    icon = L"\xe8a7";
                    break;
                case State::Next:
                    icon = L"\xE76c";
                    break;
                case State::Menu:
                    icon = L"\xE712";
                    break;
                case State::Info:
                    icon = L"\xE946";
                    break;
            }
            m_chevronButton.SetIcon(icon);
            ShowWindow(m_chevronButton.GetHwnd(), SW_SHOW);
            UpdateLayout();
            OnMouseMove();
        }
        else if (m_chevronButton.GetHwnd())
        {
            ShowWindow(m_chevronButton.GetHwnd(), SW_HIDE);
            UpdateLayout();
            OnMouseLeave();
        }
        return *this;
    }

    static bool IsSelfVisible(HWND hwnd)
    {
        return hwnd && (GetWindowLong(hwnd, GWL_STYLE) & WS_VISIBLE);
    }

    bool SettingsLine::HasChevron() const
    {
        return m_chevronButton.GetHwnd() && IsSelfVisible(m_chevronButton.GetHwnd());
    }

    void SettingsLine::UpdateLayout()
    {
        static bool bProtectRecurrency = false;

        m_actualDesignHeight = GetActualDesignHeight();
        int actualHeight = m_theme.DpiScale(GetDesignHeight());
        if (m_height != actualHeight)
        {
            SetSize(m_width, actualHeight);
        }

        if (m_linkButtons.size() && !bProtectRecurrency)
        {
            bProtectRecurrency = true;
            int minHeight = ReflowLinkButtons(m_width);
            SetSize(m_width, minHeight);
            bProtectRecurrency = false;
        }

        RECT rect;
        Window::GetChildRect(m_hWnd, &rect);
        UINT top = rect.top + m_theme.DpiScale(GetDesignHeight() + GetDesignPadding());
        int width = rect.right - rect.left;

        PositionChildControl();

        if (m_groupItemsList.size() > 0)
        {
            bool bShow = m_state != State::Closed && m_state != State::Normal && IsSelfVisible(m_hWnd);

            for (auto& gr : m_groupItemsList)
            {
                gr->m_visible = bShow;
                ShowWindow(gr->m_hWnd, bShow ? SW_SHOW : SW_HIDE);
                if (bShow)
                {
                    ::MoveWindow(gr->m_hWnd, rect.left, top, width, m_theme.DpiScale(gr->GetDesignHeight()), FALSE);
                    gr->UpdateLayout();
                    top += gr->GetTotalHeight();
                }
            }
        }
        Invalidate();
    }

    SettingsLine& SettingsLine::SetIcon(wchar_t icon)
    {
        if (m_hIcon)
        {
            DestroyIcon(m_hIcon);
            m_hIcon = NULL;
        }
        m_icon = icon;
        UpdateLayout();
        return *this;
    }

    SettingsLine& SettingsLine::SetIcon(const std::wstring &path)
    {
        if (m_hIcon)
        {
            DestroyIcon(m_hIcon);
            m_hIcon = NULL;
        }
        m_hIcon = Icon::LoadIcon(path, m_theme.GetSize_Icon());
        UpdateLayout();
        return *this;
    }

    SettingsLine& SettingsLine::SetOverlayIcon(const std::wstring &path)
    {
        HICON icon = Icon::LoadIcon(path);
        if (m_hOverlayIcon)
        {
            DestroyIcon(m_hOverlayIcon);
        }
        m_hOverlayIcon = icon;
        if (m_hWnd)
        {
            Invalidate();
        }
        return *this;
    }

    SettingsLine& SettingsLine::SetInfo(const std::wstring &text)
    {
        m_tooltip.Hide(false);
        m_infoText = text;
        return SetState(text.empty() ? State::Normal : State::Info);
    }

    SettingsLine& SettingsLine::SetMenu(const std::vector<Popup::PopupItem> &items)
    {
        SetState(State::Menu);
        m_chevronButton.SetMenu(items);
        UpdateLayout();
        return *this;
    }

    void SettingsLine::PositionChildControl()
    {
        if (m_childControlsList.size()==0 && !HasChevron())
            return;

        int rightPos = m_width - (m_state != State::Caption ? m_theme.DpiScale(20) : 0);

        if( HasChevron() )
        {
            MoveWindow( m_chevronButton.GetHwnd(),
                        rightPos - m_theme.DpiScale(CHEVRON_SIZE),
                        (m_height - m_theme.DpiScale(CHEVRON_SIZE))/2,
                        m_theme.DpiScale(CHEVRON_SIZE),
                        m_theme.DpiScale(CHEVRON_SIZE),
                        FALSE
            );
            rightPos -= m_theme.DpiScale(CHEVRON_SIZE + CHEVRON_SPACE);
        }

        for (auto it = m_childControlsList.rbegin(); it != m_childControlsList.rend(); ++it)
        {
            HWND hChildControl = *it;

            RECT rc;
            GetWindowRect(hChildControl, &rc);
            MapWindowPoints(HWND_DESKTOP, m_hWnd, (LPPOINT)&rc, 2);

            int controlWidth = rc.right - rc.left;
            int controlHeight = rc.bottom - rc.top;
            int controlY = (m_height - controlHeight) / 2;

            SetWindowPos(hChildControl, NULL,
                        rightPos - controlWidth,
                        controlY,
                        0, 0,
                        SWP_NOZORDER | SWP_SHOWWINDOW | SWP_NOSIZE);

            rightPos -= controlWidth + m_theme.DpiScale(4);
        }
    }

    std::wstring SettingsLine::GetData(int index)
    {
        auto d = m_data.find(index);
        return d != m_data.end() ? d->second : L"";
    }

    void SettingsLine::NavigateTo(const std::wstring &url)
    {
        if (url.empty())
        {
            return;
        }
        if (url.find(L'\\') != std::wstring::npos && url.back() == L'\\')
        {
            std::filesystem::create_directories(url);
            Process::StartProtocol(L"\"" + url + L"\"");
            return;
        }
        Process::StartProtocol(url);
    }

    SettingsLine& SettingsLine::AddLinkButton(const std::wstring &name, const std::wstring &url)
    {
        m_linkButtons.emplace_back(m_theme);
        Button &b = m_linkButtons.back();

        b.Create(m_hWnd, name, delegateparam(NavigateTo, url), 0, 0, 0, 0);
        b.SetLinkStyle();
        if (name.empty() || url.empty())
        {
            b.Enable(false);
        }
        OnChanged.Notify();
        return *this;
    }

    SettingsLine& SettingsLine::SetMaxColumns(int nColumns)
    {
        m_nMaxColumns = nColumns;
        OnChanged.Notify();
        return *this;
    }

    int SettingsLine::ReflowLinkButtons(int width)
    {
        if (width <= 0 || m_linkButtons.empty())
        {
            return m_height;
        }

        int maxWidth = 0;
        int maxHeight = 0;
        for (auto& b : m_linkButtons)
        {
            RECT rc;
            GetClientRect(b.GetHwnd(), &rc);
            maxWidth = max(maxWidth, rc.right - rc.left);
            maxHeight = max(maxHeight, rc.bottom - rc.top);
        }

        int columns = 1 + (width - m_theme.DpiScale(m_leftMargin) - maxWidth) / (maxWidth + m_theme.DpiScale(LINK_PADDING));
        columns = max(1, min(m_nMaxColumns, columns));

        int cWidth = max(0, width - m_theme.DpiScale(m_leftMargin)) / columns;
        int index = 0;

        int rows = ((int)m_linkButtons.size() + columns - 1) / columns;
        int gridHeight = (rows - 1) * (maxHeight + m_theme.DpiScale(LINK_VPADDING)) + maxHeight;

        int vertMargins = (m_theme.DpiScale(m_designHeight) - maxHeight) / 2;

        for (auto& b : m_linkButtons)
        {
            int x = m_theme.DpiScale(m_leftMargin) + cWidth * (index % columns);
            int y = vertMargins + (maxHeight + m_theme.DpiScale(LINK_VPADDING)) * (index / columns);
            SetWindowPos(b.GetHwnd(), NULL, x, y, 0, 0, SWP_NOSIZE | SWP_NOZORDER);
            index++;
        }

        return gridHeight + (vertMargins * 2);
    }

    // Public methods implementation
    SettingsLine& SettingsLine::AddChildControl(HWND hChildControl)
    {
        SetParent(hChildControl, m_hWnd);
        EnableWindow(hChildControl, m_enabled);
        ShowWindow(hChildControl, SW_SHOWNOACTIVATE);
        m_childControlsList.push_back(hChildControl);
        UpdateLayout();
        return *this;
    }

    HWND SettingsLine::GetChildControl(int n)
    {
        if (n < 0 || n > m_childControlsList.size())
        {
            return nullptr;
        }
        auto it = m_childControlsList.begin();
        std::advance(it, n);
        return *it;
    }

    SettingsLine& SettingsLine::SetName(const std::wstring &name)
    {
        m_name = name;
        UpdateLayout();
        return *this;
    }

    SettingsLine& SettingsLine::SetDescription(const std::wstring &description)
    {
        m_description = NormalizeLineFeeds(description);
        UpdateLayout();
        return *this;
    }

    SettingsLine& SettingsLine::Enable(bool enable)
    {
        m_enabled = enable;
        EnableWindow(m_hWnd, enable);
        for (auto hwnd: m_childControlsList)
        {
            EnableWindow(hwnd, enable);
        }
        Invalidate();
        return *this;
    }

    SettingsLine& SettingsLine::Disable()
    {
        return Enable(false);
    }

    SettingsLine& SettingsLine::Show(bool show)
    {
        m_visible = show;
        ShowWindow(m_hWnd, show ? SW_SHOW : SW_HIDE);
        return *this;
    }

    SettingsLine& SettingsLine::SetSize(int width, int height)
    {
        m_width = width;
        m_height = height;
        //m_designHeight = m_theme.DpiUnscale(height);
        SetWindowPos(m_hWnd, NULL, 0, 0, width, height, SWP_NOMOVE | SWP_NOZORDER);
        return *this;
    }

    int SettingsLine::GetDesignHeight() const
    {
        if (! m_visible)
        {
            return 0;
        }
        if (m_linkButtons.size())
        {
            return m_theme.DpiUnscale(m_height);
        }
        m_actualDesignHeight = GetActualDesignHeight();
        return max(m_designHeight, m_actualDesignHeight);
    }

    int SettingsLine::GetDesignPadding() const
    {
        int padding = m_designPadding;
        if (m_groupItemsList.size() > 0 && m_state != State::Opened)
        {
            padding = m_groupItemsList.back()->m_designPadding;
        }
        return m_visible ? padding : 0;
    }

    int SettingsLine::GetTotalHeight() const
    {
        UINT height = m_theme.DpiScale(GetDesignHeight() + GetDesignPadding());
        if (m_groupItemsList.size() > 0)
        {
            for (auto& gr : m_groupItemsList)
            {
                if (gr->m_visible)
                {
                    height += m_theme.DpiScale(gr->GetDesignHeight() + gr->GetDesignPadding());
                }
            }
        }
        return height;
    }

    SettingsLine& SettingsLine::SetTop(int top)
    {
        m_top = top;
        SetWindowPos(m_hWnd, NULL, m_left, m_top, 0, 0, SWP_NOSIZE | SWP_NOZORDER);
        return *this;
    }

    SettingsLine& SettingsLine::SetLeftMargin(int margin)
    {
        m_leftMargin = margin;
        UpdateLayout();
        return *this;
    }
    SettingsLine& SettingsLine::SetState(State state)
    {
        if (state != State::Info)
            m_tooltip.Hide(false);
        m_state = state;
        if (m_state == State::Info)
            m_hovered = false;

        if (m_state == State::Opened && m_groupItemsList.size())
        {
            m_frameFlags = Gdiplus::FrameFlags::SIDE_NO_BOTTOM | Gdiplus::FrameFlags::CORNER_TOP;

            for (auto& gr : m_groupItemsList)
            {
                gr->SetFrame(Gdiplus::FrameFlags::SIDE_NO_BOTTOM);
            }
            m_groupItemsList.back()->SetFrame(Gdiplus::FrameFlags::SIDE_ALL | Gdiplus::FrameFlags::CORNER_BOTTOM);

        }
        else if (m_state == State::Closed)
        {
            m_frameFlags = Gdiplus::FrameFlags::SIDE_ALL | Gdiplus::FrameFlags::CORNER_ALL;
        }
        SetChevron(m_state);

        UpdateLayout();
        return *this;
    }

    SettingsLine& SettingsLine::AddGroupItem(SettingsLine *groupItem)
    {
        m_groupItemsList.push_back(groupItem);
        groupItem->m_groupLine = this;
        return *groupItem;
    }

    void SettingsLine::DeleteGroupItem(SettingsLine *groupItem)
    {
        m_groupItemsList.remove_if([groupItem](const SettingsLine* obj) {return obj == groupItem;});
    }
}
