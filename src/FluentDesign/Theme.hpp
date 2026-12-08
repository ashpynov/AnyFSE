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


#pragma once

#include <map>
#include <windows.h>
#include "Tools/Event.hpp"
#include "Tools/GdiPlus.hpp"

namespace FluentDesign
{
    class Theme
    {
    public:
        enum Colors
        {
            Default = -1,
            Transparent = 0,
            Text,
            TextSecondary,
            TextDisabled,
            TextAccented,
            TextInactiveHeader,

            FocusFrame,

            Panel,
            PanelHover,
            PanelBorder,

            Dialog,
            Footer,

            ToggleBorderOn,
            ToggleBorderOff,
            ToggleTrackOn,        // accented color
            ToggleTrackOnPressed, // accented color darker
            ToggleTrackOff,
            ToggleTrackOffHover,
            ToggleThumbOn,
            ToggleThumbOff,
            ToggleBorderOnDisabled,
            ToggleTrackOnDisabled,
            ToggleThumbOnDisabled,
            ToggleBorderOffDisabled,
            ToggleTrackOffDisabled,
            ToggleThumbOffDisabled,

            Combo,
            ComboDisabled,
            ComboHover,
            ComboPressed,
            ComboBorder,
            ComboPopup,
            ComboPopupBorder,
            ComboPopupSelected,
            ComboPopupSelectedMark, // accented color
            ComboPopupHover,

            Edit,
            EditHover,
            EditAccent,
            EditFocus,
            EditAccentFocus, // accented color
            EditBorder,
            EditBorderFocus,

            Button,
            ButtonHover,
            ButtonPressed,
            ButtonBorder,
            ButtonBorderHover,
            ButtonBorderPressed,

            ScrollThumb,
            ScrollThumbStroke,
            ScrollTrack,

            Breadcrumb,
            BreadcrumbLink,
            BreadcrumbLinkHover,
            BreadcrumbLinkPressed,

            CloseButton,
            CloseButtonHover,
            CloseButtonPressed,

            SplashBack,

            Max
        };

    private:
        ULONG m_dpi;
        ULONG m_baseDpi;
        ULONG_PTR m_gdiplusToken;

        bool m_isDark;
        COLORREF m_accentColor;

        HWND m_hParentWnd;
        HFONT m_hPrimaryFont = nullptr;
        HFONT m_hPrimaryBoldFont = nullptr;
        HFONT m_hLargeFont = nullptr;
        HFONT m_hSecondaryFont = nullptr;
        HFONT m_hGlyphFont = nullptr;
        HFONT m_hIconFont = nullptr;
        HFONT m_hTitleFont = nullptr;
        HFONT m_hGlyphNormalFont = nullptr;

        HBRUSH m_hDialogBack = nullptr;

        COLORREF m_colors[Colors::Max + 1];

        static const int m_primarySize = 14;
        static const int m_largeSize = 20;
        static const int m_secondarySize = 12;
        static const int m_glyphSize = 10;
        static const int m_glyphNormalSize = 14;
        static const int m_iconSize = 24;
        static const int m_iconGlyphSize = 20;
        static const int m_titleSize = 28;
        static const int m_cornerSize = 16;
        static const int m_focusWidth = 2;
        static const int m_focusMargins = 1;
        static const int m_focusToggleMargins = 8;
        static const int m_focusCornerSize = 10;

        bool m_isKeyboardFocus;
        HWND m_lastFocused;
        bool m_swappingFocus;
        std::list<HWND> m_childsList;
        DWORD GetGrey(BYTE lumen);

        DWORD GetAccent(BYTE lumen);

        void LoadColors();
        void CreateFonts();
        void FreeFonts();

        static LRESULT CALLBACK DialogSubclassProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam, UINT_PTR uIdSubclass, DWORD_PTR dwRefData);
        static LRESULT ControlParentSublassProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam, UINT_PTR uIdSubclass, DWORD_PTR dwRefData);
        static LRESULT ControlSublassProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam, UINT_PTR uIdSubclass, DWORD_PTR dwRefData);

        void SendNotifyFocus(HWND hWnd);

        public:
        Theme(HWND hParentWnd = NULL);
        void AttachWindow(HWND hHostWnd);
        void UpdateDpi(ULONG dpi);
        void AttachDlg(HWND hParentWnd);

        void RegisterChild(HWND hChild);

        const HWND GetHwnd() const { return m_hParentWnd; }

        bool IsKeyboardFocused()
        {
            return m_isKeyboardFocus;
        }
        bool SetKeyboardFocused(HWND hwnd);
        void SwapFocus(HWND hWnd);

        ~Theme();

        float FocusOffsetByWndClass(HWND hwnd);

        void DrawFocusFrame(HDC hdc, const RECT &clientRect, float offset);

        void DrawChildFocus(HDC hdc, HWND parent, HWND child);

        Event OnDPIChanged;
        Event OnThemeChanged;

        const bool IsDark() { return m_isDark; }

        const int DpiUnscale(int scaledSize);
        const float DpiUnscaleF(int scaledSize);
        const float DpiUnscaleF(float scaledSize);

        const int DpiScale(int designSize);
        const float DpiScaleF(int designSize);
        const float DpiScaleF(float designSize);

        const RECT DpiScale(const RECT &designRect);
        const RECT DpiUnscale(const RECT &actualRect);

        const Gdiplus::RectF DpiUnscaleF(const RECT &actualRect);
        const RECT DpiScale(const Gdiplus::RectF &designRectF);

        const void DpiUnscaleChilds(HWND parent, std::map<HWND,Gdiplus::RectF>& storage);
        const void DpiScaleChilds(HWND parent, const std::map<HWND,Gdiplus::RectF>& storage);

        const void ReflowChilds(HWND parent);

        bool IsDarkThemeEnabled();
        COLORREF GetAccentColor();

        const HFONT GetFont_Text() { return m_hPrimaryFont; }
        const HFONT GetFont_TextBold() { return m_hPrimaryBoldFont; }
        const HFONT GetFont_TextSecondary() { return m_hSecondaryFont; }
        const HFONT GetFont_TextLarge() { return m_hLargeFont; }
        const HFONT GetFont_Glyph() { return m_hGlyphFont; }
        const HFONT GetFont_GlyphNormal() { return m_hGlyphNormalFont; }
        const HFONT GetFont_Title() { return m_hTitleFont; }
        const HFONT GetFont_Icon() { return m_hIconFont; }

        // colors
        const DWORD ReverseRGB(DWORD rgb) { return RGB(rgb >> 16, rgb >> 8, rgb); }
        const DWORD GetColor(Colors code) { return code ? ReverseRGB(m_colors[code]) | 0xFF000000 : 0; }
        const COLORREF GetColorRef(Colors code) { return m_colors[code]; }

        // Constants
        const int GetSize_Text() { return DpiScale(m_primarySize); }
        const int GetSize_TextLarge() { return DpiScale(m_largeSize); }
        const int GetSize_TextSecondary() { return DpiScale(m_secondarySize); }
        const int GetSize_Glyph() { return DpiScale(m_glyphSize); }
        const int GetSize_GlyphNormal() { return DpiScale(m_glyphNormalSize); }
        const int GetSize_Icon() { return DpiScale(m_iconSize); }
        const int GetSize_GlyphIcon() { return DpiScale(m_iconGlyphSize); }
        const int GetSize_Title() { return DpiScale(m_titleSize); }
        const int GetSize_Corner() { return DpiScale(m_cornerSize); }

        const int GetSize_FocusWidth() { return DpiScale(m_focusWidth); }
        const int GetSize_FocusCornerSize() { return DpiScale(m_focusCornerSize); }
        const int GetSize_FocusMargins() { return DpiScale(m_focusMargins); }

        void KeyboardNavigate(WORD direction);
        static double GetDistance(RECT from, RECT to, POINT direction);
        static double GetDistance(POINT from, POINT to, POINT direction);
    };

}