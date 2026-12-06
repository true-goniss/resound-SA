"""
Write the mod's stock radio song table (MusicTracksNames_SA.h) from a reviewed track list,
and the track duration table (MusicTrackLengths_SA.h) from a durations export.

Usage: python -I make_track_table.py <track_names.txt> <output .h> [<track_durations.csv> <lengths .h>]

track_names.txt is the export of the review page: "PACK ID<TAB>Artist — Title[<TAB>(unconfirmed)]<TAB>Station".
Track ids are record numbers of the game's audio bank; the station ranges below come from the bank
layout (sa_audio.py) and are checked against the ids in the list.

track_durations.csv is sa_audio.py's tracks.csv export: "pack,id,seconds,rate,bytes" for every
bank record. The durations are exact - the ogg granule position the stream itself carries, the
same number the audio engine reports as the track length (the engine's own live length is only
reliable for songs; for DJ links and jingles it reads a segment, so the repair math uses this
table instead).
"""
import csv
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


def parse_list(src):
    """Read the review page export into pack -> [(id, artist, title)]."""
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
        # normalize the review export's typographic apostrophes: the mod's table and the
        # game font stay plain ASCII
        artist, title = (s.replace('\u2019', "'") for s in (artist, title))
        songs.setdefault(pack, []).append((int(tid), artist.strip(), title.strip()))
    if problems:
        sys.exit('\n'.join(problems))
    return songs


def write_names(songs, out):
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
        '    Songs of the stock radio stations. A track id is a record number of the game\'s audio bank',
        '    (audio/CONFIG/TrakLkup.dat); it is the id the game reports for the track it is streaming.',
        '',
        '    A station bank starts with station ids and jingles, then go the songs. A DJ link is a separate',
        '    track laid over the previous song\'s music, so every id between two songs belongs to the earlier',
        '    song. Titles were matched to ids by listening to every track.',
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
        '    // Artist and title of the song a track id belongs to, looked up in the songs of one',
        '    // station only. A track streamed by another station is never that station\'s song, even',
        '    // for the moment at a retune when the audio engine already names the new station but',
        '    // still streams the old one. False for other stations\' tracks, station ids and jingles',
        '    // before the first song, unknown ids.',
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


def write_lengths(durations_csv, out):
    """Emit MusicTrackLengths_SA.h: track id -> duration ms, for every id of every station pack."""
    ms = {}
    with open(durations_csv, newline='', encoding='utf-8') as f:
        for row in csv.DictReader(f):
            if row['seconds']:
                ms[int(row['id'])] = round(float(row['seconds']) * 1000)

    known = 0
    lines = [
        '#pragma once',
        '',
        '/*',
        '    by gon_iss (c) 2024 - 2026',
        '',
        '    Track durations in ms by track id, from the game\'s own stream headers',
        '    (sa_audio.py: the ogg granule position each stream carries). The audio',
        '    engine reports the same number as a song\'s length; for DJ links, jingles',
        '    and adverts it reads only a segment, so their true lengths live here.',
        '    Indexed by track id; -1 where the bank carries no duration.',
        '*/',
        '',
        'static class MusicTrackLengths_SA',
        '{',
        '    static inline int Lengths[1922] = {',
    ]
    # every pack of the bank in id order: the array is indexed by the track id the
    # game itself reports, so no id range may be skipped or reordered
    sections = [
        ('AA (dispatch)', 0, 65), ('adverts', 66, 134), ('ambience', 135, 174), ('beats', 175, 184),
    ] + [(name, first, last) for _, pack, name, first, last in STATIONS[:3]] \
      + [('cutscene', 626, 766)] \
      + [(name, first, last) for _, pack, name, first, last in STATIONS[3:]]
    covered = 0
    for name, first, last in sections:
        assert first == covered, f'span {name} starts at {first}, array so far {covered}'
        covered = last + 1
        lines.append(f'        // {name} ({first}..{last})')
        row = []
        for tid in range(first, last + 1):
            length = ms.get(tid, -1)
            if length > 0:
                known += 1
            row.append(f'{length:>7}')
            if len(row) == 8:
                lines.append('        ' + ','.join(row) + ',')
                row = []
        if row:
            lines.append('        ' + ','.join(row) + ',')
    assert covered == 1922, covered
    lines += [
        '    };',
        '',
        'public:',
        '',
        '    // the track\'s true duration in ms, or -1 if the bank carries none',
        '    static int GetTrackLengthMs(int trackId) {',
        '        return (trackId >= 0 && trackId < 1922) ? Lengths[trackId] : -1;',
        '    }',
        '};',
        '',
    ]
    data = '\r\n'.join(lines).encode('cp1251')
    with open(out, 'wb') as f:
        f.write(data)
    print(f'{out}: {known} tracks with durations, {len(data)} bytes, cp1251, CRLF')


if __name__ == '__main__':
    args = sys.argv[1:]
    if len(args) == 4:
        src, out, dur_csv, len_out = args
    else:
        src, out = args
        dur_csv = len_out = None
    songs = parse_list(src)
    write_names(songs, out)
    if dur_csv:
        write_lengths(dur_csv, len_out)
