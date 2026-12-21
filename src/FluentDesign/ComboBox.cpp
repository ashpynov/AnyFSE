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


#include <windows.h>
#include <string>
#include <functional>
#include <Uxtheme.h>
#include "ComboBox.hpp"
#include "Tools/Icon.hpp"
#include "Tools/DoubleBufferedPaint.hpp"
#include "Tools/GdiPlus.hpp"

namespace FluentDesign
{
    namespace
    {
        int AddItemIcon(HIMAGELIST images, const std::wstring& path)
        {
            HICON icon = Icon::LoadIcon(path, 32);
            if (!icon)
                return -1;

            const int index = ImageList_AddIcon(images, icon);
            DestroyIcon(icon);
            return index;
        }
    }

    ComboBox::ComboBox(FluentDesign::Theme &theme)
        : FluentControl(theme)
        , m_buttonMouseOver(false)
        , m_buttonPressed(false)
        , m_selectedIndex(-1)
        , m_hImageList(NULL)
        , m_popup(theme)
    {
        theme.OnDPIChanged += [This = this]() { This->UpdateLayout(); };
    }

    ComboBox::ComboBox(
        FluentDesign::Theme& theme,
        HWND hParent,
        int x, int y,
        int width, int height)
            : ComboBox(theme)
    {
        Create(hParent, x, y, width, height);
    }

    HWND ComboBox::Create(
        HWND hParent,
        int x, int y,
        int width, int height
    )
    {
        m_designWidth = m_theme.DpiUnscale(width);

        m_hWnd = CreateWindow(
            L"BUTTON",
            L"",
            WS_VISIBLE | WS_CHILD | BS_PUSHBUTTON | WS_TABSTOP,
            x, y, width, m_theme.DpiScale(Layout_ComboHeight),
            hParent, NULL, GetModuleHandle(NULL), NULL);

        m_hImageList = ImageList_Create(
            m_theme.DpiScale(Layout_ImageSize), m_theme.DpiScale(Layout_ImageSize),
            ILC_COLOR32 | ILC_MASK, 3, 1);


        m_theme.RegisterChild(m_hWnd);
        SetWindowLongPtr(m_hWnd, GWLP_USERDATA, (LONG_PTR)this);
        SetWindowSubclass(m_hWnd, ComboBoxSubclassProc, 0, (DWORD_PTR)this);
        return m_hWnd;
    }

    ComboBox::~ComboBox()
    {
        ImageList_RemoveAll(m_hImageList);
        ImageList_Destroy(m_hImageList);
        m_popup.Hide();
        if (m_hWnd)
        {
            DestroyWindow(m_hWnd);
            m_hWnd = nullptr;
        }
    }

    int ComboBox::AddItem(const std::wstring &name, const std::wstring &icon, const std::wstring &value, int pos)
    {
        ComboItem &cb = *(m_comboItems.insert(pos != -1 ? m_comboItems.begin() + pos : m_comboItems.end(), ComboItem{name, icon, value, -1}));

        if (!icon.empty() && icon[0] < 0xE001)
            cb.iconIndex = AddItemIcon(m_hImageList, cb.icon);

        InvalidateRect(m_hWnd, NULL, FALSE);
        return pos == -1 ? (int)m_comboItems.size() : pos;
    }

    int ComboBox::Reset()
    {
        m_comboItems.clear();
        ImageList_RemoveAll(m_hImageList);
        InvalidateRect(m_hWnd, NULL, FALSE);
        return 0;
    }

    void ComboBox::SelectItem(int index)
    {
        if (index >=0 && index < m_comboItems.size())
        {
            if (m_selectedIndex != index)
            {
                m_selectedIndex = index;
                if (m_hWnd)
                {
                    InvalidateRect(m_hWnd, NULL, TRUE);
                }
            }
        }
    }

    void ComboBox::SelectItem(const std::wstring &value)
    {
        for (int index = 0; index < m_comboItems.size(); index++)
        {
            if (m_comboItems[index].value == value)
            {
                m_selectedIndex = index;
                break;
            }
        }
    }

    std::wstring ComboBox::GetCurentValue()
    {
        return m_comboItems[m_selectedIndex].value;
    }

    LRESULT ComboBox::ComboBoxSubclassProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam, UINT_PTR uIdSubclass, DWORD_PTR dwRefData)
    {

        ComboBox *This = reinterpret_cast<ComboBox *>(dwRefData);
        switch (uMsg)
        {
            case WM_MOUSEMOVE:
            case WM_MOUSELEAVE:
            case WM_LBUTTONDOWN:
            case WM_LBUTTONUP:
                This->HandleMouse(hWnd, uMsg);
                return 0;
            case WM_TOUCH:
                return 0;

            case WM_GETDLGCODE:
                if (This->m_theme.IsKeyboardFocused() && wParam == VK_LEFT || wParam == VK_RIGHT)
                {
                    return DLGC_WANTARROWS;
                }
                break;

            case WM_KEYDOWN:
                if (This->m_theme.IsKeyboardFocused())
                {
                    if (wParam == VK_SPACE || wParam == VK_RETURN || wParam == VK_GAMEPAD_A)
                    {
                        This->m_buttonPressed = true;
                        InvalidateRect(hWnd, NULL, TRUE);
                        This->ShowPopup();
                        return 0;
                    }
                    else if (wParam == VK_LEFT || wParam == VK_GAMEPAD_DPAD_LEFT)
                    {
                        if (This->m_selectedIndex > 0 )
                        {
                            This->m_selectedIndex -= 1;
                            InvalidateRect(This->m_hWnd, NULL, TRUE);
                            This->m_theme.SetKeyboardFocused(This->m_hWnd);
                            This->OnChanged.Notify();
                            return 0;
                        }
                    }
                    else if (wParam == VK_RIGHT || wParam == VK_GAMEPAD_DPAD_RIGHT)
                    {
                        if (This->m_selectedIndex < This->m_comboItems.size() - 1 )
                        {
                            This->m_selectedIndex += 1;
                            InvalidateRect(This->m_hWnd, NULL, TRUE);
                            This->m_theme.SetKeyboardFocused(This->m_hWnd);
                            This->OnChanged.Notify();
                            return 0;
                        }
                    }
                }
                break;
            case WM_SETFOCUS:
                if ( This->m_popup.IsVisible() )
                {
                    SetFocus(This->m_popup.GetHwnd());
                }
                break;


            case WM_PAINT:
            case WM_PRINTCLIENT:
                {
                    FluentDesign::DoubleBuferedPaint paint(hWnd, uMsg == WM_PRINTCLIENT ? (HDC)wParam : nullptr);

                    RECT rect = paint.ClientRect();
                    This->DrawComboBackground(hWnd, paint.MemDC(), rect);
                    rect.right -= This->m_theme.DpiScale(Layout_ChevronMargin);
                    This->DrawComboItem(hWnd, paint.MemDC(), rect, This->m_selectedIndex);
                    rect.right += This->m_theme.DpiScale(Layout_ChevronMargin);
                    This->DrawComboChevron(hWnd, paint.MemDC(), rect);
                }
                return 0;

            case WM_PRINT:
                return DefWindowProc(hWnd, uMsg, wParam, lParam);
            case WM_ERASEBKGND:
                return 1;
            case WM_NCDESTROY:
                RemoveWindowSubclass(hWnd, ComboBoxSubclassProc, uIdSubclass);
                break;
            }

        // Call original window procedure for default handling
        return DefSubclassProc(hWnd, uMsg, wParam, lParam);
    }

    void ComboBox::HandleMouse(HWND hWnd, UINT uMsg)
    {
        switch (uMsg)
        {
        case WM_MOUSEMOVE:
            if (!m_buttonMouseOver)
            {
                m_buttonMouseOver = true;
                InvalidateRect(hWnd, NULL, TRUE);

                // Track mouse leave
                TRACKMOUSEEVENT tme = {sizeof(TRACKMOUSEEVENT)};
                tme.dwFlags = TME_LEAVE;
                tme.hwndTrack = hWnd;
                TrackMouseEvent(&tme);
            }
            break;

        case WM_MOUSELEAVE:
            m_buttonMouseOver = false;
            m_buttonPressed = false;
            SendMessage(GetParent(hWnd), WM_NCMOUSELEAVE, 0, 0);
            InvalidateRect(hWnd, NULL, TRUE);
            break;

        case WM_LBUTTONDOWN:
            m_buttonPressed = true;
            InvalidateRect(hWnd, NULL, TRUE);
            ShowPopup();
            break;

        case WM_LBUTTONUP:
            m_buttonPressed = false;
            InvalidateRect(hWnd, NULL, TRUE);
            break;
        }
        return;
    }
    void ComboBox::DrawComboBackground(HWND hWnd, HDC hdc, RECT rect)
    {
            // Get button state
            bool enabled = IsWindowEnabled(hWnd);
            bool focused = (GetFocus() == hWnd);

            using namespace Gdiplus;
            Graphics graphics(hdc);

            // Enable anti-aliasing for smooth edges
            graphics.SetSmoothingMode(SmoothingModeAntiAlias);

            // Draw button background
            Color color = m_theme.GetColor(
                  !enabled          ? Theme::Colors::ComboDisabled                       // TODO Disabled Color
                : m_buttonPressed     ? Theme::Colors::ComboPressed
                : m_buttonMouseOver   ? Theme::Colors::ComboHover
                : Theme::Colors::Combo
            );

            RectF clientRect = ToRectF(rect);
            clientRect.Height -= 1;
            clientRect.Width -= 1;
            Pen pen(m_theme.GetColor(Theme::Colors::ComboBorder), m_theme.DpiScaleF(1));
            SolidBrush brush(color);
            Gdiplus::RoundRect(graphics, clientRect, (REAL)m_theme.GetSize_FocusCornerSize(), &brush, pen);
            return;
    }
    void ComboBox::DrawComboItem(HWND hWnd, HDC hdc, RECT rect, int itemId)
    {
        if (itemId < 0)
        {
            return;
        }
        bool enabled = IsWindowEnabled(hWnd);
        ComboItem &item = m_comboItems[itemId];
        // Draw text
        SetBkMode(hdc, TRANSPARENT);
        SetTextColor(hdc, enabled
            ? m_theme.GetColorRef(Theme::Colors::Text)
            : m_theme.GetColorRef(Theme::Colors::TextSecondary)
        );

        HFONT hOldFont = (HFONT)SelectObject(hdc, m_theme.GetFont_Text());

        rect.left += m_theme.DpiScale(Layout_LeftMargin);

        if (item.iconIndex != -1)
        {
            int imageY = rect.top + (rect.bottom - rect.top - m_theme.DpiScale(Layout_ImageSize)) / 2;
            ImageList_Draw(m_hImageList, item.iconIndex, hdc, rect.left, imageY, ILD_NORMAL);
            rect.left += m_theme.DpiScale(Layout_ImageSize + Layout_IconMargin);
        }
        else
        {
            if (!item.icon.empty())
            {
                RECT glyphRect = rect;
                glyphRect.right = glyphRect.left + m_theme.DpiScale(Layout_ImageSize);

                (HFONT)SelectObject(hdc, m_theme.GetFont_GlyphNormal());

                ::DrawText(hdc, item.icon.c_str(), -1, &glyphRect, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
                (HFONT) SelectObject(hdc, m_theme.GetFont_Text());
                rect.left += m_theme.DpiScale(Layout_ImageSize + Layout_IconMargin);
            }
        }

        ::DrawText(hdc, item.name.c_str(), -1, &rect,
                   DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        SelectObject(hdc, hOldFont);
        return;
    }
    void ComboBox::DrawComboChevron(HWND hWnd, HDC hdc, RECT rect)
    {
            rect.right -= m_theme.DpiScale(Layout_ChevronMargin);

            HFONT hOldFont = (HFONT)SelectObject(hdc, m_theme.GetFont_GlyphNormal());

            SetTextColor(hdc, m_theme.GetColorRef(Theme::Colors::Text));
            ::DrawText(hdc, L"\xE70D", -1, &rect,
                     DT_RIGHT | DT_VCENTER | DT_SINGLELINE);

            SelectObject(hdc, hOldFont);
    }

    void ComboBox::ShowPopup()
    {
        if (m_popup.IsVisible())
            return;

        OnDropDown.Notify();

        m_theme.SwapFocus(m_hWnd);

        // Calculate popup position (below the button)
        RECT buttonRect;
        GetWindowRect(m_hWnd, &buttonRect);
        InflateRect(&buttonRect, m_theme.DpiScale(Layout_LeftMargin) / 4, 0);

        int popupWidth = buttonRect.right - buttonRect.left;
        if (m_comboItems.empty())
        {
            return;
        }

        std::vector<Popup::PopupItem> popupItems;
        popupItems.reserve(m_comboItems.size());

        for (int i = 0; i < (int)m_comboItems.size(); i++)
        {
            popupItems.emplace_back(
                m_comboItems[i].icon,
                m_comboItems[i].name,
                delegateparam(HandleListClick, i),
                [this](HWND hWnd, HDC hdc, RECT rect, int itemId, bool selected, bool hovered)
                {
                    DrawComboItem(hWnd, hdc, rect, itemId);
                });
        }

        m_popup.OnSelectionChanged = [this]()
        {
            m_selectedIndex = m_popup.GetSelectedIndex();
            InvalidateRect(m_hWnd, NULL, TRUE);
        };

        m_popup.Show( m_hWnd, buttonRect.left, buttonRect.bottom + 2, popupItems, popupWidth, 0, m_selectedIndex );
    }

    void ComboBox::HandleListClick(int index)
    {
        if (index >= 0 && index < (int)m_comboItems.size())
        {
            SelectItem(index);
            OnChanged.Notify();
        }
    }
    void ComboBox::UpdateLayout()
    {
        if (!m_hWnd)
            return;

        SetWindowPos(m_hWnd, 0, 0, 0,
                     m_theme.DpiScale(m_designWidth),
                     m_theme.DpiScale(Layout_ComboHeight),
                     SWP_NOACTIVATE | SWP_NOMOVE | SWP_NOZORDER);

        ImageList_RemoveAll(m_hImageList);
        ImageList_Destroy(m_hImageList);

        m_hImageList = ImageList_Create(
            m_theme.DpiScale(Layout_ImageSize), m_theme.DpiScale(Layout_ImageSize),
            ILC_COLOR32 | ILC_MASK, 3, 1);

        for (ComboItem& item : m_comboItems)
        {
            if (item.iconIndex != -1 && !item.icon.empty())
                item.iconIndex = AddItemIcon(m_hImageList, item.icon);
        }
    }
}
