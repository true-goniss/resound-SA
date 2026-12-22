/*
    Plugin-SDK (Grand Theft Auto) source file
    Authors: GTA Community. See more here
    https://github.com/DK22Pac/plugin-sdk
    Do not delete this comment block. Respect others' work!
*/

#pragma once
#include "plugin.h"
#include "RenderWare.h"
#include "d3dx9.h"
#include "../../Utils/Utils.h"
#ifndef GTASA
#include "rwd3d9.h"
#endif

using namespace plugin;

class DXFont {
    void DrawOutline(float outlinePx, RECT rect, D3DCOLOR color, const char* text, UINT format = DT_CENTER) {
        float outline_x[] = {
            outlinePx,
            -outlinePx,
            0.0f,
            0.0f,
            outlinePx,
            -outlinePx,
            outlinePx,
            -outlinePx,
        };

        float outline_y[] = {
            0.0f,
            0.0f,
            outlinePx,
            -outlinePx,
            outlinePx,
            outlinePx,
            -outlinePx,
            -outlinePx,
        };

        for (int i = 0; i < 8; i++) {
            RECT outlineRect = rect;
            OffsetRect(&outlineRect, outline_x[i], outline_y[i]);
            m_pD3DXFont->DrawTextA(NULL, text, -1, &outlineRect, format, color);
        }
    }

public:

    ID3DXFont* m_pD3DXFont;

    void InitFont(const char* fontPath, const char* fontName, const int size) {

        char path[1024];
        // the .asi may sit in scripts\ or the game root: resolve the TTF from the game dir, not PLUGIN_PATH
        sprintf(path, "%s\\resound\\fonts\\%s", Utils::GetCurrentDirectory().c_str(), fontPath);

        char name[256];
        sprintf(name, "%s", fontName);

        if (AddFontResourceEx(path, FR_PRIVATE, NULL)) {
            HRESULT h = AddFont(size, 0, 1, 0, name, &m_pD3DXFont);
            //if (h != S_OK);
        }

    }

    long AddFont(int height, int width, int charSet, int quality, char fontName[128], LPD3DXFONT* font) {
        return D3DXCreateFontA((LPDIRECT3DDEVICE9)GetD3DDevice(), height, width, FW_NORMAL, 0, FALSE, charSet, OUT_DEFAULT_PRECIS, quality, DEFAULT_PITCH | FF_DONTCARE, fontName, font);
    }

    void DestroyFont() {
        if (m_pD3DXFont) {
            m_pD3DXFont->Release();
            m_pD3DXFont = NULL;
        }
    }

    void DrawCenteredOnTop(const char* text, bool outline, float outlinePx, D3DCOLOR outlineColor, D3DCOLOR textColor, int offsetFromTheTop) {
        if (m_pD3DXFont) {
            RECT rect;
            rect.left = 0;
            rect.top = 0;
            rect.bottom = RsGlobal.maximumHeight;
            rect.right = RsGlobal.maximumWidth;

            RECT textSizeRect = rect;
            m_pD3DXFont->DrawTextA(NULL, text, -1, &textSizeRect, DT_CALCRECT, 0);

            // center the text almost at the top
            int screenWidth = RsGlobal.maximumWidth;
            int textWidth = textSizeRect.right - textSizeRect.left;
            int textHeight = textSizeRect.bottom - textSizeRect.top;
            int x = (screenWidth - textWidth) / 2; // Center horizontally
            int y = offsetFromTheTop; // y offset

            RECT centeredRect = { x, y, x + textWidth, y + textHeight };

            if (outline) DrawOutline(outlinePx, centeredRect, outlineColor, text);
            m_pD3DXFont->DrawTextA(NULL, text, -1, &centeredRect, DT_TOP, textColor);
        }
    }

    void DrawCentered(const char* text, bool outline, float outlinePx, D3DCOLOR outlineColor, D3DCOLOR textColor, int offset_Y) {
        if (m_pD3DXFont) {
            RECT rect;
            rect.left = 0;
            rect.top = 0;
            rect.bottom = RsGlobal.maximumHeight;
            rect.right = RsGlobal.maximumWidth;

            RECT textSizeRect = rect;
            m_pD3DXFont->DrawTextA(NULL, text, -1, &textSizeRect, DT_CALCRECT, 0);

            // center the text almost at the top
            int screenWidth = RsGlobal.maximumWidth;
            int screenHeight = RsGlobal.maximumHeight;
            int textWidth = textSizeRect.right - textSizeRect.left;
            int textHeight = textSizeRect.bottom - textSizeRect.top;
            int x = (screenWidth - textWidth) / 2; // Center horizontally
            int y = (screenHeight - textHeight) / 2 + offset_Y; // Center vertically + offset

            RECT centeredRect = { x, y, x + textWidth, y + textHeight };

            if (outline) DrawOutline(outlinePx, centeredRect, outlineColor, text);
            m_pD3DXFont->DrawTextA(NULL, text, -1, &centeredRect, DT_TOP, textColor);
        }
    }

    // text drawn inside a ready rect with the outline offsetting the same way
    // (right-aligned hint plate lines)
    void DrawInRect(const char* text, const RECT& rect, D3DCOLOR outlineColor, D3DCOLOR textColor, UINT format = DT_RIGHT, bool outline = true, float outlinePx = 2) {
        if (!m_pD3DXFont) return;
        RECT r = rect;
        if (outline) DrawOutline(outlinePx, r, outlineColor, text, format);
        m_pD3DXFont->DrawTextA(NULL, text, -1, &r, format, textColor);
    }

    static std::string FitTextWithEllipsis(ID3DXFont* font, const std::string& text, float maxWidth) {
        if (!font || maxWidth <= 0.0f) return text;

        RECT measure = { 0, 0, RsGlobal.maximumWidth, RsGlobal.maximumHeight };
        RECT size = measure;
        font->DrawTextA(NULL, text.c_str(), -1, &size, DT_CALCRECT, 0);
        if (size.right - size.left <= maxWidth) return text;

        // binary search for the longest prefix that still fits
        const std::string suffix = "...";
        size_t low = 1, high = text.size(), fit = 0;
        while (low <= high) {
            size_t mid = (low + high) / 2;
            std::string candidate = text.substr(0, mid) + suffix;
            RECT r = measure;
            font->DrawTextA(NULL, candidate.c_str(), -1, &r, DT_CALCRECT, 0);
            if (r.right - r.left <= maxWidth) { fit = mid; low = mid + 1; }
            else high = mid - 1;
        }

        std::string cut = text.substr(0, fit);
        while (!cut.empty() && cut.back() == ' ') cut.pop_back();   // no space before the dots
        return cut + suffix;
    }

    // lines centered as one block, like the GTA V wheel label;
    // a line wider than maxWidth is cut with "..." (0 = no limit)
    void DrawCenteredBlock(const std::string lines[], int linesCount, float centerX, float centerY, int lineSpacing,
        bool outline, float outlinePx, D3DCOLOR outlineColor, D3DCOLOR textColor, DXFont* linesFont = nullptr,
        float maxWidth = 0.0f) {
        if (!m_pD3DXFont) return;

        if (linesCount > 3) linesCount = 3;

        // first line = this font, the rest = linesFont
        DXFont* fonts[3] = { this, linesFont ? linesFont : this, linesFont ? linesFont : this };

        RECT measureRect = { 0, 0, RsGlobal.maximumWidth, RsGlobal.maximumHeight };

        int lineHeights[3] = { 0, 0, 0 };
        int lineTextIndex[3] = { -1, -1, -1 };
        int totalHeight = 0;
        int drawnCount = 0;

        for (int i = 0; i < linesCount; i++) {
            if (lines[i].empty() || !fonts[i]->m_pD3DXFont) continue;

            RECT textSizeRect = measureRect;
            fonts[i]->m_pD3DXFont->DrawTextA(NULL, lines[i].c_str(), -1, &textSizeRect, DT_CALCRECT, 0);

            lineTextIndex[drawnCount] = i;
            lineHeights[drawnCount] = textSizeRect.bottom - textSizeRect.top;
            totalHeight += lineHeights[drawnCount];
            drawnCount++;
        }

        if (drawnCount == 0) return;

        totalHeight += lineSpacing * (drawnCount - 1);

        int y = (int)centerY - totalHeight / 2;

        for (int i = 0; i < drawnCount; i++) {
            const int textIndex = lineTextIndex[i];
            DXFont* font = fonts[textIndex];

            std::string shown = lines[textIndex];
            if (maxWidth > 0.0f) shown = FitTextWithEllipsis(font->m_pD3DXFont, shown, maxWidth);

            RECT textSizeRect = measureRect;
            font->m_pD3DXFont->DrawTextA(NULL, shown.c_str(), -1, &textSizeRect, DT_CALCRECT, 0);

            int textWidth = textSizeRect.right - textSizeRect.left;
            int x = (int)centerX - textWidth / 2;

            RECT centeredRect = { x, y, x + textWidth, y + lineHeights[i] };

            if (outline) font->DrawOutline(outlinePx, centeredRect, outlineColor, shown.c_str());
            font->m_pD3DXFont->DrawTextA(NULL, shown.c_str(), -1, &centeredRect, DT_TOP, textColor);

            y += lineHeights[i] + lineSpacing;
        }
    }

    DXFont() : m_pD3DXFont(nullptr) {
        m_pD3DXFont = NULL;

        Events::shutdownRwEvent.Add([this] { DestroyFont(); });
        Events::d3dLostEvent.Add([this] { DestroyFont(); });
    }

    ~DXFont() {
        DestroyFont();
    }
};