#pragma once
#include "Animations/ShowFromDownAnimation.h"
#include "extensions/ScriptCommands.h"
#include <plugin.h>

#include "Utils/Compatibility.h"
#include "Utils/Keys.h"
#include "Utils/KeyGesture.h"
#include "Utils/GamePausedWatcher.h"
#include "Settings/ResoundConfig.h"
#include "Visual/HintVisual.h"
#include "Visual/Fonts/Fonts.h"
#include "Visual/Textures/CassettePlayer/CassetteTextures.h"
#include "Visual/Textures/CassettePlayer/CassetteInterfaceTextures.h"
#include "Visual/Textures/CassettePlayer/CassettePlayerTextures.h"
#include "Visual/RadioInfoVisual.h"

#include "Sound/Cassette/CassettePlayer_Music.h"

using namespace plugin;

	static class CassettePlayer
{
    static inline bool initialized = false;
    static inline ShowFromDownAnimation* showFromDownAnimation = new ShowFromDownAnimation();

    static inline float showFromDownAnimTime = 350.0f;

    static inline unsigned int last_show_keypressed = CurrentTime();
    static inline unsigned int last_show_event_time = CurrentTime();
    static inline bool show_direction = false;

    static inline KeyGesture cassetteGesture;

    // fed by GamePausedWatcher: the after-fade draw pass runs under the pause menu too
    static inline bool gamePausedNow = false;

    static void ProcessShowState() {

        DetectLegacyDoubleTap();

        cassetteGesture.Update(ResoundConfig::cassette.show.Held(), CurrentTime());

        CPed* playa = FindPlayerPed();

        if (Command<Commands::IS_CHAR_DEAD>(playa) || Command<Commands::HAS_CHAR_BEEN_ARRESTED>(playa))
        {
            showFromDownAnimTime = 6500;
            Hide();
        }
        else {
            showFromDownAnimTime = 350.0f;

            const bool wantShow = cassetteGesture.ShouldShow();
            if (wantShow != show_direction) {
                show_direction = wantShow;

                showFromDownAnimation->Activate(show_direction);

                Compatibility::SetPrintOffsetX(show_direction, -500);
            }
        }
    }

    // legacy double tap points at new binding; mode double retains old behavior, no hint
    static void DetectLegacyDoubleTap() {
        if (ResoundConfig::cassette.mode == KeyGesture::Mode::DoublePress || !ResoundConfig::general.textHints) return;

        const int plainButton = ResoundConfig::ButtonBinding::ToKeyStateCode(ResoundConfig::cassette.show.button);
        if (!Keys::GetKeyJustDown(plainButton)) return;
        // modifier held constitutes the real gesture already
        if (ResoundConfig::cassette.show.modifier
            && Keys::GetKeyDown(ResoundConfig::ButtonBinding::ToKeyStateCode(ResoundConfig::cassette.show.modifier))) return;

        unsigned int now = CurrentTime();
        if (now - last_show_event_time < 800) return;

        if (now - last_show_keypressed < (unsigned int)ResoundConfig::cassette.doubleInterval) {
            last_show_event_time = now;
            HintVisual::Show("A double press no longer opens the cassette player. Open or close it with " + ResoundConfig::cassette.show.Name());
        }
        else {
            last_show_keypressed = now;
        }
    }

    static void DrawTextures(float percentPlayback, float playbackSpeed, bool isRewind, bool trackIsPlaying, float showFromDownPercent) {

        if (CassetteInterfaceTextures::textureCurrent.empty()) CassetteInterfaceTextures::textureCurrent = "stop";

        float playerYposition = Utils::Lerp(-380, 12, showFromDownPercent / 100);

        float cassetteYposition = playerYposition + 338;

        float interfaceAndFrameWidth = 400.45f;
        float interfaceAndFramePosX = 480.45f;
        float frameWidth = 253;


        float interfaceHeight = 95.1f;
        float interfacePosY = interfaceHeight + playerYposition;

        float frameHeight = 326.1;
        float framePosY = frameHeight + interfacePosY;

        CassetteTextures::Initialize();
        CassettePlayerTextures::DrawBackground(interfaceAndFramePosX, interfacePosY + frameWidth, interfaceAndFramePosX - interfaceAndFrameWidth, framePosY - frameHeight);
        CassetteTextures::Draw(percentPlayback, playbackSpeed, isRewind, trackIsPlaying);
        CassetteTextures::setCoordY(cassetteYposition);
        CassettePlayerTextures::DrawFrame(interfaceAndFramePosX, interfacePosY + frameWidth, interfaceAndFramePosX - interfaceAndFrameWidth, framePosY - frameHeight);


        CassetteInterfaceTextures::Draw(interfaceAndFramePosX, interfacePosY, interfaceAndFramePosX - interfaceAndFrameWidth, interfacePosY - interfaceHeight);
    }

    static void DeleteTextures() {
        CassetteTextures::Delete();
        CassetteInterfaceTextures::Delete();
        CassettePlayerTextures::Delete();
    }

    static inline CassettePlayer_Music* cassPlayerMus = new CassettePlayer_Music();

    public:

    static void Initialize() {
        if (initialized) return;
        initialized = true;

        cassetteGesture.Configure(ResoundConfig::cassette.mode, ResoundConfig::cassette.doubleInterval, ResoundConfig::general.intervalLongPress);

        GamePausedWatcher::AddHandler([](GamePausedWatcher::EventType eventType) {
            gamePausedNow = (eventType == GamePausedWatcher::EventType::Paused);
        });

        cassPlayerMus->soundPlayer->setOnNewTrackPlayed(
            [](const std::string& musicfile) {

                const std::string& rawFilename = Utils::remove_music_extension(musicfile);
                std::pair artistAndName = Utils::GetTrackArtistAndName(rawFilename);

                TrackInfoVisual::ShowWithAnimation(artistAndName.first, artistAndName.second);
            }
        );

        // after-fade: the game's bottom HUD text draws later and would print over the panel
        Events::drawAfterFadeEvent += [] {

            if (gamePausedNow) return;

            bool isRewindNow = cassPlayerMus->soundPlayer->isRewindNow;

            float playbackSpeed = isRewindNow ? cassPlayerMus->soundPlayer->rewindSpeed : cassPlayerMus->soundPlayer->playbackSpeed;

            DrawTextures(cassPlayerMus->soundPlayer->percentPlayback(), playbackSpeed, isRewindNow, IsNowActive(), showFromDownAnimation->GetValue(showFromDownAnimTime));

            // the hint plate reads this flag on its own pass (registered after ours)
            HintVisual::panelOnScreen = IsPanelOnScreen();

            if (TrackInfoVisual::opacityAnimationText->isAnimationNow)
            {
                TrackInfoVisual::DrawTrackInfo(
                    Fonts::getFontArtist(), 
                    Fonts::getFontTrack()
                );
            }
            else if
               (RadioInfoVisual::IsHudLabelShowing())
            {
                RadioInfoVisual::DrawHudLabel(
                    Fonts::getFontArtist(), 
                    Fonts::getFontTrack()
                );
            }
        };

        Events::processScriptsEvent += [] {
            ProcessShowState();
        };

        Events::shutdownRwEvent += [] {
            DeleteTextures();
            TrackInfoVisual::Delete();
        };
    }

    static void Hide() {
        // External hide must reset the gesture latch; otherwise the panel pops back
        cassetteGesture.Reset();

        if (!showFromDownAnimation->isAnimationNow) {

            showFromDownAnimation->Activate(false);
            PauseMusic();
        }
    }

    static bool IsNowActive() {
        if (!Utils::timePassedEnough(cassPlayerMus->timeLastKeypress, 1500)) return true;

        bool isActive = cassPlayerMus->soundPlayer->isRewindNow || cassPlayerMus->soundPlayer->getTrackState() == 1;
        return isActive;
    }

    // IsPanelOnScreen reports if the panel is above its bottom resting place: sliding in, shown, or sliding out.
    static bool IsPanelOnScreen() {
        return showFromDownAnimation->GetValue((int)showFromDownAnimTime) > 1.0f;
    }

    static void PauseMusic() {
        
        cassPlayerMus->PauseTrack(false);
    }
};