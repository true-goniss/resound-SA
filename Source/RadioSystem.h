#pragma once
#include "CAEAudioHardware.h"
#include "CAERadioTrackManager.h"
#include "CAudioEngine.h";
#include "plugin.h"

#include "CassettePlayer.h"
#include "Sound/Radio/RadioStation.h"
#include "Sound/Radio/RadioStation_IIIVC.h"
#include "Sound/Radio/RadioStation_V.h"
#include "Sound/Radio/RadioStation_V_Talk.h"
#include "Sound/Radio/RadioStation_ConsistentlyPlayed.h"

#include "Utils/GamePausedWatcher.h"

#include "Settings/Settings.h"
#include "Sound/Radio/Utils/MusicTracksNames_SA.h"
#include "Utils/pragmascope/pragmascope_client.h"

#include "Components/RadioWheel/RadioWheel.h"

namespace fs = std::filesystem;

using namespace plugin;

static class RadioSystem
{
    static inline RadioWheel* radioWheel = new RadioWheel();;
    static inline PragmaScope* sysScope = new PragmaScope("RadioSystem", "MainLoop");

    static inline SoundPlayer* testPlayer = nullptr;

    public:

    static inline void Initialize() {

        if (Initialised) return;

        Initialised = true;

        AudioResourceManager::Init();

        testPlayer = new SoundPlayer("resound\\radio\\Non Stop Pop\\", false);

        patch::RedirectJump(0x4EB660, RadioSystem::Event_SA_RetuneRadio); // CAERadioTrackManager::CheckForStationRetune()
        patch::RedirectJump(0x507030, RadioSystem::Disable_SA_RadioName); // CAudioEngine::DisplayRadioStationName

        Events::gameProcessEvent += [] {
            ManagePlayback();
        };

        Events::reInitGameEvent += [] {
            RandomizeCustomStations();
        };

        GamePausedWatcher::AddHandler([](GamePausedWatcher::EventType eventType) {

            if (eventType == GamePausedWatcher::EventType::Paused)
            {
                if (GetCurrentRadioId() > 13)
                    MuteSA_Radio();
            }

            if (eventType == GamePausedWatcher::EventType::Unpaused) {
                radioWheel->GeometryUpdate();
            }
        });

        InitializeRadioStations();
    }

    static int GetCurrentRadioId() {
        return CurrentRadioId;
    }

    protected:

    static inline std::vector<RadioStation*> Custom_Radio_Stations;

    static inline CAERadioTrackManager* manager = &AERadioTrackManager;

    static inline int CurrentRadioId = 1;
    static inline int PreviousRadioId = 1;

    static inline int RetuneId = 1;

    static inline unsigned int getTrackNameTime = CurrentTime();
    static inline unsigned int retuneTime = CurrentTime();

    static inline bool Initialised = false;
    static inline bool isRadioStationChanged = false;
    static inline bool isReenteredVehicle = true;
    static inline bool isStationsLaunched = false;
    static inline bool randomizedOnPlayerDeadOrBusted = false;
    static inline bool customStationAfterReenteringVehicleBeenSet = false;
    static inline bool vehicleChanged = false;
    static inline bool hideSATrackNames = true;

    static inline std::vector<std::string> SA_Radio_Stations = { "Playback FM", "K Rose", "K DST", "Bounce FM", "SF UR", "Radio Los Santos", "Radio X", "CSR 103.9", "K Jah West", "Master Sounds 98.3", "WCTR", "User Tracks", "Radio Off" };

    static inline std::vector<std::pair<std::string, std::string>> SA_Radio_Current_ArtistTracks = { std::make_pair("", ""), std::make_pair("", ""), std::make_pair("", ""), std::make_pair("", ""), std::make_pair("", ""), std::make_pair("", ""), std::make_pair("", ""), std::make_pair("", ""), std::make_pair("", ""), std::make_pair("", ""), std::make_pair("", ""), std::make_pair("", ""), std::make_pair("", ""), std::make_pair("", "") };

    static inline std::string STATE = "none";

    static inline CVehicle* vehicle = NULL;

    static inline CAudioEngine* eng = &AudioEngine;
    static inline int lastTalkTime = CurrentTime();
    static inline int talkFadeOutTime = CurrentTime();
    static inline float volumeDecreaseOnTalkMult = 0.2f;
    static inline unsigned int lastUpdateTime = 0;
    static inline unsigned int lastFrameTime = 0;

    static inline void Disable_SA_RadioName() {}

    static void InitializeRadioStations() {

        fs::path directoryPath = Utils::GetCurrentDirectory() + "\\resound\\radio";

        if (!fs::exists(directoryPath) || !fs::is_directory(directoryPath)) {
            InitializeRadioStationsTail();
            return;
        }

        for (const auto& entry : fs::directory_iterator(directoryPath)) {

            if (fs::is_directory(entry.path())) {

                std::string folderName = entry.path().filename().string();

                RadioStation* station;

                SettingsRadioStation* settings = new SettingsRadioStation(folderName);

                if (settings->radio_type == "V_TALK") {
                    station = new RadioStation_V_Talk(folderName, settings);
                }

                if (settings->radio_type == "CONSISTENTLY_PLAYED") {
                    station = new RadioStation_ConsistentlyPlayed(folderName, settings);
                }
                else {
                    if (settings->radio_type == "IIIVC") {
                        station = new RadioStation_IIIVC(folderName, settings);
                    }
                    else {
                        station = new RadioStation_V(folderName, settings);
                    }
                }

                Custom_Radio_Stations.push_back(station);
            }
        }

        InitializeRadioStationsTail();
    }

    static void InitializeRadioStationsTail() {

        RadioIcons::Initialize(SA_Radio_Stations, Custom_Radio_Stations);

        std::unique_ptr<IRadioWheelItemFactory> factory;

        switch (RadioWheel::WheelType::Combined) {
        case RadioWheel::WheelType::Standard:
            factory = std::make_unique<StandardWheelFactory>();
            break;
        case RadioWheel::WheelType::Custom:
            factory = std::make_unique<CustomWheelFactory>(Custom_Radio_Stations);
            break;
        case RadioWheel::WheelType::Combined:
            factory = std::make_unique<CombinedWheelFactory>(Custom_Radio_Stations);
            break;
        }

        radioWheel->Initialize(std::move(factory));
        radioWheel->SyncWithSystem(CurrentRadioId);

        radioWheel->OnSelectionChanged = RadioWheelSelectionChanged;
        radioWheel->OnSelectionSelected = RadioWheelSelectionSelected;
    }

    static void RadioWheelSelectionChanged(const RadioWheelItem& item) {
        DisableRadio();

        InterfaceSounds::Play(InterfaceSounds::radioInterfaceSoundsPath + "retuneloop.mp3", "retuneloop", true, false);
        InterfaceSounds::Play(InterfaceSounds::radioInterfaceSoundsPath + "radioselect.mp3", "radioselect", false, true);
    };

    static void RadioWheelSelectionSelected(const RadioWheelItem& item) {
        InterfaceSounds::Stop("retuneloop");

        // a mouse wheel retune applies a second late; the station picked in the wheel replaces it
        STATE = "none";

        RetuneRadio(item.stationId);
    };

    static void ManagePlayback() {
        unsigned int currentTime = CurrentTime();

        if (!isStationsLaunched) {
            isStationsLaunched = true;
            LaunchCustomStations();
            lastFrameTime = currentTime;
            return;
        }

        // Calculating deltaTime considering game pause 
        float deltaTimeMs = (float)(currentTime - lastFrameTime);
        lastFrameTime = currentTime;

        bool isPaused = CTimer::m_CodePause || CTimer::m_UserPause;
        if (isPaused) {
            lastFrameTime = currentTime; // After pause
            return;
        }

        // Clamp deltaTime
        if (deltaTimeMs > 100.0f) deltaTimeMs = 100.0f;

        bool talking = !plugin::CallMethodAndReturn<bool, 0x5072C0, CAudioEngine*>(eng, 0);

        if (talking) {
            lastTalkTime = CurrentTime();
        }

        int talkTimeDiff = CurrentTime() - lastTalkTime;
        bool isMissionTalkingNow = (talkTimeDiff < 300);

        // Update custom stations logic and volume
        for (RadioStation* station : Custom_Radio_Stations) {
            station->Update(deltaTimeMs);

            if (station->isTunedNow && !station->muted) {
                station->UpdateVolume(isMissionTalkingNow);
            }
        }

        CPed* playa = FindPlayerPed();

        // Check player condition
        if (!(Command<Commands::IS_PLAYER_PLAYING>(0) && CanRetuneRadioStation(playa, FindPlayerVehicle(-1, false))))
        {
            MuteCustomStations();
        }

        if (Command<Commands::IS_CHAR_DEAD>(playa) || Command<Commands::HAS_CHAR_BEEN_ARRESTED>(playa) || playa->m_fHealth <= 0.0f)
        {
            MuteCustomStations();

            if (!randomizedOnPlayerDeadOrBusted) {
                randomizedOnPlayerDeadOrBusted = true;
                
                RandomizeCustomStations();
            }

            radioWheel->Hide();
        }
        else {
            randomizedOnPlayerDeadOrBusted = false;
        }

        if (CassettePlayer::IsNowActive()) {
            DisableRadio();
            radioWheel->Hide();
        }
    }

    // The top label of a stock station, with the song on the air if it is known already
    static void ShowStockStationLabel(int stationId) {

        const std::pair<std::string, std::string>& onAir = SA_Radio_Current_ArtistTracks[stationId];
        const std::string& station = SA_Radio_Stations[stationId - 1];

        if (CanRetuneRadioStation(FindPlayerPed(), FindPlayerVehicle(-1, false)))
            RadioInfoVisual::ShowHudLabel(station, onAir.first, onAir.second, station, false);
    }

    static inline void Event_SA_RetuneRadio() {

        RefreshOnAirTrack();

        CVehicle* foundVehicle = FindPlayerVehicle(-1, false);
        CPed* playa = FindPlayerPed();

        bool playaIsDriving = Command<Commands::IS_CHAR_IN_ANY_CAR>(playa);

        if (!playaIsDriving)
        {
            customStationAfterReenteringVehicleBeenSet = false;
            isReenteredVehicle = true;
        }

        if (Keys::GetKeyJustDown(rsF8)) {

            if (Settings::isDebuggingMode) {
                CAEAudioHardware* hardw = &AEAudioHardware;
                int trackId = plugin::CallMethodAndReturn<int, 0x4D8F80, CAEAudioHardware*>(hardw);
            }
        }

        int MaxRadioID = SA_Radio_Stations.size() + Custom_Radio_Stations.size();

        bool currentRadioIsCustom = CurrentRadioId > SA_Radio_Stations.size();

        bool showWheelRadioHudKeyDown = Keys::GetKeyDown(rsTAB);

        if (foundVehicle && CanRetuneRadioStation(playa, foundVehicle)) {

            if (showWheelRadioHudKeyDown && !CassettePlayer::IsNowActive()) {
                radioWheel->Show(CurrentRadioId);
                CassettePlayer::Hide();
            }
            else {
                radioWheel->Hide();
            }

            int CurrentRadioIndex = CurrentRadioId;

            if (showWheelRadioHudKeyDown && !currentRadioIsCustom) {
                CurrentRadioIndex = CurrentRadioId - 1;
            }
            else if (showWheelRadioHudKeyDown && currentRadioIsCustom) {
                CurrentRadioIndex = CurrentRadioId - 14;
            }

            bool mouseWheelDown = Keys::GetKeyJustDown(rsMOUSEWHEELDOWNBUTTON + MOUSE_CUSTOM_OFFSET);
            bool mouseWheelUp = Keys::GetKeyJustDown(rsMOUSEWHEELUPBUTTON + MOUSE_CUSTOM_OFFSET);

            //if (showWheelRadioHudKeyDown && mouseWheelDown) {
            //    RadioInfoVisual::wheelType = RadioInfoVisual::WheelType::Custom;
            //}
            //else if (showWheelRadioHudKeyDown && mouseWheelUp) {
            //    RadioInfoVisual::wheelType = RadioInfoVisual::WheelType::Standard;
            //}

            if (!showWheelRadioHudKeyDown && mouseWheelDown)
            {
                CurrentRadioId--;
                if (CurrentRadioId < 1) CurrentRadioId = MaxRadioID;
                isRadioStationChanged = true;
            }
            else if (!showWheelRadioHudKeyDown && mouseWheelUp)
            {
                CurrentRadioId++;
                if (CurrentRadioId > MaxRadioID) CurrentRadioId = 1;
                isRadioStationChanged = true;
            }
            

            if (isRadioStationChanged) {

                if (CassettePlayer::IsNowActive()) {
                    CassettePlayer::Hide();
                    
                }

                isRadioStationChanged = false;

                StartRetuneRadio(CurrentRadioId);
            }
        }
        else {
            radioWheel->Hide();
        }

        if (STATE == "retuneRadio" && (!playaIsDriving || CurrentTime() > retuneTime)) {
            InterfaceSounds::Stop("retuneloop");
            STATE = "none";

            if (CanRetuneRadioStation(playa, foundVehicle)) RetuneRadio(RetuneId);
        }

        if (CassettePlayer::IsNowActive()) return;

        if (foundVehicle && vehicle != foundVehicle) {
            vehicle = foundVehicle;
            vehicleChanged = true;

            StartRetuneRadio(CurrentRadioId);
        }
        else {
            vehicleChanged = false;
        }

        bool SA_radio_active = AERadioTrackManager.IsVehicleRadioActive();

        if (currentRadioIsCustom && AudioEngine.GetCurrentRadioStationID() <= 13 && !customStationAfterReenteringVehicleBeenSet) {
            if (SA_radio_active) {
                customStationAfterReenteringVehicleBeenSet = true;
                StartRetuneRadio(CurrentRadioId);
            }
        }

        // entering a vehicle already shows the name through StartRetuneRadio; twice restarts the fade
        if (!currentRadioIsCustom && isReenteredVehicle && SA_radio_active && CanRetuneRadioStation(playa, foundVehicle)) {
            isReenteredVehicle = false;

            if (!RadioInfoVisual::IsHudLabelShowing(SA_Radio_Stations[CurrentRadioId - 1]))
                ShowStockStationLabel(CurrentRadioId);
        }
    };

    // Track info is shown for the station that is on the air only
    static void ForgetOnAirTrack() {

        if (CurrentRadioId >= 0 && CurrentRadioId < (int)SA_Radio_Current_ArtistTracks.size()) {
            SA_Radio_Current_ArtistTracks[CurrentRadioId] = std::make_pair("", "");
        }

        radioWheel->SetOnAirTrack(-1, "", "");
    }

    // the track is known only once the station starts; a label shown at the retune fills in here
    static void RefreshOnAirTrack() {

        // custom stations, Radio Off and User Tracks have no stock track ids
        if (CurrentRadioId < 1 || CurrentRadioId > 11) return;

        // lookup gated on the engine reporting this very station: at a retune CurrentRadioId
        // switches at once, but the old station keeps streaming for a moment
        const bool stationIsOnAir = AudioEngine.GetCurrentRadioStationID() == CurrentRadioId;

        std::string artist, title;
        if (stationIsOnAir) {
            MusicTracksNames_SA::GetStationSongByTrackId(CurrentRadioId, AEAudioHardware.GetActiveTrackID(), artist, title);
        }

        std::pair<std::string, std::string>& onAir = SA_Radio_Current_ArtistTracks[CurrentRadioId];

        if (onAir.first == artist && onAir.second == title) return;

        onAir = { artist, title };

        radioWheel->SetOnAirTrack(CurrentRadioId, artist, title);

        // refresh the label if it is showing this station right now
        RadioInfoVisual::SetTrackInfo(SA_Radio_Stations[CurrentRadioId - 1], artist, title);
    }

    static void MuteSA_Radio() {
        //AudioEngine.RetuneRadio(13);
        //AERadioTrackManager.StartRadio(13, AERadioTrackManager.m_Settings.m_nBassSet, LOWORD(AERadioTrackManager.m_Settings.m_fBassGain), 0);
        AERadioTrackManager.StopRadio(NULL, true);
    }

    static void DisableRadio() {
        MuteSA_Radio();

        //AERadioTrackManager.StopRadio(NULL, 0);
        MuteCustomStations();
    }

    static void RetuneRadio(int stationId) {

        ForgetOnAirTrack();

        MuteSA_Radio();
        MuteCustomStations();

        if (radioWheel) {
            radioWheel->SyncWithSystem(stationId);
        }

        CurrentRadioId = stationId;

        if (stationId == 13) { 
            return;
        }

        if (stationId <= 12) {
            AERadioTrackManager.StartRadio(stationId,
                AERadioTrackManager.m_ActiveSettings.BassSetting,
                LOWORD(AERadioTrackManager.m_ActiveSettings.BassFactor), 0);
            AudioEngine.RetuneRadio(stationId);
        }
        else {
            int customIndex = stationId - 14;
            if (customIndex >= 0 && customIndex < Custom_Radio_Stations.size()) {

                for (auto* station : Custom_Radio_Stations) {
                    station->TuneOut();
                }
                Custom_Radio_Stations[customIndex]->TuneIn();
            }
        }  
    }

    static void StartRetuneRadio(char id) {

        MuteSA_Radio();
        MuteCustomStations();

        InterfaceSounds::Play(InterfaceSounds::radioInterfaceSoundsPath + "radioselect.mp3", "radioselect", false, true);
        InterfaceSounds::Play(InterfaceSounds::radioInterfaceSoundsPath + "retuneloop.mp3", "retuneloop", true, false);

        CVehicle* vehicle = FindPlayerVehicle(-1, false);
        
        bool canShowInfo = CanRetuneRadioStation(FindPlayerPed(), vehicle);

        if (radioWheel) {
            radioWheel->SyncWithSystem(id);
        }

        if (id > 13) {

            int indexCustom = id - 14;
            std::pair artist_title = Custom_Radio_Stations[indexCustom]->TryGetArtistTitle();

            if(canShowInfo) RadioInfoVisual::ShowHudLabel(Custom_Radio_Stations[indexCustom]->name, artist_title.first, artist_title.second, Custom_Radio_Stations[indexCustom]->name, true);
        }
        else {

            // the station starts a second from now; reading the track here would catch the previous one
            ShowStockStationLabel(id);
        }

        STATE = "retuneRadio";
        retuneTime = CurrentTime() + 1000;
        RetuneId = id;
    }

    static inline void LaunchCustomStations() {
        for (RadioStation* station : Custom_Radio_Stations) {
            station->Launch();
            station->Randomize();
            station->Mute();
        }
    }

    static inline void RandomizeCustomStations() {
        for (RadioStation* station : Custom_Radio_Stations) {
            station->Randomize();
        }
    }

    static inline void MuteCustomStations() {
        for (RadioStation* station : Custom_Radio_Stations) {
            station->Mute();
        }
    }

    static bool CanRetuneRadioStation(CPed* playa, CVehicle* vehicle) {
        if (Command<Commands::IS_CHAR_DEAD>(playa) || 
            Command<Commands::HAS_CHAR_BEEN_ARRESTED>(playa) || 
            !Command<Commands::IS_CHAR_IN_ANY_CAR>(playa) ||
            (playa->m_fHealth <= 0.0 && playa->m_fArmour <= 0.0)
            ) return false;
        return (!(vehicle && vehicle->m_vehicleAudio.m_settings.m_nRadioType != RADIO_CIVILIAN));
    }
};