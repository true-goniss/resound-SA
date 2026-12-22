#pragma once
#include <string>
#include <game_sa/CSprite2d.h>
#include "plugin.h"

#include "Fonts/DXFont.h"
#include "Fonts/Fonts.h"
#include "../Animations/OpacityAnimation.h"
#include "../Utils/GamePausedWatcher.h"
#include "../Utils/Utils.h"

// all hint texts live here: plate in the bottom right, every size from the screen, nothing fixed
static class HintVisual
{
public:

    // the plate lifts above the cassette while it is on screen
    static inline bool panelOnScreen = false;

    // fed by GamePausedWatcher: after-fade runs under the pause menu too
    static inline bool pausedNow = false;

    static void Initialize() {
        if (initialized) return;
        initialized = true;

        // we come up mid-gameplay, past initRwEvent: make the font now, the events
        // below only carry it through the later device resets
        InitFont();

        Events::initRwEvent.Add([] { InitFont(); });
        Events::d3dResetEvent.Add([] { InitFont(); });
        GamePausedWatcher::AddHandler([](GamePausedWatcher::EventType eventType) {
            pausedNow = (eventType == GamePausedWatcher::EventType::Paused);
        });
        // after-fade: covers the HUD station name drawn later than drawingEvent; the pause gate keeps it off the pause menu
        Events::drawAfterFadeEvent += [] { Draw(); };
    }

    static void Show(const std::string& t) {
        text = t;
        animation->Activate();
    }

    // a one-line centered label in the scaled font (the color preset name at the wheel)
    static void DrawCenteredLabel(const std::string& s, int yFromTop) {
        if (s.empty() || !font->m_pD3DXFont) return;
        font->DrawCenteredOnTop(s.c_str(), true, 2, D3DCOLOR_RGBA(0, 0, 0, 200), D3DCOLOR_RGBA(240, 240, 240, 255), yFromTop);
    }

private:

    static inline bool initialized = false;
    static inline DXFont* font = new DXFont();
    static inline OpacityAnimation* animation = new OpacityAnimation();
    static inline std::string text;

    // fixed pixel sizes would fall apart on resolutions away from 1080p
    static int FontHeight() {
        int h = RsGlobal.maximumHeight / 45;
        if (h < 14) h = 14;
        if (h > 40) h = 40;
        return h;
    }

    static void InitFont() {
        font->DestroyFont();
        const char* fontPath = "Bank_Gothic_Medium.ttf";
        const char* fontName = "Bank Gothic(RUS BY LYAJKA)";
        font->InitFont(fontPath, fontName, FontHeight());
    }

    static void Draw() {
        if (pausedNow) return;
        if (!animation->isAnimationNow || text.empty() || !font->m_pD3DXFont) return;

        const int opacity = animation->GetValue(255, 300, 3500);
        if (opacity <= 0) return;

        const float W = (float)RsGlobal.maximumWidth;
        const float H = (float)RsGlobal.maximumHeight;
        const int fontH = FontHeight();
        const float margin = H * 0.035f;
        const float padX = fontH * 0.7f;
        const float padY = fontH * 0.45f;
        const float maxTextWidth = W * 0.4f;

        std::string line1, line2;
        Wrap(text, font->m_pD3DXFont, maxTextWidth, line1, line2);

        const RECT m1 = Measure(line1);
        const RECT m2 = Measure(line2);
        const float h1 = (float)(m1.bottom - m1.top);
        const float h2 = line2.empty() ? 0.0f : (float)(m2.bottom - m2.top);
        const float lineGap = h2 > 0.0f ? fontH * 0.15f : 0.0f;

        float textW = (float)(m1.right - m1.left);
        if (h2 > 0.0f && (float)(m2.right - m2.left) > textW) textW = (float)(m2.right - m2.left);

        float x2 = W - margin;
        float x1 = x2 - (textW + padX * 2.0f);
        float y2 = H - margin;
        // cassette frame top ~ 20% height: 640x448 geometry, the fraction holds everywhere
        if (panelOnScreen) {
            const float limit = H * 0.18f;
            if (y2 > limit) y2 = limit;
        }
        const float y1 = y2 - (h1 + h2 + lineGap + padY * 2.0f);

        const int plateOpacity = opacity * 160 / 255;
        const CRGBA plate(0, 0, 0, plateOpacity);
        CSprite2d::DrawRectXLU(CRect(x1, y1, x2, y2), plate, plate, plate, plate);

        const D3DCOLOR outline = D3DCOLOR_RGBA(0, 0, 0, opacity * 200 / 255);
        const D3DCOLOR textColor = D3DCOLOR_RGBA(240, 240, 240, opacity);

        RECT r1 = { (LONG)(x1 + padX), (LONG)(y1 + padY), (LONG)(x2 - padX), (LONG)(y1 + padY + h1) };
        font->DrawInRect(line1.c_str(), r1, outline, textColor);

        if (h2 > 0.0f) {
            RECT r2 = { (LONG)(x1 + padX), (LONG)(y1 + padY + h1 + lineGap), (LONG)(x2 - padX), (LONG)(y1 + padY + h1 + lineGap + h2) };
            font->DrawInRect(line2.c_str(), r2, outline, textColor);
        }
    }

    // split long lines at a middle space; unsplittable stays one line
    static void Wrap(const std::string& s, ID3DXFont* f, float maxW, std::string& l1, std::string& l2) {
        RECT size = Measure(s);
        if ((float)(size.right - size.left) <= maxW) {
            l1 = s;
            return;
        }
        size_t mid = s.size() / 2;
        size_t cut = s.find(' ', mid);
        if (cut == std::string::npos) cut = s.rfind(' ', mid);
        if (cut == std::string::npos || cut == 0) {
            l1 = s;
            return;
        }
        l1 = s.substr(0, cut);
        l2 = s.substr(cut + 1);
    }

    static RECT Measure(const std::string& s) {
        RECT r = { 0, 0, RsGlobal.maximumWidth, RsGlobal.maximumHeight };
        if (s.empty() || !font->m_pD3DXFont) {
            r.bottom = r.top = 0;
            return r;
        }
        font->m_pD3DXFont->DrawTextA(NULL, s.c_str(), -1, &r, DT_CALCRECT, 0);
        return r;
    }
};
