# Track names of the stock radio stations

The artist and the title of the song on the air are shown for all ten music stations of the game:
155 songs. WCTR is a talk station and shows its name only.

## What the player sees

- **Tuning to a stock station.** The station name appears at once; the artist and the title are
  added a moment later, when the station has actually started. They come from the track the game
  is streaming at that moment, not from an earlier visit to the station.
- **Radio wheel.** For the stock stations, artist and title are shown for the station that is on
  the air. Highlighting another stock station shows its name only, as in GTA V. The top label is
  not shown while the wheel is open, and closing the wheel does not bring it back. A line wider
  than the free space inside the ring is cut with "..." as in V.
- **A DJ link is resolved to the song before it**, because the link is a separate track laid over
  that song's own music.
- Station ids and jingles before the first song of a station resolve to nothing.

## How it works

A **track id** is the number of a record in `audio/CONFIG/TrakLkup.dat` of the game. It is the id
the game reports for the stream it is reading (`CAEAudioHardware::GetActiveTrackID()`).

The songs are listed in `Source/Sound/Radio/Utils/MusicTracksNames_SA.h`, per station: the range of
the station's track ids and, ascending by id, every song with its artist and title as two separate
strings.

| Station | Ids of the station's bank | Songs |
|---|---|---|
| Playback FM | 185-314 | 12 |
| K Rose | 315-469 | 15 |
| K-DST | 470-625 | 17 |
| Bounce FM | 767-945 | 17 |
| SF-UR | 946-1060 | 16 |
| Radio Los Santos | 1061-1212 | 16 |
| Radio X | 1213-1359 | 15 |
| CSR 103.9 | 1360-1489 | 13 |
| K-Jah West | 1490-1650 | 16 |
| Master Sounds 98.3 | 1651-1820 | 18 |
| WCTR | 1821-1921 | none yet |

`MusicTracksNames_SA::GetStationSongByTrackId(stationId, trackId, artist, title)` looks the track
up in the songs of that one station: the last of its songs with an id not greater than the track id,
so every id between two songs belongs to the earlier song. A track of another station is never
found, and neither are the station ids and jingles before the first song.

`RefreshOnAirTrack` asks for the selected station only while the game's audio engine reports that
very station. At a retune the engine changes the station a moment before it starts streaming its
track, and a track that is still the previous station's must not become the new station's song.

A station bank is laid out as 35 to 60 station ids and jingles, then the songs; each song is
followed by two groups of DJ links, usually three variants of the same bed in each.

| Code | What it does |
|---|---|
| `RadioSystem::RefreshOnAirTrack` | Runs every frame. Reads the streamed track for the tuned stock station and resolves it. |
| `RadioSystem::ForgetOnAirTrack` | Called at each retune; drops the info of the station that was on the air. |
| `RadioInfoVisual` | Two labels with a state of their own: the top label (icon, station, artist and title; fades in and out) and the wheel label. `SetTrackInfo` feeds both, each only while it shows that station. |
| `RadioWheel::SetOnAirTrack` | Keeps artist and title of the wheel item of the station on the air. |

## Changing a title

Edit `MusicTracksNames_SA.h`. The file is Windows-1251, like the rest of the sources. Artist and
title are separate string literals, so a title may contain dashes and quotes (escape a quote as
`\"`) without any parsing involved.

## Where the titles come from

The game stores no song names. All 1,922 tracks of the game audio were extracted and measured, and
each of the 155 songs was listened to and matched to the published tracklist of its station on a
review page.

The rule for DJ links was checked against the audio rather than assumed: for every group of links
between two songs the beat under the clip was compared with both neighbouring songs. In 287 of the
290 groups it is the previous song's; in the other three both songs score about as high as an
unrelated one. After the last song of a station the clips matched the last song on seven stations;
on Bounce FM, SF-UR and CSR 103.9 the result was inconclusive, and they are treated as the last
song's links all the same.

## Re-doing the review or adding songs

Requirements: Python 3 with `numpy`, `ffmpeg` on `PATH`, and the `audio` folder of GTA San Andreas
1.0 US.

```
python -I "Tools/track names/sa_audio.py" --audio "<game folder>\audio" --out review --excerpt-sec 30
python -I "Tools/track names/make_review.py" --review review
```

1. `sa_audio.py` decodes the stream packs, measures every track and cuts a 30-second excerpt of
   each track of 60 seconds or more into `review\<pack>\`. It also writes `review\tracks.csv`.
2. `make_review.py` builds `review\review.html`. Open it in a browser: Space plays the excerpt,
   Enter confirms the row and moves on. The published tracklist of the station is offered as a
   hint; songs already in the table are prefilled. Progress is kept by the browser for that page,
   so keep using the same file in the same browser.
3. "Save to file" writes `track_names.txt`. Turn it into the table:

```
python -I "Tools/track names/make_track_table.py" track_names.txt Source/Sound/Radio/Utils/MusicTracksNames_SA.h
```

`Tools/track names/track_names.txt` is the list the current table was generated from; running the
command on it reproduces the file byte for byte.

`review/` is a working directory and is ignored by git.

## Game audio format

Kept here for reference; it was taken from the [Audio stream](https://gta.fandom.com/wiki/Audio_stream)
article on GTA Wiki and checked against the files of the game.

- Every file in `AUDIO\STREAMS` is XOR-ed with the repeating 16-byte key
  `EA 3A C4 A1 9A A8 14 F3 48 B0 D7 23 9D E8 FF F1`, aligned to the start of the file.
- A track is a header followed by Ogg Vorbis audio (48 kHz): 8000 bytes of beat entries, then
  eight length entries of which one is valid (the length of the audio), then four bytes.
- `TrakLkup.dat` holds 12-byte records (tag, offset, length). The offset points at the header of
  the track. The length field is inconsistent: for the station ids and jingles before a station's
  first song it is the audio length alone, from the first song on it includes the header as well.
  `sa_audio.py` therefore takes the audio length from the header's own entry.
