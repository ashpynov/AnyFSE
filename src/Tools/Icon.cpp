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


#include <filesystem>
#include <iostream>
#include <string>
#include <vector>
#include <locale>
#include <algorithm>
#include <cwchar>
#include <memory>
#include <shlobj_core.h>
#include "Logging/LogManager.hpp"
#include "Icon.hpp"
#include "Packages.hpp"

namespace AnyFSE::Tools::Icon
{
    static Logger log = LogManager::GetLogger("Tools/Icon");

    static CLSID PngEncoder()
    {
        UINT count = 0;
        UINT bufferSize = 0;
        Gdiplus::TRY(Gdiplus::GetImageEncodersSize(&count, &bufferSize));
        if (!count || !bufferSize)
            throw std::runtime_error("No image encoders are available");
        const std::unique_ptr<BYTE[]> buffer = std::make_unique<BYTE[]>(bufferSize);
        Gdiplus::ImageCodecInfo *encoders = reinterpret_cast<Gdiplus::ImageCodecInfo *>(buffer.get());
        Gdiplus::TRY(Gdiplus::GetImageEncoders(count, bufferSize, encoders));
        for (UINT index = 0; index < count; ++index)
        {
            if (encoders[index].MimeType && std::wcscmp(encoders[index].MimeType, L"image/png") == 0)
                return encoders[index].Clsid;
        }
        throw std::runtime_error("The PNG encoder is unavailable");
    }

    void SaveLogo(Gdiplus::Bitmap &source, int logoSize, const std::wstring &path, int canvasSize)
    {

        canvasSize = canvasSize ? canvasSize : logoSize;

        static const CLSID encoder = PngEncoder();

        Gdiplus::Bitmap output(canvasSize, canvasSize, PixelFormat32bppPARGB);
        Gdiplus::TRY(output.GetLastStatus());
        Gdiplus::Graphics graphics(&output);
        Gdiplus::TRY(graphics.Clear(Gdiplus::Color(0, 0, 0, 0)));
        Gdiplus::TRY(graphics.SetCompositingMode(Gdiplus::CompositingModeSourceCopy));
        Gdiplus::TRY(graphics.SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBicubic));
        Gdiplus::TRY(graphics.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHalf));
        const float width = static_cast<float>(source.GetWidth());
        const float height = static_cast<float>(source.GetHeight());
        const bool bottomLeft = logoSize < canvasSize;
        const float iconSize = static_cast<float>(logoSize);
        const float scale = (std::min)(iconSize / width, iconSize / height);
        const float x = bottomLeft ? 0.0f : (canvasSize - width * scale) / 2;
        const float y = bottomLeft ? canvasSize - height * scale : (canvasSize - height * scale) / 2;
        const Gdiplus::RectF destination(x, y, width * scale, height * scale);
        Gdiplus::ImageAttributes attributes;
        Gdiplus::TRY(attributes.SetWrapMode(Gdiplus::WrapModeTileFlipXY));
        Gdiplus::TRY(graphics.DrawImage(&source, destination, 0, 0, width, height, Gdiplus::UnitPixel, &attributes));
        Gdiplus::TRY(output.Save(path.c_str(), &encoder));
    }

    HICON LoadIconFromRaw(const std::vector<uint8_t> &imageData, int size)
    {
        if (imageData.empty() || size <= 0) return nullptr;

        // Create IStream from memory
        HICON hIcon = nullptr;
        IStream * pStream = nullptr;
        Gdiplus::Bitmap *bitmap = nullptr;

        HGLOBAL hGlobal = GlobalAlloc(GMEM_MOVEABLE, imageData.size());

        do
        {
            if (!hGlobal)
            {
                break;
            };

            void* pData = GlobalLock(hGlobal);
            if (!pData)
                break;
            memcpy(pData, imageData.data(), imageData.size());
            GlobalUnlock(hGlobal);

            HRESULT hr = CreateStreamOnHGlobal(hGlobal, TRUE, &pStream);
            if (FAILED(hr) || !pStream)
            {
                break;
            }
            hGlobal = nullptr; // The stream now owns the allocation (fDeleteOnRelease = TRUE).

            bitmap = new Gdiplus::Bitmap(pStream);
            if (!bitmap || bitmap->GetLastStatus() != Gdiplus::Ok)
            {
                break;
            }
            const UINT width = bitmap->GetWidth();
            const UINT height = bitmap->GetHeight();
            if (!width || !height)
                break;

            Gdiplus::Bitmap scaled(size, size, PixelFormat32bppPARGB);
            if (scaled.GetLastStatus() != Gdiplus::Ok)
                break;
            Gdiplus::Status drawStatus;
            {
                Gdiplus::Graphics graphics(&scaled);
                graphics.Clear(Gdiplus::Color(0, 0, 0, 0));
                graphics.SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBicubic);
                graphics.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHalf);
                Gdiplus::ImageAttributes attributes;
                attributes.SetWrapMode(Gdiplus::WrapModeTileFlipXY);
                const float scale = min(static_cast<float>(size) / width, static_cast<float>(size) / height);
                const float scaledWidth = width * scale;
                const float scaledHeight = height * scale;
                const Gdiplus::RectF destination((size - scaledWidth) / 2, (size - scaledHeight) / 2, scaledWidth, scaledHeight);
                drawStatus = graphics.DrawImage(bitmap, destination, 0, 0,
                    static_cast<float>(width), static_cast<float>(height), Gdiplus::UnitPixel, &attributes);
            }
            if (drawStatus == Gdiplus::Ok)
                scaled.GetHICON(&hIcon);
        } while (false);

        if (bitmap)  delete bitmap;
        if (pStream) pStream->Release();
        if (hGlobal) GlobalFree(hGlobal);

        return hIcon;
    }

    HICON LoadIconFromPNG(const std::wstring &pngPath, int size)
    {
        // Load the PNG image
        Gdiplus::Bitmap *bitmap = Gdiplus::Bitmap::FromFile(pngPath.c_str());
        if (!bitmap || bitmap->GetLastStatus() != Gdiplus::Ok)
        {
            delete bitmap;
            return nullptr;
        }

        // Convert to HICON
        HICON hIcon = nullptr;
        bitmap->GetHICON(&hIcon);
        delete bitmap;

        return hIcon;
    }
    HICON LoadIcon(const std::wstring &icon, int iconSize)
    {
        if (icon.empty())
        {
            return 0;
        }

        int index = 0;

        std::wstring iconPath = icon;

        if (icon[0]==L'@')
        {
            return LoadIconFromRaw(Packages::GetAppDisplayLogoRawBytes(iconPath.c_str() + 1, iconSize), iconSize);
        }

        std::filesystem::path path(iconPath);

        size_t commaPos = iconPath.find(L',');
        if (commaPos != std::wstring::npos)
        {
            path = icon.substr(0, commaPos);
            std::wstring indexStr = icon.substr(commaPos + 1);
            try
            {
                index = std::stoi(indexStr);
            }
            catch (const std::exception& ex)
            {
                log.Warn(ex, "Index is invalid: %ls", indexStr);
            }
        }

        if (!std::filesystem::exists(path))
        {
            log.Warn("Icon file not found %s", path.string().c_str());
            return NULL;
        }

        HICON hIcon;
        if (_wcsicmp(path.extension().wstring().c_str(), L".png") == 0)
        {
            hIcon = LoadIconFromPNG(path.wstring().c_str(), iconSize);
            if (!hIcon)
            {
                log.Warn(log.APIError(), "Cant load icon from PNG");
                return NULL;
            }
            else
            {
                return hIcon;
            }
        }

        HRESULT hr = SHDefExtractIconW(path.wstring().c_str(), index, 0, &hIcon, NULL, (DWORD)iconSize);

        if (hr != 0 || !hIcon)
        {
            log.Warn(log.APIError(), "No icon with index %d", index);
            return NULL;
        }

        return hIcon;
    }

    Gdiplus::Bitmap * LoadBitmapFromIcon(const std::wstring &icon, int iconSize)
    {
        HICON hIcon = Icon::LoadIcon(icon, iconSize);
        ICONINFO ii{};
        if (!hIcon || !GetIconInfo(hIcon, &ii))
        {
            if (hIcon) DestroyIcon(hIcon);
            return nullptr;
        }

        using namespace Gdiplus;

        // Bitmap(HICON) keeps only the 1-bit mask (jagged edges); read the color bitmap to keep the per-pixel alpha
        Bitmap * result = nullptr;
        if (ii.hbmColor)
        {
            Bitmap bmpIcon(ii.hbmColor, NULL);
            Rect rectBounds(0, 0, bmpIcon.GetWidth(), bmpIcon.GetHeight());
            BitmapData bmData;
            if (GetPixelFormatSize(bmpIcon.GetPixelFormat()) == 32
                && bmpIcon.LockBits(&rectBounds, ImageLockModeRead, bmpIcon.GetPixelFormat(), &bmData) == Ok)
            {
                bool hasAlpha = false;
                for (UINT y = 0; y < bmData.Height && !hasAlpha; ++y)
                {
                    const UINT32 * row = (const UINT32 *)((const BYTE *)bmData.Scan0 + (INT_PTR)y * bmData.Stride);
                    for (UINT x = 0; x < bmData.Width && !hasAlpha; ++x) hasAlpha = (row[x] >> 24) != 0;
                }
                if (hasAlpha)
                {
                    // Premultiplied is GDI+'s native blend format: faster scaled draws without dark fringes on the edges
                    Bitmap source(bmData.Width, bmData.Height, bmData.Stride, PixelFormat32bppARGB, (BYTE *)bmData.Scan0);
                    result = new Bitmap(bmData.Width, bmData.Height, PixelFormat32bppPARGB);
                    Graphics graphics(result);
                    graphics.DrawImage(&source, 0, 0, (INT)bmData.Width, (INT)bmData.Height);
                }
                bmpIcon.UnlockBits(&bmData);
            }
        }

        if (!result)
        {
            result = new Bitmap(hIcon); // legacy icon without alpha channel: mask transparency is all it has
        }

        DestroyIcon(hIcon);
        DeleteObject(ii.hbmColor);
        DeleteObject(ii.hbmMask);

        return result;
    }
}

namespace Icon = AnyFSE::Tools::Icon;
