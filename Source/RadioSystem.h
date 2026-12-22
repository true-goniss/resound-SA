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
#include "Utils/KeyGesture.h"

#include "Settings/Settings.h"
#include "Settings/ResoundConfig.h"
#include "Visual/HintVisual.h"
#include "Sound/Radio/Utils/MusicTracksNames_SA.h"
#include "Sound/Radio/Utils/MusicTrackLengths_SA.h"
#include "Utils/pragmascope/pragmascope_client.h"

#include "CGeneral.h"

#include <deque>

#include "Components/RadioWheel/RadioWheel.h"

// the broadcast's clock: real time, standing still in a pause with the stream. Not the
// game clock: the wheel slows that to a tenth while the broadcast plays on at full speed
static inline unsigned int BroadcastClockMs = 0;
static inline unsigned int BroadcastLastTickMs = 0;   // the real time of the last tick
static inline bool BroadcastTicking = false;

namespace fs = std::filesystem;

using namespace plugin;

static class RadioSystem
{
    static inline RadioWheel* radioWheel = new RadioWheel();;
    static inline PragmaScope* sysScope = new PragmaScope("RadioSystem", "MainLoop");

    static inline SoundPlayer* testPlayer = nullptr;

    // the wheel's open/close gesture ([WHEEL] mode) and the latch auto-close stamp
    static inline KeyGesture wheelGesture;
    static inline unsigned int wheelAutoCloseAtMs = 0;

    // GTA V semantics: X turns the radio off; pressing it again does nothing
    // the flag outlives vehicle entries; a scroll or a wheel pick brings the radio back
    static inline bool radioOffByUser = false;

    // Radio off hint rides first vehicle entry: wheel closed confirms hint; wheel open X triggers color switch.
    static inline bool radioOffHintShown = false;

    public:

    static inline void Initialize() {

        if (Initialised) return;

        Initialised = true;

        AudioResourceManager::Init();

        wheelGesture.Configure(ResoundConfig::wheel.mode, ResoundConfig::general.intervalDoublePress, ResoundConfig::general.intervalLongPress);

        InitializeCriticalSection(&ScheduleLock);
        scheduleLockReady = true;

        testPlayer = new SoundPlayer("resound\\radio\\Non Stop Pop\\", false);

        patch::RedirectJump(0x4EB660, RadioSystem::Event_SA_RetuneRadio); // CAERadioTrackManager::CheckForStationRetune()
        patch::RedirectJump(0x507030, RadioSystem::Disable_SA_RadioName); // CAudioEngine::DisplayRadioStationName

        // the stock stations run on the plugin's timelines. Reroute two engine calls:
        // TrackRadioStation (StartRadio's one question where to pick a station up) and
        // the queue building every track goes through. Stations not ours (the police band,
        // user tracks) keep the originals; a station never stopped this session gets
        // StartRadio's fresh build, whose random start position comes from the timeline
        patch::RedirectCall(0x4EB4E2, HookedTrackRadioStation);        // CAERadioTrackManager::StartRadio -> TrackRadioStation
        patch::RedirectJump(0x4EA670, HookedQueueUpTracksForStation);   // CAERadioTrackManager::QueueUpTracksForStation
        patch::RedirectCall(0x4EB502, HookedFreshQueuePosition);        // its fresh start position draw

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
        radioWheel->StockStationPreview = GetStationLabelTrack;
    }

    static void RadioWheelSelectionChanged(const RadioWheelItem& item) {

        // a stock broadcast on the air keeps playing under the browse: stop-and-resume eats
        // a piece of the song on latency, for nothing when the wheel closes on the same station
        bool stockBroadcastOnAir = CurrentRadioId >= 1 && CurrentRadioId <= 12
            && AERadioTrackManager.m_nRadioStatus >= 0 && AERadioTrackManager.m_nRadioStatus <= 2;

        if (!stockBroadcastOnAir) DisableRadio();

        // hand is on the wheel: a latch-opened wheel keeps its close timer pushed back
        if (wheelGesture.GetMode() != KeyGesture::Mode::Hold && radioWheel->IsShowing())
            wheelAutoCloseAtMs = CurrentTime() + 1000;

        InterfaceSounds::Play(InterfaceSounds::radioInterfaceSoundsPath + "retuneloop.mp3", "retuneloop", true, false);
        InterfaceSounds::Play(InterfaceSounds::radioInterfaceSoundsPath + "radioselect.mp3", "radioselect", false, true);
    };

    static void RadioWheelSelectionSelected(const RadioWheelItem& item) {
        InterfaceSounds::Stop("retuneloop");

        // picking the station already on the air switches nothing: stop-and-resume would only gap it
        if (item.stationId >= 1 && item.stationId <= 12 && item.stationId == CurrentRadioId
            && AERadioTrackManager.m_nRadioStatus >= 0 && AERadioTrackManager.m_nRadioStatus <= 2
            && AERadioTrackManager.m_ActiveSettings.StationID == item.stationId) {
            STATE = "none";
            return;
        }

        // a wheel switch applies after a delay, under the tuning sound, like GTA V's wheel;
        // also replaces a pending mouse-wheel retune
        StartRetuneRadio(item.stationId, 400);
    };

    static void ManagePlayback() {
        unsigned int currentTime = CurrentTime();

        if (!isStationsLaunched) {
            isStationsLaunched = true;
            LaunchCustomStations();
            SeedSchedules();
            lastFrameTime = currentTime;
            return;
        }

        // Calculating deltaTime considering game pause 
        float deltaTimeMs = (float)(currentTime - lastFrameTime);
        lastFrameTime = currentTime;

        bool isPaused = CTimer::m_CodePause || CTimer::m_UserPause;
        TickBroadcastClock(currentTime, isPaused);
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

    // the top label of a stock station, from what is already known about the broadcast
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
            vehicleChanged = false; // leaving the car ends the entry retune watch
        }

        if (Keys::GetKeyJustDown(rsF8)) {

            if (Settings::isDebuggingMode) {
                CAEAudioHardware* hardw = &AEAudioHardware;
                int trackId = plugin::CallMethodAndReturn<int, 0x4D8F80, CAEAudioHardware*>(hardw);
            }
        }

        // Engine may fire seat-down radio start after mute; flag up mutes active vehicle radio again.
        // Hold silence until user scrolls or picks station.
        if (radioOffByUser && AERadioTrackManager.IsVehicleRadioActive())
            MuteSA_Radio();

        int MaxRadioID = SA_Radio_Stations.size() + Custom_Radio_Stations.size();

        bool currentRadioIsCustom = CurrentRadioId > SA_Radio_Stations.size();

        // the latch sees releases even outside a vehicle
        wheelGesture.Update(ResoundConfig::wheel.openWheel.Held(), CurrentTime());
        const bool wheelShouldShow = wheelGesture.ShouldShow();

        // latch wheel closes ~1 s after a confirmed pick (GTA V closes on release)
        if (wheelAutoCloseAtMs) {
            if (!radioWheel->IsShowing()) {
                wheelAutoCloseAtMs = 0;
            }
            else if (CurrentTime() >= wheelAutoCloseAtMs) {
                wheelGesture.Reset();
                wheelAutoCloseAtMs = 0;
            }
        }

        if (foundVehicle && CanRetuneRadioStation(playa, foundVehicle)) {

            if (wheelShouldShow && !CassettePlayer::IsNowActive()) {
                radioWheel->Show(CurrentRadioId);
                CassettePlayer::Hide();

                if (wheelGesture.JustOpened()) ShowWheelHint();
            }
            else {
                radioWheel->Hide();

                // cassette holds the wheel shut: reset the request or it pops open later
                if (wheelShouldShow && wheelGesture.GetMode() != KeyGesture::Mode::Hold)
                    wheelGesture.Reset();
            }

            int CurrentRadioIndex = CurrentRadioId;

            if (wheelShouldShow && !currentRadioIsCustom) {
                CurrentRadioIndex = CurrentRadioId - 1;
            }
            else if (wheelShouldShow && currentRadioIsCustom) {
                CurrentRadioIndex = CurrentRadioId - 14;
            }

            bool mouseWheelDown = ResoundConfig::wheel.scrollDown.Fired();
            bool mouseWheelUp = ResoundConfig::wheel.scrollUp.Fired();

            if (!wheelShouldShow && mouseWheelDown)
            {
                CurrentRadioId--;
                if (CurrentRadioId < 1) CurrentRadioId = MaxRadioID;
                isRadioStationChanged = true;
            }
            else if (!wheelShouldShow && mouseWheelUp)
            {
                CurrentRadioId++;
                if (CurrentRadioId > MaxRadioID) CurrentRadioId = 1;
                isRadioStationChanged = true;
            }

            // next color preset: plain press handles ring color cycle; radio off fires only with wheel closed
            if (radioWheel->IsShowing() && ResoundConfig::wheel.switchColor.Fired()) {
                radioWheel->ShowPresetLabel(ResoundConfig::CycleColor());
            }

            if (!radioWheel->IsShowing() && ResoundConfig::radio.toggleRadioOff.Fired())
                ToggleRadioOff();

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

        bool SA_radio_active = AERadioTrackManager.IsVehicleRadioActive();

        // a retune applies a second late, under the tuning sound. Entering a car is not a
        // wheel retune: the game starts the car's own radio the moment the player sits down,
        // take over right there instead of letting the previous driver's station play the
        // delay out (the jacking bug)
        bool enteredVehicleRadio = vehicleChanged && SA_radio_active;

        if (STATE == "retuneRadio" && (!playaIsDriving || CurrentTime() > retuneTime || enteredVehicleRadio)) {
            InterfaceSounds::Stop("retuneloop");
            STATE = "none";
            vehicleChanged = false;

            // on entry the game may have started this very station itself: a restart would
            // only gap it. Trust the entry takeover only: after a scroll the radio was muted
            // by us, and the engine names the muted station for a while yet - trusting that
            // kept a station scrolled back to silent forever
            bool stationAlreadyOnAir = enteredVehicleRadio && RetuneId >= 1 && RetuneId <= 12
                && AudioEngine.GetCurrentRadioStationID() == RetuneId;

            if (CanRetuneRadioStation(playa, foundVehicle) && !stationAlreadyOnAir) RetuneRadio(RetuneId);

            // the pick is done: a latch-opened wheel starts counting down to its own close
            if (radioWheel->IsShowing() && wheelGesture.GetMode() != KeyGesture::Mode::Hold)
                wheelAutoCloseAtMs = CurrentTime() + 1000;
        }

        if (CassettePlayer::IsNowActive()) return;

        if (foundVehicle && vehicle != foundVehicle) {
            vehicle = foundVehicle;
            vehicleChanged = true;

            // the game starts the entry radio from the car's own settings: write the chosen
            // station there before the player sits down; while radio is off the flag goes up
            // with the entry, so the engine's seat-down start lands on the suppressor
            radioOffByUser = (CurrentRadioId == 13);
            SyncVehicleRadioStation(foundVehicle, CurrentRadioId);

            if (!radioOffHintShown) {
                radioOffHintShown = true;
                if (ResoundConfig::general.textHints)
                    HintVisual::Show(ResoundConfig::radio.toggleRadioOff.Name() + " toggles the radio off");
            }

            StartRetuneRadio(CurrentRadioId);
        }

        // the game started its radio over the custom one (a re-entered car, the pause menu,
        // a script): take it back. Skip when the entry takeover just did that: another TuneIn
        // would restart the custom station's song
        if (currentRadioIsCustom && AudioEngine.GetCurrentRadioStationID() <= 13
            && !customStationAfterReenteringVehicleBeenSet && !enteredVehicleRadio) {
            if (SA_radio_active) {
                customStationAfterReenteringVehicleBeenSet = true;
                StartRetuneRadio(CurrentRadioId);
            }
        }

        // the name is already shown by StartRetuneRadio on entry; a second showing restarts the fade
        if (!currentRadioIsCustom && isReenteredVehicle && SA_radio_active && CanRetuneRadioStation(playa, foundVehicle)) {
            isReenteredVehicle = false;

            if (!RadioInfoVisual::IsHudLabelShowing(SA_Radio_Stations[CurrentRadioId - 1]))
                ShowStockStationLabel(CurrentRadioId);
        }

        // the engine changes its station outside the mod too: a wheel scroll on foot pre-selects
        // one, and a re-enter into the same car fires no vehicle-changed event. When a stock
        // station audibly plays while the mod's pointer sits on another stock station, the mod
        // follows the engine: the wheel and the labels must name what actually plays
        const int engineStation = AudioEngine.GetCurrentRadioStationID();
        if (!currentRadioIsCustom && !enteredVehicleRadio && STATE != "retuneRadio"
            && !radioWheel->IsShowing() && !CassettePlayer::IsNowActive()
            && SA_radio_active && AERadioTrackManager.m_nRadioStatus == RADIO_STATUS_PLAYING
            && engineStation >= 1 && engineStation <= 13 && engineStation != CurrentRadioId
            && CanRetuneRadioStation(playa, foundVehicle)) {
            const int was = CurrentRadioId;
            CurrentRadioId = engineStation;
            radioWheel->SyncWithSystem(CurrentRadioId);
            if (foundVehicle) SyncVehicleRadioStation(foundVehicle, CurrentRadioId);
            if (!RadioInfoVisual::IsHudLabelShowing(SA_Radio_Stations[CurrentRadioId - 1]))
                ShowStockStationLabel(CurrentRadioId);
        }
    };

    // track info is shown for the station on the air only
    static void ForgetOnAirTrack() {

        if (CurrentRadioId >= 0 && CurrentRadioId < (int)SA_Radio_Current_ArtistTracks.size()) {
            SA_Radio_Current_ArtistTracks[CurrentRadioId] = std::make_pair("", "");
        }

        radioWheel->SetOnAirTrack(-1, "", "");

        otherSong = -1;
    }

    // the track is known only once the station really plays; a name shown at a retune lands here too
    static void RefreshOnAirTrack() {

        // custom stations, Radio Off and User Tracks have no stock track ids
        if (CurrentRadioId < 1 || CurrentRadioId > 11) return;

        // the timeline follows whatever the engine really plays, however the tune happened
        // (wheel, script, pause menu, a debug tool: all change the engine's station directly),
        // and only on its believable word: while a station starts, the timeline runs on its
        // own clock. This sync is the per-frame drift correction, it stays per-frame
        const int onAirStation = AudioEngine.GetCurrentRadioStationID();
        if (onAirStation >= 1 && onAirStation <= 11 && AERadioTrackManager.m_nRadioStatus == RADIO_STATUS_PLAYING) {
            SyncScheduleWithEngine(onAirStation, AERadioTrackManager.m_ActiveSettings.PlayingTrackID,
                                   AERadioTrackManager.m_ActiveSettings.PlayTime);
        }

        // the name resolution below walks the station's song list and copies strings -
        // runs at 2 Hz instead of every frame. Nothing visible waits on it: a song change
        // only reaches the label after LABEL_CATCH_UP_MS (2 s) anyway
        static unsigned int lastNameRefreshMs = 0;
        unsigned int now = CurrentTime();
        if (now - lastNameRefreshMs < 500) return;
        lastNameRefreshMs = now;

        // read only when the engine reports this very station: at a retune CurrentRadioId
        // switches at once, the old station keeps streaming for a moment
        const bool stationIsOnAir = AudioEngine.GetCurrentRadioStationID() == CurrentRadioId;

        std::string artist, title;
        if (stationIsOnAir && AERadioTrackManager.m_nRadioStatus == RADIO_STATUS_PLAYING) {
            // named from the timeline (what the wheel's label shows too), or from the engine
            // when it holds another song: see GetOnAirTrack. A break between songs names nothing
            GetOnAirTrack(CurrentRadioId, artist, title);
        }
        else {
            otherSong = -1;     // nothing on the air: the next other song counts from its first frame
        }

        std::pair<std::string, std::string>& onAir = SA_Radio_Current_ArtistTracks[CurrentRadioId];

        if (onAir.first == artist && onAir.second == title) return;

        // a song named under a showing top label starts it again: the new name is there to be
        // read, not to replace the old one half a second before its fade
        const std::string& station = SA_Radio_Stations[CurrentRadioId - 1];
        const bool renamed = !title.empty() && !onAir.second.empty() && RadioInfoVisual::IsHudLabelShowing(station);

        onAir = { artist, title };
        radioWheel->SetOnAirTrack(CurrentRadioId, artist, title);

        if (renamed) ShowStockStationLabel(CurrentRadioId);
        else RadioInfoVisual::SetTrackInfo(station, artist, title);
    }

    // the game starts the radio on seat-down from the car's own settings (TurnOnRadioForVehicle
    // reads m_nRadioID): writing the chosen station there makes the game start it itself, without
    // half a second of the previous driver's station over it. Custom stations have no engine id:
    // the car keeps its own, the plugin takes the radio over the moment the game starts it.
    // Cars without a civilian radio are left alone
    static void SyncVehicleRadioStation(CVehicle* veh, int stationId) {
        if (stationId < 1 || stationId > 13) return;
        if (veh->m_vehicleAudio.m_settings.m_nRadioType != RADIO_CIVILIAN) return;
        veh->m_vehicleAudio.m_settings.m_nRadioID = (eRadioID)stationId;
    }

    // the song the station's timeline is on (its index in the station's list); -1 while a
    // break (ident, advert, DJ banter) is on or without a timeline
    static int GetStationSong(int stationId) {
        if (stationId < 1 || stationId > 11) return -1; // stock music stations only
        if (!schedulesReady) return -1;

        ScheduleGuard guard;

        StationSchedule& s = Schedules[stationId];
        if (s.stream.empty()) return -1;

        AdvanceSchedule(s, stationId);

        // intro and outro carry the same song they play over
        const ScheduleSegment& now = s.stream[s.index];
        return now.type >= 3 && now.type <= 5 ? now.songIndex : -1;
    }

    // a song's name by its index in the station's list; false outside the list
    static bool NameStationSong(int stationId, int songIndex, std::string& artist, std::string& title) {
        if (songIndex < 0 || songIndex >= 31 || songIndex >= RadioSongCounts[stationId]) return false;
        return MusicTracksNames_SA::GetStationSongByTrackId(stationId, RadioSongIds[stationId * 31 + songIndex],
                                                            artist, title);
    }

    // what a station plays right now, without tuning: the timeline at this moment. A tune
    // reads the same timeline the same way, so the label is where the tune lands, not a prediction
    static bool GetStationPreviewTrack(int stationId, std::string& artist, std::string& title) {
        return NameStationSong(stationId, GetStationSong(stationId), artist, title);
    }

    // the song from the engine's queue: the slot it reports as playing; -1 in a break and
    // for a track outside the queue
    static int GetEngineSong() {
        const tRadioSettings& queue = AERadioTrackManager.m_ActiveSettings;
        for (int c = 0; c < 5; c++) {
            if (queue.TrackIDs[c] != queue.PlayingTrackID) continue;
            return queue.TrackTypes[c] >= 3 && queue.TrackTypes[c] <= 5 ? queue.MusicTrackIndices[c] : -1;
        }
        return -1;
    }

    // how long another song must hold on the engine before the label follows it
    static constexpr unsigned int LABEL_CATCH_UP_MS = 2000;

    static inline int otherSong = -1;                  // the song on the engine while the label stands on another
    static inline unsigned int otherSongSinceMs = 0;   // since when, on the real clock

    // what a station on the air plays, for both labels: the timeline's song. The engine held
    // another one for >= 2 s = the timeline fell behind the audio, the audio wins. Not while
    // the decoder is only reading ahead though (EngineReadsAhead). And only a song wins: a
    // break names nothing
    static bool GetOnAirTrack(int stationId, std::string& artist, std::string& title) {
        int song = GetStationSong(stationId);

        const int engineSong = GetEngineSong();
        if (engineSong >= 0 && engineSong != song && !EngineReadsAhead(stationId)) {
            const unsigned int now = CurrentTime();
            if (otherSong != engineSong) {
                otherSong = engineSong;
                otherSongSinceMs = now;
            }
            if (now - otherSongSinceMs >= LABEL_CATCH_UP_MS) song = engineSong;
        }
        else {
            otherSong = -1;
        }

        return NameStationSong(stationId, song, artist, title);
    }

    // the wheel's label: the station on the air is named as the HUD names it, the rest by their timelines
    static bool GetStationLabelTrack(int stationId, std::string& artist, std::string& title) {
        const bool onAir = stationId >= 1 && stationId <= 11 && AudioEngine.GetCurrentRadioStationID() == stationId
                           && AERadioTrackManager.m_nRadioStatus == RADIO_STATUS_PLAYING;
        return onAir ? GetOnAirTrack(stationId, artist, title) : GetStationPreviewTrack(stationId, artist, title);
    }

    static void MuteSA_Radio() {
        //AudioEngine.RetuneRadio(13);
        //AERadioTrackManager.StartRadio(13, AERadioTrackManager.m_Settings.m_nBassSet, LOWORD(AERadioTrackManager.m_Settings.m_fBassGain), 0);

        // the engine's own StopRadio. It writes its tracking record as always, but for the
        // stock stations nobody reads it back: the resume is the timeline's answer
        AERadioTrackManager.StopRadio(NULL, true);
    }

    // ==== The broadcast ====
    // One timeline per stock music station: a stream of segments generated ahead from the
    // engine's own tables, and a position in it on the broadcast's clock. One source of truth:
    //   - a tune: StartRadio asks one question, "pick the station up where it would be now"
    //     (TrackRadioStation, call site 0x4EB4E2); for the stock stations the plugin answers:
    //     the queue is the stream from the segment on now, the start position its offset
    //   - the wheel's and the HUD's labels read the same position, without tuning
    //   - a queue refill (QueueUpTracksForStation, the engine's one door for any track)
    //     appends the stream's next segments; the police band and the user tracks keep the
    //     original, still callable at its entry cave 0x4020D0
    //   - while a station plays, the audio corrects its timeline, only where the engine's
    //     reported position is believable (SyncScheduleWithEngine)
    //
    // The clock is real time because the audio is: a station plays at the sound card's rate,
    // whatever the game clock does. The wheel slows the game clock to a tenth (measured live:
    // 4 s of browsing ran the song 3.8 s and the game clock 0.3 s). In a pause both stand
    // still, the clock with the stream; if the engine is told to keep the radio through a
    // pause, it runs on. Ticked once a frame, nothing else moves it.
    //
    // The engine's tracking record of a stop is neither read nor written any more: it keeps
    // at most three queue entries and approximates everything past them, and the three clocks
    // - record, stream, audio - disagreed at every edge (a song back from its start after a
    // short leave, a label naming what was not on)

    // the engine's own constants, as the queue code below writes them
    static constexpr int TRACK_TYPE_NONE = 6;        // RADIO_TRACK_TYPE_NONE: an empty queue slot
    static constexpr int RADIO_STATUS_PLAYING = 2;   // RADIO_PLAYING: the station's stream is on

    // what the engine reports as the position is believed only on these terms
    static constexpr unsigned int SYNC_SETTLE_MS = 4500;       // not at all this long after the stream started
    static constexpr long long SYNC_TRUST_MS = 1200;           // only this far from the timeline's own clock
    static constexpr unsigned int SYNC_STALLED_HOLD_MS = 1500; // this long a stall behind, and the stream stood still
    static constexpr unsigned int SYNC_DOUBT_MS = 30000;       // off the timeline this long while playing, and it wins

    // half of the engine's streaming buffer: its 0x60000 bytes at the streams' sample rate
    static constexpr long long STREAM_BUFFER_SLOT_MS = 3072;

    struct ScheduleSegment {
        int id;         // track id in the game's audio bank
        int type;       // 0 ident, 1 advert, 2 DJ banter, 3 intro, 4 song, 5 outro
        int songIndex;  // the station's song list index (song entries and their overlays)
        int lengthMs;   // true duration, from the game's own stream headers
    };

    struct StationSchedule {
        std::deque<ScheduleSegment> stream;   // the broadcast, generated ahead
        size_t index = 0;                     // the segment the timeline is in
        int offsetMs = 0;                     // how far into it, at stampMs
        unsigned int stampMs = 0;             // the broadcast clock at (index, offsetMs)
        unsigned int doubtSinceMs = 0;        // the engine's position is off the timeline since; 0: it is not
        unsigned int stalledSinceMs = 0;      // a stall behind, since; 0: it is not
        int songsSinceTalk = 0;               // the rotation grammar's break counter
        std::deque<int> recentBanter;         // the engine's repeat avoidance: banter
                                               // fails to an advert once these cover it
        std::vector<int> songRing;            // shuffled play order of the song list
        size_t ringPos = 0;
        int lastSongs[2] = { -1, -1 };        // the ring seam: the songs that closed the
                                               // previous cycle, kept off the next opening
    };

    static inline StationSchedule Schedules[14];   // game radio ids 1..11
    static inline bool schedulesReady = false;

    // the engine's own queue callers are main-thread only, but debug/injection tools (keryx)
    // call the engine from their own threads: every entry into the schedules takes this lock
    static inline CRITICAL_SECTION ScheduleLock = {};
    static inline bool scheduleLockReady = false;

    struct ScheduleGuard {
        ScheduleGuard()  { if (scheduleLockReady) EnterCriticalSection(&ScheduleLock); }
        ~ScheduleGuard() { if (scheduleLockReady) LeaveCriticalSection(&ScheduleLock); }
    };

    // the engine's radio tables at their fixed homes in this exe, read once at the first
    // gameplay frame, before any radio has played. The intro/outro variant ranges
    // (0x8C9610/0x8CA1B0) double as the audio pipeline's scratch once a station streams:
    // the game keeps rewriting them while radio is on, any later read draws shifting garbage.
    // The copies are immune
    static inline int RadioSongCounts[12];               // [12]
    static inline int RadioSongIds[12 * 31];             // [12][31]
    static inline int RadioIntros[12 * 31 * 2];          // [12][31][2]
    static inline int RadioOutros[12 * 31 * 2];          // [12][31][2]
    static inline int RadioIdents[12 * 2];               // [12][2]
    static inline int RadioAdverts[2];                   // [2]
    static inline int RadioRestrictedAdverts[12 * 23];   // [12][23]

    // copy the tables from the exe's static image; called once, radio never played
    static void SnapshotRadioTables() {
        const int* src;
        src = (const int*)0x8C9010; for (int& v : RadioSongCounts) v = *src++;
        src = (const int*)0x8C9040; for (int& v : RadioSongIds) v = *src++;
        src = (const int*)0x8C9610; for (int& v : RadioIntros) v = *src++;
        src = (const int*)0x8CA1B0; for (int& v : RadioOutros) v = *src++;
        src = (const int*)0x8C8FB0; for (int& v : RadioIdents) v = *src++;
        src = (const int*)0x8C8B88; for (int& v : RadioAdverts) v = *src++;
        src = (const int*)0x8CADD0; for (int& v : RadioRestrictedAdverts) v = *src++;
    }

    // DJ banter categories per station, {first,last} of each: before-comment, to-news,
    // general news (the engine's gRadioDJBanterBC/TN/GN tables, transcribed; -1 = none)
    static constexpr int BanterRanges[12][3][2] = {
        { {-1,-1}, {-1,-1}, {0,38} },          // emergency
        { {185,185}, {210,211}, {188,205} },   // Playback FM
        { {315,315}, {347,348}, {318,339} },   // K Rose
        { {470,470}, {493,495}, {473,484} },   // K DST
        { {767,767}, {810,811}, {770,802} },   // Bounce FM
        { {946,946}, {978,980}, {949,971} },   // SF UR
        { {1061,1061}, {1090,1091}, {1064,1081} }, // Radio Los Santos
        { {1213,1213}, {1239,1240}, {1216,1230} }, // Radio X
        { {1360,1360}, {1383,1384}, {1363,1376} }, // CSR 103.9
        { {1490,1490}, {1523,1524}, {1493,1514} }, // K Jah West
        { {1651,1651}, {1690,1691}, {1654,1680} }, // Master Sounds 98.3
        { {-1,-1}, {-1,-1}, {-1,-1} },         // WCTR: news comes inside its programs
    };

    static int SegmentLengthMs(int trackId) {
        int ms = MusicTrackLengths_SA::GetTrackLengthMs(trackId);
        return ms > 0 ? ms : -1;
    }

    // a variant id inside a {first,last} range, preferring ones with a known duration
    static int PickVariantInRange(int first, int last) {
        if (first < 0 || first > last || first >= 1922) return -1;
        for (int tries = 0; tries < 8; tries++) {
            int id = CGeneral::GetRandomNumberInRange(first, last);
            if (SegmentLengthMs(id) > 0) return id;
        }
        for (int id = first; id <= last; id++) {
            if (SegmentLengthMs(id) > 0) return id;
        }
        return -1;
    }

    static void AppendScheduleSegment(StationSchedule& s, int id, int type, int songIndex) {
        int length = SegmentLengthMs(id);
        if (length <= 0) return;
        s.stream.push_back({ id, type, songIndex, length });
    }

    static void ReshuffleSongRing(StationSchedule& s) {
        int count = (int)s.songRing.size();
        for (int i = count - 1; i > 0; i--) {
            int j = CGeneral::GetRandomNumberInRange(0, i);
            std::swap(s.songRing[i], s.songRing[j]);
        }
    }

    // the engine's own cadence, from its rotation grammar (the refill at 0x4EAB40): every
    // song comes in with its DJ intro (a quarter of the blocks open with an ident first),
    // leaves over its outro, and after two songs a break plays: half of the breaks open with
    // an ident, then DJ banter, an advert when no banter is left
    static void AppendScheduleSongBlock(StationSchedule& s, int station) {
        if (s.songRing.empty()) return;

        if (CGeneral::GetRandomNumberInRange(0, 99) < 25) {
            const int* ident = &RadioIdents[station * 2];
            if (ident[0] >= 0 && ident[0] < 1922) {
                int id = PickVariantInRange(ident[0], ident[1]);
                if (id != -1) AppendScheduleSegment(s, id, 0, -1);
            }
        }

        if (s.ringPos >= s.songRing.size()) {
            // the seam: a plain reshuffle can open the new cycle with the song that closed the
            // old one; the engine's 20-track history never allows that, keep the closing pair
            // off the new opening
            int guard = 0;
            do {
                ReshuffleSongRing(s);
            } while (guard++ < 8 && s.songRing.size() > 1
                     && (s.songRing[0] == s.lastSongs[0] || s.songRing[0] == s.lastSongs[1]
                         || (s.songRing.size() > 2 && s.songRing[1] == s.lastSongs[0])));
            if (s.songRing.size() > 1) {
                if (s.songRing[0] == s.lastSongs[0] || s.songRing[0] == s.lastSongs[1]) {
                    for (size_t k = 2; k < s.songRing.size(); k++) {
                        if (s.songRing[k] != s.lastSongs[0] && s.songRing[k] != s.lastSongs[1]) {
                            std::swap(s.songRing[0], s.songRing[k]);
                            break;
                        }
                    }
                }
                if (s.songRing.size() > 2 && s.songRing[1] == s.lastSongs[0]) {
                    for (size_t k = 2; k < s.songRing.size(); k++) {
                        if (s.songRing[k] != s.lastSongs[0] && s.songRing[k] != s.lastSongs[1]) {
                            std::swap(s.songRing[1], s.songRing[k]);
                            break;
                        }
                    }
                }
            }
            s.ringPos = 0;
        }
        int songIndex = s.songRing[s.ringPos++];
        int songId = RadioSongIds[station * 31 + songIndex];
        if (songId < 0 || songId >= 1922 || SegmentLengthMs(songId) <= 0) return;

        const int* intro = &RadioIntros[(station * 31 + songIndex) * 2];
        const int* outro = &RadioOutros[(station * 31 + songIndex) * 2];

        if (intro[0] >= 0) {
            int id = PickVariantInRange(intro[0], intro[1]);
            if (id != -1) AppendScheduleSegment(s, id, 3, songIndex);
        }
        AppendScheduleSegment(s, songId, 4, songIndex);
        s.lastSongs[1] = s.lastSongs[0];
        s.lastSongs[0] = songIndex;
        if (outro[0] >= 0) {
            int id = PickVariantInRange(outro[0], outro[1]);
            if (id != -1) AppendScheduleSegment(s, id, 5, songIndex);
        }
    }

    static void AppendScheduleBreak(StationSchedule& s, int station) {
        if (CGeneral::GetRandomNumberInRange(0, 99) < 50) {
            const int* ident = &RadioIdents[station * 2];
            if (ident[0] >= 0 && ident[0] < 1922) {
                int id = PickVariantInRange(ident[0], ident[1]);
                if (id != -1) AppendScheduleSegment(s, id, 0, -1);
            }
        }

        // DJ banter first, avoiding recent lines like the engine's chooser does; an advert
        // only when no banter is left. The engine's own fallback, which is why adverts
        // become the norm over a session
        const int (*ranges)[2] = BanterRanges[station];
        int category = CGeneral::GetRandomNumberInRange(0, 2);
        for (int c = 0; c < 3; c++) {
            const int* range = ranges[(category + c) % 3];
            if (range[0] < 0) continue;
            for (int tries = 0; tries < 8; tries++) {
                int id = CGeneral::GetRandomNumberInRange(range[0], range[1]);
                bool recent = false;
                for (int id2 : s.recentBanter)
                    if (id2 == id) { recent = true; break; }
                if (recent || SegmentLengthMs(id) <= 0) continue;

                s.recentBanter.push_back(id);
                if (s.recentBanter.size() > 8) s.recentBanter.pop_front();
                AppendScheduleSegment(s, id, 2, -1);
                return;
            }
        }

        // an advert this station does not restrict
        const int* restricted = &RadioRestrictedAdverts[station * 23];
        for (int tries = 0; tries < 8; tries++) {
            int id = CGeneral::GetRandomNumberInRange(RadioAdverts[0], RadioAdverts[1]);
            bool banned = false;
            for (int r = 0; r < 23 && restricted[r] != -1; r++)
                if (restricted[r] == id) { banned = true; break; }
            if (!banned && SegmentLengthMs(id) > 0) {
                AppendScheduleSegment(s, id, 1, -1);
                return;
            }
        }
    }

    // false when the generator has nothing more to give (a station whose audio has no known
    // durations): the broadcast holds at the end of what there is
    static bool ExtendSchedule(StationSchedule& s, int station, size_t upToIndex) {
        int guard = 0;
        while (s.stream.size() < upToIndex && guard++ < 64) {
            if (s.songsSinceTalk >= 2) {
                AppendScheduleBreak(s, station);
                s.songsSinceTalk = 0;
            }
            else {
                AppendScheduleSongBlock(s, station);
                s.songsSinceTalk++;
            }
        }
        return s.stream.size() >= upToIndex;
    }

    static void SeedSchedules() {
        SnapshotRadioTables();   // once, while the tables are still the static image
        for (int station = 1; station <= 11; station++) {
            int count = RadioSongCounts[station];
            if (count <= 0 || count > 31) continue;

            StationSchedule& s = Schedules[station];
            s.songRing.resize(count);
            for (int i = 0; i < count; i++) s.songRing[i] = i;
            ReshuffleSongRing(s);
            s.ringPos = 0;
            s.songsSinceTalk = CGeneral::GetRandomNumberInRange(0, 1);

            ExtendSchedule(s, station, 24);
            if (s.stream.empty()) continue;   // nothing to broadcast on: the engine's own choice stands

            // open the broadcast at a random point inside a random song: every station is
            // mid-broadcast from the first minute, and at different points of it
            size_t songAt = 0;
            for (size_t i = 0; i + 8 < s.stream.size(); i++) {
                if (s.stream[i].type == 4 && CGeneral::GetRandomNumberInRange(0, 3) == 0) {
                    songAt = i;
                    break;
                }
            }
            s.index = songAt;
            s.offsetMs = CGeneral::GetRandomNumberInRange(0, s.stream[songAt].lengthMs - 1);
            s.stampMs = BroadcastClockMs;
        }
        schedulesReady = true;
    }

    // one frame of the broadcast clock: the real time since the last frame; in a pause it
    // stands still with the stream
    static void TickBroadcastClock(unsigned int realNowMs, bool gamePaused) {
        if (!BroadcastTicking) {
            BroadcastTicking = true;   // the first frame only starts the clock
            BroadcastClockMs = 0;
            BroadcastLastTickMs = realNowMs;
            return;
        }

        const bool radioThroughPause = AERadioTrackManager.m_bPlayRadioDuringPause != 0;
        if (gamePaused && !radioThroughPause) {
            BroadcastLastTickMs = realNowMs;
            return;
        }

        BroadcastClockMs += realNowMs - BroadcastLastTickMs;
        BroadcastLastTickMs = realNowMs;
    }

    // bring the timeline to now: the clock has run on since stampMs, the position with it.
    // Nothing else moves the timeline forward: a station left for an hour is an hour ahead,
    // one on the air is re-anchored to its audio every frame (SyncScheduleWithEngine)
    static void AdvanceSchedule(StationSchedule& s, int station) {
        if (s.stream.empty()) return;

        s.offsetMs += (int)(BroadcastClockMs - s.stampMs);   // the clock never runs back
        s.stampMs = BroadcastClockMs;

        RollSchedule(s, station);
    }

    // carry the position past the segments it ran through. Nothing bounds how far ahead it
    // lies (a station untouched for an hour is an hour ahead), so the stream grows ahead of
    // the position as the roll needs it; a position past the stream's end (a skip off its
    // last segment) is served the same way. Nothing to generate: the broadcast holds at the end
    static void RollSchedule(StationSchedule& s, int station) {
        if (s.stream.empty()) return;

        if (s.offsetMs < 0) s.offsetMs = 0;

        while (true) {
            if (s.index >= s.stream.size()) {
                if (ExtendSchedule(s, station, s.index + 5)) continue;
                s.index = s.stream.size() - 1;
                s.offsetMs = 0;
                break;
            }
            if (s.offsetMs < s.stream[s.index].lengthMs) break;
            s.offsetMs -= s.stream[s.index].lengthMs;
            s.index++;
        }

        if (s.index > 256) {   // trim the consumed past, keep the deque shallow
            s.stream.erase(s.stream.begin(), s.stream.begin() + 128);
            s.index -= 128;
        }
    }

    // where in the stream the engine's queue comes from: the first queued track is looked
    // for on the given side of the timeline first, outward to the window's edge, and the
    // rest of the queue must line up behind it. A bare id is not a place: the stream repeats
    // its jingles, and over a cycle its songs. Which side counts first depends on the asker:
    // the decoder's queue is never behind the audio (ahead first), a stream fallen back from
    // the timeline is behind it (behind first). Returns the queue's first segment; -1 when
    // not from this stream anywhere in reach
    static ptrdiff_t FindScheduleQueue(const StationSchedule& s, const tRadioSettings& queue,
                                       size_t window, bool behindFirst) {
        const ptrdiff_t index = (ptrdiff_t)s.index;
        const ptrdiff_t last = (ptrdiff_t)s.stream.size() - 1;
        for (size_t d = 0; d <= window; d++) {
            for (int side = 0; side < 2; side++) {
                if (d == 0 && side) break;
                const bool behind = behindFirst ? side == 0 : side == 1;
                const ptrdiff_t i = behind ? index - (ptrdiff_t)d : index + (ptrdiff_t)d;
                if (i < 0 || i > last) continue;

                bool linedUp = true;
                for (int c = 0; c < 5 && linedUp; c++) {
                    if (queue.TrackIDs[c] != -1 && (i + c > last || s.stream[i + c].id != queue.TrackIDs[c]))
                        linedUp = false;
                }
                if (linedUp) return i;
            }
        }
        return -1;
    }

    // A position `playTime` inside segment `at`, counted along the stream from where the
    // timeline is: how far ahead of the timeline's own position it lies
    static long long PositionDriftMs(const StationSchedule& s, ptrdiff_t at, int playTime) {
        long long posMs = playTime;
        for (ptrdiff_t k = (ptrdiff_t)s.index; k < at; k++) posMs += s.stream[k].lengthMs;
        for (ptrdiff_t k = at; k < (ptrdiff_t)s.index; k++) posMs -= s.stream[k].lengthMs;
        return posMs - s.offsetMs;
    }

    // the track on the air, placed by its queue: of the queue's slots carrying the track's
    // id (an ident can sit on either side of a break) the one closest to the timeline is
    // the one playing. Returns its drift from the timeline, `at` its segment; -1 when no
    // queue in reach carries the track
    static long long PlayingDriftMs(const StationSchedule& s, const tRadioSettings& queue, int trackId,
                                    int playTime, size_t window, bool behindFirst, ptrdiff_t& at) {
        const ptrdiff_t first = FindScheduleQueue(s, queue, window, behindFirst);
        at = -1;
        if (first < 0) return 0;

        long long drift = 0;
        for (int c = 0; c < 5; c++) {
            if (queue.TrackIDs[c] != trackId) continue;
            const long long here = PositionDriftMs(s, first + c, playTime);
            if (at < 0 || (here < 0 ? -here : here) < (drift < 0 ? -drift : drift)) {
                at = first + c;
                drift = here;
            }
        }
        return at < 0 ? 0 : drift;
    }

    // the engine is only reading ahead: the timeline stands less than a stream buffer behind
    // the segment it reports as playing. At the end of every track the decoder is that far
    // ahead of the audio and names the next one early; the timeline reaches it in that time,
    // with the audio
    static bool EngineReadsAhead(int stationId) {
        if (!schedulesReady) return false;

        ScheduleGuard guard;

        StationSchedule& s = Schedules[stationId];
        if (s.stream.empty() || s.index >= s.stream.size()) return false;
        AdvanceSchedule(s, stationId);

        const tRadioSettings& queue = AERadioTrackManager.m_ActiveSettings;
        ptrdiff_t at = -1;
        PlayingDriftMs(s, queue, queue.PlayingTrackID, queue.PlayTime, 6, false, at);
        if (at < 0) return false;      // not a queue of this stream in reach: no telling

        const long long toSegment = PositionDriftMs(s, at, 0);
        return toSegment >= 0 && toSegment <= 2 * STREAM_BUFFER_SLOT_MS + SYNC_TRUST_MS;
    }

    // the first seconds of a stream, when the engine's position is not yet its audio's
    // (SyncScheduleWithEngine). The engine stamps a stream's start in the game clock the
    // moment its buffer first plays; the first frame to see a new stamp takes it into the
    // broadcast's clock
    static inline UInt32 engineStartStampMs = 0;        // the engine's last start stamp, as last seen
    static inline unsigned int engineStartClockMs = 0;  // ... and the broadcast clock at that frame

    static bool StreamSettling() {
        const UInt32 started = AERadioTrackManager.m_nLastPlayStartTimeMs;
        if (started != engineStartStampMs) {
            engineStartStampMs = started;
            engineStartClockMs = BroadcastClockMs;
        }
        return BroadcastClockMs - engineStartClockMs < SYNC_SETTLE_MS;
    }

    // what the engine reports as the position is an estimate (CAEStreamingChannel::UpdatePlayTime:
    // the decoder's stream time less the unplayed part of the two-slot buffer, placed by slot
    // bookkeeping that assumes a two-second slot where the streams' is three), and it is not the
    // audio's position at all in four situations:
    //   - for ~4 s after a stream starts it runs ahead of the audio by about a slot, or is the
    //     previous stream's clock carrying on;
    //   - from the moment the decoder rolls into the next queued track (up to six seconds before
    //     its audio is heard) it names that track with a made-up position;
    //   - for a frame or two at that roll it still names the track just ended, with the new one's
    //     position;
    //   - now and then it drops by exactly one slot for a few seconds, then recovers.
    //
    // So the timeline runs on its own clock, and the engine is listened to only where believable:
    // the queue on the air is placed next to the timeline, the timeline anchored where the two
    // agree within what a start costs; not at all in the settling after a start. Two readings are
    // not estimate errors, the audio wins at once: a stream more than the whole buffer behind the
    // timeline (no misreading of buffer slots reaches that far: the stream stood still while the
    // clock ran on), and a position off the timeline for half a minute while the station plays
    static void SyncScheduleWithEngine(int station, int trackId, int playTime) {
        if (!schedulesReady || station < 1 || station > 11) return;
        if (trackId < 0 || playTime < 0) return;

        ScheduleGuard guard;

        StationSchedule& s = Schedules[station];
        if (s.stream.empty() || s.index >= s.stream.size()) return;

        // the timeline's own answer first: it was right a frame ago, and it is what the
        // station stands on whenever the engine's answer is not believable
        AdvanceSchedule(s, station);

        const unsigned int now = BroadcastClockMs;
        if (StreamSettling()) {
            s.doubtSinceMs = 0;      // the clock starts clean once the engine is listened to again
            s.stalledSinceMs = 0;
            return;
        }

        // the queue next to the timeline, as the decoder's always is; not there - a stream
        // that has fallen far back - and it is looked for behind the timeline
        const tRadioSettings& queue = AERadioTrackManager.m_ActiveSettings;
        ptrdiff_t at = -1;
        long long driftMs = PlayingDriftMs(s, queue, trackId, playTime, 6, false, at);
        if (at < 0) driftMs = PlayingDriftMs(s, queue, trackId, playTime, s.stream.size(), true, at);

        if (at >= 0 && driftMs >= -SYNC_TRUST_MS && driftMs <= SYNC_TRUST_MS) {
            AnchorSchedule(s, station, (size_t)at, playTime, now);
            return;
        }

        // not believable - or not even a queue of this stream: the timeline keeps its own
        // clock and the engine gets the time to come back to it
        if (s.doubtSinceMs == 0) s.doubtSinceMs = now;

        // more than the whole buffer behind: the stream stood still, and the broadcast is
        // where its audio is, once the reading has held for a moment
        if (at >= 0 && driftMs < -2 * STREAM_BUFFER_SLOT_MS) {
            if (s.stalledSinceMs == 0) s.stalledSinceMs = now;
            if (now - s.stalledSinceMs >= SYNC_STALLED_HOLD_MS) {
                AnchorSchedule(s, station, (size_t)at, playTime, now);
            }
            return;
        }
        s.stalledSinceMs = 0;

        if (now - s.doubtSinceMs < SYNC_DOUBT_MS) return;

        // it never came back: the audio is elsewhere in the broadcast, and behind - this
        // is a stream that stood still while the clock ran on
        if (at < 0) return;
        AnchorSchedule(s, station, (size_t)at, playTime, now);
    }

    // the timeline placed at a segment and a position in it, as of now; a position past the
    // segment's end has already run into the next one
    static void AnchorSchedule(StationSchedule& s, int station, size_t index, int offsetMs, unsigned int now) {
        s.index = index;
        s.offsetMs = offsetMs;
        s.stampMs = now;
        s.doubtSinceMs = 0;
        s.stalledSinceMs = 0;
        RollSchedule(s, station);
    }

    // the stream from a point on, into the engine's queue format, starting at the engine's
    // next free slot: each segment's id and type, and for a song and its overlays the
    // station's song list index, which the engine books into its history. The requested
    // track type is the engine's grammar asking, it gets whatever the stream has next.
    // Returns count as the original leaves it, past the slots written: the caller reads
    // the slot it believes it queued
    static int WriteScheduleQueue(StationSchedule& s, int station, size_t from, tRadioSettings& settings, int count) {
        ExtendSchedule(s, station, from + 6);

        for (; count < 5 && from < s.stream.size(); count++, from++) {
            const ScheduleSegment& seg = s.stream[from];
            settings.TrackIDs[count] = seg.id;
            settings.TrackTypes[count] = (int8_t)seg.type;
            settings.MusicTrackIndices[count] = (seg.type >= 3 && seg.type <= 5) ? (int8_t)seg.songIndex : -1;
        }

        return count;
    }

    // StartRadio's one question, where the station would be now had it played on, answered
    // from the timeline in the original's own contract: the requested queue reset to its
    // five empty slots, the segment on now entered at its offset, the stream queued up
    // behind it, true. The engine's own TrackRadioStation (0x4EAC30, this call site is its
    // only caller) is never reached for a stock station; the police band and the user
    // tracks still get it. A skip (the user-track skip button) moves the timeline past the
    // segment on now
    static bool __fastcall HookedTrackRadioStation(CAERadioTrackManager* mgr, int /*edx*/, int station, int skipTrack) {
        if (!schedulesReady || station < 1 || station > 11) {
            return ((bool(__thiscall*)(CAERadioTrackManager*, int, int))0x4EAC30)(mgr, station, skipTrack);
        }

        ScheduleGuard guard;

        StationSchedule& s = Schedules[station];
        if (s.stream.empty()) return false;   // no timeline: StartRadio falls back to the engine's own build

        AdvanceSchedule(s, station);
        if (skipTrack) {
            s.index++;
            s.offsetMs = 0;
            RollSchedule(s, station);
        }
        s.doubtSinceMs = 0;     // the timeline was just placed by the tune: no doubt to inherit
        s.stalledSinceMs = 0;

        tRadioSettings& requested = mgr->m_RequestedSettings;
        for (int c = 0; c < 5; c++) {
            requested.TrackIDs[c] = -1;
            requested.TrackTypes[c] = TRACK_TYPE_NONE;
            requested.MusicTrackIndices[c] = -1;
        }
        WriteScheduleQueue(s, station, s.index, requested, 0);
        requested.PlayTime = s.offsetMs;

        return true;
    }

    // the engine's calls into QueueUpTracksForStation, rerouted to the timeline. Two kinds
    // reach it for a stock station: a fresh build (a station never stopped this session,
    // StartRadio builds fresh for one) starts at what is on now, and the refill while
    // playing continues after the last of the stream's segments still queued, so nothing
    // is ever queued twice
    static bool __fastcall HookedQueueUpTracksForStation(CAERadioTrackManager* mgr, int /*edx*/,
                                                         int station, int8_t* count, int type,
                                                         tRadioSettings* settings) {
        if (schedulesReady && station >= 1 && station <= 11) {
            if (!count || !settings || *count < 0 || *count >= 5) return false;   // full: nothing to add

            ScheduleGuard guard;

            StationSchedule& s = Schedules[station];
            if (!s.stream.empty()) {
                AdvanceSchedule(s, station);
                ExtendSchedule(s, station, s.index + 12);

                // a refill continues after the queued run: the queue is placed in the stream
                // next to the timeline (a bare id is not a place: an ident comes round again
                // two segments later, and one day a bare match queued the whole break a second
                // time), the stream served from behind the queue's last slot still queued.
                // A queue that cannot be placed continues from what is on now
                size_t serveFrom = s.index;
                if (settings->TrackIDs[0] != -1) {
                    ptrdiff_t at = FindScheduleQueue(s, *settings, 6, false);
                    if (at >= 0) serveFrom = (size_t)at + *count;
                }

                const int filled = WriteScheduleQueue(s, station, serveFrom, *settings, *count);
                if (filled == *count) return false;
                *count = (int8_t)filled;
                return true;
            }
        }

        // not ours: the engine's own choice, untouched
        return ((bool(__thiscall*)(CAERadioTrackManager*, int, int8_t*, int, tRadioSettings*))0x4020D0)
            (mgr, station, count, type, settings);
    }

    // StartRadio's fresh-queue start position (the engine draws 0..300000 at random here):
    // the timeline's offset inside the segment the fresh queue begins with
    static int HookedFreshQueuePosition(int lo, int hi) {
        ScheduleGuard guard;

        tRadioSettings& requested = AERadioTrackManager.m_RequestedSettings;
        int station = requested.StationID;

        if (schedulesReady && station >= 1 && station <= 11 && requested.TrackIDs[0] != -1) {
            StationSchedule& s = Schedules[station];
            if (s.index < s.stream.size() && s.stream[s.index].id == requested.TrackIDs[0]) {
                int length = s.stream[s.index].lengthMs;
                if (length > 0 && s.offsetMs >= 0 && s.offsetMs < length) {
                    return s.offsetMs;
                }
            }
        }

        return ((int(__cdecl*)(int, int))0x4D9C10)(lo, hi);   // the engine's own draw
    }

    static void DisableRadio() {
        MuteSA_Radio();

        //AERadioTrackManager.StopRadio(NULL, 0);
        MuteCustomStations();
    }

    static void RetuneRadio(int stationId) {

        // single owner of the radio-off state: every arrival at 13 enforces the silence,
        // every real tune is the user asking the radio back
        radioOffByUser = (stationId == 13);

        // retuning to the stock station already on the air: the broadcast never stopped (the
        // wheel no longer mutes it for the browse), nothing to retune. Stop-and-resume would
        // only gap it
        if (stationId >= 1 && stationId <= 12 && stationId == CurrentRadioId
            && AERadioTrackManager.m_nRadioStatus >= 0 && AERadioTrackManager.m_nRadioStatus <= 2
            && AERadioTrackManager.m_ActiveSettings.StationID == stationId) {

            radioOffByUser = false;

            if (radioWheel && !radioWheel->IsShowing()) {
                radioWheel->SyncWithSystem(stationId);
            }
            if (vehicle) SyncVehicleRadioStation(vehicle, stationId);
            return;
        }

        ForgetOnAirTrack();

        MuteSA_Radio();
        MuteCustomStations();

        // while the wheel is open the selection belongs to the hand that browses -
        // the delayed switch must not snap it back to the station it just confirmed
        if (radioWheel && !radioWheel->IsShowing()) {
            radioWheel->SyncWithSystem(stationId);
        }

        CurrentRadioId = stationId;

        // keep the driven car's settings in sync, so re-entering it starts the same station:
        // the game reads the car's own m_nRadioID, not the plugin's memory
        if (vehicle) SyncVehicleRadioStation(vehicle, stationId);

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

    static void StartRetuneRadio(char id, unsigned int delayMs = 1000) {

        MuteSA_Radio();
        MuteCustomStations();

        InterfaceSounds::Play(InterfaceSounds::radioInterfaceSoundsPath + "radioselect.mp3", "radioselect", false, true);
        InterfaceSounds::Play(InterfaceSounds::radioInterfaceSoundsPath + "retuneloop.mp3", "retuneloop", true, false);

        CVehicle* vehicle = FindPlayerVehicle(-1, false);
        
        bool canShowInfo = CanRetuneRadioStation(FindPlayerPed(), vehicle);

        if (radioWheel && !radioWheel->IsShowing()) {
            radioWheel->SyncWithSystem(id);
        }

        if (id > 13) {

            int indexCustom = id - 14;
            std::pair artist_title = Custom_Radio_Stations[indexCustom]->TryGetArtistTitle();

            if(canShowInfo) RadioInfoVisual::ShowHudLabel(Custom_Radio_Stations[indexCustom]->name, artist_title.first, artist_title.second, Custom_Radio_Stations[indexCustom]->name, true);
        }
        else {
            // the label takes the timeline's answer: what the station plays now is what the
            // tune lands on. The stored on-air name would be the song from the station's
            // last listen
            std::string artist, title;
            GetStationPreviewTrack(id, artist, title);

            if (canShowInfo) RadioInfoVisual::ShowHudLabel(SA_Radio_Stations[id - 1], artist, title, SA_Radio_Stations[id - 1], false);
        }

        STATE = "retuneRadio";
        retuneTime = CurrentTime() + delayMs;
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

    // the mod's off is wide: engine silence (station id 13 = RADIO_NONE) plus every custom station muted
    static void ToggleRadioOff() {
        if (radioOffByUser) return;

        radioOffByUser = true;
        DisableRadio();
        CurrentRadioId = 13;
        if (vehicle) SyncVehicleRadioStation(vehicle, 13);
        radioWheel->SyncWithSystem(13);

        if (CanRetuneRadioStation(FindPlayerPed(), FindPlayerVehicle(-1, false)))
            RadioInfoVisual::ShowHudLabel(SA_Radio_Stations[12], "", "", SA_Radio_Stations[12], false);
    }

    static void ShowWheelHint() {
        if (!ResoundConfig::general.textHints || ResoundConfig::general.hintsShownCount >= 7) return;

        // radio off is never taught here: the wheel is open, the claim would be false
        // (its hint rides the first vehicle entry instead)
        const std::string hints[2] = {
            "Wheel open: " + ResoundConfig::wheel.switchColor.Name() + " cycles the ring color (your pick is saved). Settings: resound_SA.ini",
            "Hide hints now: set text_hints = 0 in resound_SA.ini. They also stop on their own after a few more opens",
        };

        HintVisual::Show(hints[ResoundConfig::general.hintsShownCount % 2]);
        ResoundConfig::general.hintsShownCount++;
        ResoundConfig::StoreHintsShownCount();
    }
};