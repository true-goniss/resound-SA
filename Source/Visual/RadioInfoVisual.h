#pragma once
#include "Fonts/DXFont.h"
#include "../Animations/OpacityAnimation.h"
#include "../Sound/Radio/RadioStation.h"
#include "RadioIcons.h"

/*
    Two labels are built from the same data and used by different means of tuning:

      the top label  - icon, station, artist and title at the top of the screen. Fades in,
                       stays for 3 seconds and fades out. It is shown when a station is tuned
                       with the mouse wheel or when a vehicle is entered.
      the wheel label - station, artist and title in the middle of the radio wheel, drawn for
                       as long as the wheel is open.

    Each one keeps its own state. While the wheel label is open the top label is hidden and
    cannot be shown, and closing the wheel does not bring the top label back.
*/
static class RadioInfoVisual
{
    static inline std::string wheelStationName = "";
    static inline std::string wheelArtistName = "";
    static inline std::string wheelTrackName = "";
    static inline bool wheelOpen = false;

    static inline std::string hudStationName = "";
    static inline std::string hudArtistName = "";
    static inline std::string hudTrackName = "";
    static inline std::string hudIconName = "";   // station the icon is looked up by
    static inline bool hudIsCustom = false;

    static inline int opacityText = 0;
    static inline int opacityTextOutline = 0;

    static inline OpacityAnimation* opacityAnimationText = new OpacityAnimation();
    static inline OpacityAnimation* opacityAnimationOutline = new OpacityAnimation();

    static void DrawRadioIcon(CSprite2d* icon, float x1, float y1, float x2, float y2, int opacity) {
        CRect rect = { x1, y1, x2, y2 };
        if (icon && icon->m_pTexture) icon->Draw(rect, CRGBA(255, 255, 255, opacity));
    }

public:

    // ---- the wheel label ----

    // replaces the top label, which must not come back once the wheel closes
    static void SetWheelLabel(const std::string& station, const std::string& artist, const std::string& title) {
        HideHudLabel();

        wheelStationName = station;
        wheelArtistName = artist;
        wheelTrackName = title;
        wheelOpen = true;
    }

    static void CloseWheelLabel() {
        wheelOpen = false;
    }

    static void DrawWheelLabel(DXFont* fontArtist, DXFont* fontTrack, float centerX, float centerY, float radius, float maxLineWidth) {

        if (!fontArtist || !fontTrack)
            return;

        const std::string lines[3] = { wheelStationName, wheelArtistName, wheelTrackName };

        // GTA V style: station only -> dead center, with a track -> above it, else the car
        // covers the label; long lines are cut with "...", an artist name is wider than the ring
        const bool hasTrackInfo = !wheelArtistName.empty() || !wheelTrackName.empty();
        const int lineSpacing = 6;

        if (hasTrackInfo) centerY -= radius * 0.15f;

        fontArtist->DrawCenteredBlock(lines, 3, centerX, centerY, lineSpacing,
            true, 2, D3DCOLOR_RGBA(0, 0, 0, 200), D3DCOLOR_RGBA(240, 240, 240, 255),
            fontTrack, maxLineWidth);
    }

    // ---- the top label ----

    // no-op while the wheel is open: the wheel shows the station then
    static void ShowHudLabel(const std::string& station, const std::string& artist, const std::string& title, const std::string& iconName, bool isCustom) {
        if (wheelOpen) return;

        hudStationName = station;
        hudArtistName = artist;
        hudTrackName = title;
        hudIconName = iconName;
        hudIsCustom = isCustom;

        opacityAnimationText->Activate();
        opacityAnimationOutline->Activate();
    }

    static void HideHudLabel() {
        opacityAnimationText->isAnimationNow = false;
        opacityAnimationOutline->isAnimationNow = false;
        opacityText = 0;
        opacityTextOutline = 0;
    }

    static bool IsHudLabelShowing() {
        return opacityAnimationText->isAnimationNow;
    }

    static bool IsHudLabelShowing(const std::string& station) {
        return opacityAnimationText->isAnimationNow && !hudIsCustom && hudIconName == station;
    }

    static void DrawHudLabel(DXFont* fontArtist, DXFont* fontTrack) {

        if (!fontArtist || !fontTrack)
            return;

        if (wheelOpen) return;

        opacityText = opacityAnimationText->GetValue(255, 500, 3000);
        opacityTextOutline = opacityAnimationOutline->GetValue(200, 500, 3000);

        float iconWidth = 80;
        float iconHeight = 80;

        float text_y1 = 140;
        float text_y2 = 180;
        float text_y3 = 220;

        int screenWidth = RsGlobal.maximumWidth;

        float x1 = (screenWidth / 2) - iconWidth / 2;
        float y1 = 40;
        float x2 = x1 + iconWidth;
        float y2 = 40 + iconHeight;

        CSprite2d* icon = RadioIcons::getIcon(hudIsCustom, false, hudIconName);
        if (!icon) {
            text_y1 -= iconHeight;
            text_y2 -= iconHeight;
            text_y3 -= iconHeight;
        }
        DrawRadioIcon(icon, x1, y1, x2, y2, opacityText);

        fontArtist->DrawCenteredOnTop(hudStationName.c_str(), true, 2, D3DCOLOR_RGBA(0, 0, 0, opacityTextOutline), D3DCOLOR_RGBA(240, 240, 240, opacityText), text_y1);
        fontTrack->DrawCenteredOnTop(hudArtistName.c_str(), true, 2, D3DCOLOR_RGBA(0, 0, 0, opacityTextOutline), D3DCOLOR_RGBA(240, 240, 240, opacityText), text_y2);
        fontTrack->DrawCenteredOnTop(hudTrackName.c_str(), true, 2, D3DCOLOR_RGBA(0, 0, 0, opacityTextOutline), D3DCOLOR_RGBA(240, 240, 240, opacityText), text_y3);
    }

    // ---- what is on the air ----

    // fills both labels, but only the one showing this very station
    static void SetTrackInfo(const std::string& station, const std::string& artist, const std::string& title) {
        if (!hudIsCustom && hudIconName == station) {
            hudArtistName = artist;
            hudTrackName = title;
        }

        if (wheelOpen && wheelStationName == station) {
            wheelArtistName = artist;
            wheelTrackName = title;
        }
    }
};
