"""
Write the mod's stock radio song table (MusicTracksNames_SA.h) from a reviewed track list.

Usage: python -I make_track_table.py <track_names.txt> <output .h>

track_names.txt is the export of the review page: "PACK ID<TAB>Artist — Title[<TAB>(unconfirmed)]<TAB>Station".
Track ids are record numbers of the game's audio bank; the station ranges below come from the bank
layout (sa_audio.py) and are checked against the ids in the list.
"""
import sys

OUT = 'MusicTracksNames_SA.h'

# game radio station id, station pack, station name as the mod spells it, first and last track id of the pack
STATIONS = [
    (1, 'CH', 'Playback FM', 185, 314),
    (2, 'CO', 'K Rose', 315, 469),
    (3, 'CR', 'K DST', 470, 625),
    (4, 'DS', 'Bounce FM', 767, 945),
    (5, 'HC', 'SF UR', 946, 1060),
    (6, 'MH', 'Radio Los Santos', 1061, 1212),
    (7, 'MR', 'Radio X', 1213, 1359),
    (8, 'NJ', 'CSR 103.9', 1360, 1489),
    (9, 'RE', 'K Jah West', 1490, 1650),
    (10, 'RG', 'Master Sounds 98.3', 1651, 1820),
    (11, 'TK', 'WCTR', 1821, 1921),
]
SEPARATOR = ' \u2014 '   # " — " between artist and title, as the review page writes it


def cpp(text):
    return text.replace('\\', '\\\\').replace('"', '\\"')


def main():
    src, out = sys.argv[1], sys.argv[2]
    songs = {}   # pack -> [(id, artist, title)]
    problems = []
    for n, line in enumerate(open(src, encoding='utf-8-sig').read().splitlines()[1:], 2):
        parts = line.split('\t')
        if len(parts) < 2 or not parts[0].strip():
            continue
        if '(unconfirmed)' in line:
            problems.append(f'line {n}: not confirmed: {parts[0]}')
        pack, tid = parts[0].split()
        if SEPARATOR not in parts[1]:
            problems.append(f'line {n}: no "{SEPARATOR}" between artist and title: {parts[1]!r}')
            continue
        artist, title = parts[1].split(SEPARATOR, 1)
        # normalize the export's typographic apostrophes: the game font is plain ASCII
        artist, title = (s.replace('\u2019', "'") for s in (artist, title))
        songs.setdefault(pack, []).append((int(tid), artist.strip(), title.strip()))
    if problems:
        sys.exit('\n'.join(problems))

    used = set(songs)
    lines = [
        '#pragma once',
        '#include <string>',
        '#include <utility>',
        '#include <vector>',
        '',
        '/*',
        '    by gon_iss (c) 2024 - 2026',
        '',
        '    Track id = record number in the game\'s audio bank (TrakLkup.dat), as reported by the game.',
        '    A bank starts with ids and jingles, then songs; DJ links lay over the previous song,',
        '    so ids between two songs belong to the earlier one. Titles matched by ear.',
        '*/',
        '',
        'struct SAStationTracks',
        '{',
        '    int stationId;    // game radio station id',
        '    int firstTrackId; // range of the station\'s track ids in the audio bank',
        '    int lastTrackId;',
        '    std::vector<std::pair<int, std::pair<std::string, std::string>>> songs; // track id -> artist, title',
        '};',
        '',
        'static class MusicTracksNames_SA',
        '{',
        '    static inline std::vector<SAStationTracks> Stations = {',
    ]
    for station_id, pack, name, first, last in STATIONS:
        ids = sorted(s for s, a, t in songs.get(pack, []))
        if ids and (ids[0] < first or ids[-1] > last):
            sys.exit(f'{name}: song ids {ids[0]}..{ids[-1]} outside the pack range {first}..{last}')
        note = '' if ids else ' // a talk station: no songs'
        lines.append(f'        {{ {station_id}, {first}, {last}, {{{note} // {name}')
        for tid, artist, title in sorted(songs.get(pack, [])):
            lines.append(f'            {{ {tid}, {{ "{cpp(artist)}", "{cpp(title)}" }} }},')
        lines.append('        } },')
        used.discard(pack)
    if used:
        sys.exit(f'tracks of unknown packs in the list: {sorted(used)}')
    lines += [
        '    };',
        '',
        'public:',
        '',
        '    // station-scoped lookup: at a retune the engine already names the new station while',
        '    // still streaming the old one, so another station\'s track must never match',
        '    static bool GetStationSongByTrackId(int stationId, int trackId, std::string& artist, std::string& title) {',
        '',
        '        for (const SAStationTracks& station : Stations) {',
        '            if (station.stationId != stationId) continue;',
        '',
        '            if (trackId < station.firstTrackId || trackId > station.lastTrackId) return false;',
        '',
        '            for (auto song = station.songs.rbegin(); song != station.songs.rend(); ++song) {',
        '                if (song->first <= trackId) {',
        '                    artist = song->second.first;',
        '                    title = song->second.second;',
        '                    return true;',
        '                }',
        '            }',
        '',
        '            return false;',
        '        }',
        '',
        '        return false;',
        '    }',
        '};',
        '',
    ]
    data = '\r\n'.join(lines).encode('cp1251')   # the mod sources are Windows-1251
    with open(out, 'wb') as f:
        f.write(data)
    total = sum(len(v) for v in songs.values())
    print(f'{out}: {total} songs in {sum(1 for p in songs)} stations, {len(data)} bytes, cp1251, CRLF')


if __name__ == '__main__':
    main()
