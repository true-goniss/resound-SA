# Resound SA
<img src="https://github.com/user-attachments/assets/6d02d101-e651-426b-952f-f4038336d894" width=65% height=65%>

# An .asi plugin for GTA San Andreas that adds:
- Custom drag-n-drop radio system ( GTA 5/3/VC radio system reimplementation) preserving the original radios. 
- GTA 5-like radio wheel control.
- Cassette-styled in-game media player with different cassettes, tape reflection effects, realistic sounds.
- Artist and track names of the stock radio stations.

Tools:
- Python script to reencode the .wav files exported from GTA 5 to compose the stations
- Radio icon tool to make GTA5-styled radio icon out of any .png image
- Track name tools to extract the tracks of the game audio, review them by ear and write the song table (`Tools/track names`)
- Asset check: `python Tools/check_assets.py` tells whether every file the plugin loads is in `Resources`

## Note
This page doesn't include the music or radio stations for the plugin. You will need to get them separately

The plugin creates the resound folders (radio, radio_adverts, radio_news, music) on its own at first start, so it can be started without any.

## Installation
- Install gta sa asi loader 
- Copy-paste the [releases](https://github.com/true-goniss/resound-SA/releases) .zip file contents into your game folder. Only '1.0 US' game .exe version is supported.
- The .asi may sit in the game folder or in scripts. The plugin looks for its resound folder next to gta_sa.exe either way

## Usage / Controls
### Radio
Put the: 
- folders with radio stations into resound/radio
- adverts into resound/radio_adverts
- news into resound/radio_news

Use the mouse wheel or RadioWheel [press tab] to switch between the radio stations

The stock stations show the artist and the track that is on the air. The title appears once the station has started.

### Cassette Player
- Put your music into resound/music
- double click 'C': show/hide
- End: play/pause
- PageDown: fast forward
- Delete: rewind
- PageUp: next track
- Insert: previous track

## Building
- GTA San Andreas 1.0 US
- Visual Studio with the C++ workload (toolset v145 was used)
- [plugin-sdk](https://github.com/DK22Pac/plugin-sdk): set the `PLUGIN_SDK_DIR` environment variable to its folder. The project also takes the BASS header and library and the DirectX 9 headers from there (`shared\bass`, `shared\dxsdk`)

```
"D:\Program Files\Microsoft Visual Studio\18\Community\MSBuild\Current\Bin\MSBuild.exe" msvc\resound_SA.sln /p:Configuration="GTASA Release" /p:Platform=x86
```

The plugin is written into `bin\`. Add `/p:GTA_SA_DIR="<game folder>"` to write it into `<game folder>\scripts\` instead; close the game before doing so.

## Documentation
- [Track names of the stock stations](docs/TRACK_NAMES.md): how they work and how they were matched to the tracks

## Screenshots
![image](https://github.com/user-attachments/assets/2989bd7a-407b-4ae6-b7e5-6887634fa694)
![image](https://github.com/user-attachments/assets/f8cf2fc4-3bc2-4c8e-a2f0-008d21ae82df)
![image](https://github.com/user-attachments/assets/585c6094-8f0b-43ed-876c-ee5eeefb8132)
![image](https://github.com/user-attachments/assets/6ca5b639-9693-4ad2-990d-40394633d09d)
![image](https://github.com/user-attachments/assets/e4688e30-bf0f-4405-aaa6-37af2dc13f49)
