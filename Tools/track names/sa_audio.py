"""
Extract GTA San Andreas PC audio streams (AUDIO/STREAMS/*) track by track.

Layout, checked against the files of this game install:
  * every stream file is XOR-obfuscated with a repeating 16-byte key, aligned to the file start
  * audio/CONFIG/TrakLkup.dat is an array of 12-byte records {tag, offset, length};
    the record index is the track id the game reports (and the one the mod uses)
  * a record's offset points at a track header: 8000 bytes of beat entries, then 8 length
    entries (ogg length, rate), then a 4-byte tail. The Ogg Vorbis data follows the header.

Usage:
  python -I sa_audio.py --audio <game>/audio --out <dir> [--min-sec 60] [--excerpt-sec 30]
Without --excerpt-sec only tracks.csv is written (durations of every track).
"""
import argparse
import csv
import os
import struct
import subprocess
import sys
import tempfile

import numpy as np

KEY = np.frombuffer(bytes.fromhex('EA3AC4A19AA814F348B0D7239DE8FFF1'), dtype=np.uint8)
HEADER_SIZE = 8068
PAD = 0xCDCDCDCD


def read_records(path):
    data = open(path, 'rb').read()
    return [struct.unpack_from('<III', data, i * 12) for i in range(len(data) // 12)]


def split_banks(records):
    """A bank starts at a record whose offset is 0."""
    banks, cur = [], None
    for i, (tag, off, ln) in enumerate(records):
        if off == 0:
            cur = {'first': i, 'last': i, 'end': 0}
            banks.append(cur)
        if cur is None:
            continue
        cur['last'] = i
        cur['end'] = max(cur['end'], off + ln)
    return banks


def read_stream_names(path):
    """Stream pack names in pak order (StrmPaks.dat: fixed 16-byte name fields)."""
    data = open(path, 'rb').read()
    names = [data[i:i + 16].split(b'\0', 1)[0].decode('ascii') for i in range(0, len(data), 16)]
    return [n for n in names if n]


def decode(path):
    raw = np.frombuffer(open(path, 'rb').read(), dtype=np.uint8)
    return bytes(raw ^ np.resize(KEY, raw.size))


def track_ogg(dec, off):
    """Ogg data of the track whose header starts at off, or None if the header is not valid."""
    lens = struct.unpack_from('<16I', dec, off + 8000)
    entries = [(v, r) for v, r in zip(lens[0::2], lens[1::2]) if v not in (PAD, 0)]
    if len(entries) != 1:
        return None
    length = entries[0][0]
    start = off + HEADER_SIZE
    if dec[start:start + 4] != b'OggS' or start + length > len(dec):
        return None
    return dec[start:start + length]


def ogg_duration(buf):
    """(seconds, sample rate) from the stream's last page granule position."""
    p = buf.find(b'\x01vorbis')
    if p < 0:
        return None
    rate = struct.unpack_from('<I', buf, p + 12)[0]
    serial = buf[14:18]
    granule, pos = None, 0
    while True:
        k = buf.find(b'OggS', pos)
        if k < 0:
            break
        if buf[k + 4] == 0 and buf[k + 14:k + 18] == serial:
            granule = struct.unpack_from('<q', buf, k + 6)[0]
        pos = k + 4
    if granule is None or not rate:
        return None
    return granule / rate, rate


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--audio', required=True)
    ap.add_argument('--out', required=True)
    ap.add_argument('--min-sec', type=float, default=60.0, help='tracks at least this long count as songs')
    ap.add_argument('--excerpt-sec', type=float, default=0.0, help='write an mp3 excerpt of this length for every song')
    ap.add_argument('--packs', default='', help='comma separated pack names, default all')
    args = ap.parse_args()

    cfg, streams = os.path.join(args.audio, 'CONFIG'), os.path.join(args.audio, 'streams')
    records = read_records(os.path.join(cfg, 'TrakLkup.dat'))
    banks = split_banks(records)
    names = read_stream_names(os.path.join(cfg, 'StrmPaks.dat'))
    if len(banks) != len(names):
        sys.exit(f'{len(banks)} banks in TrakLkup.dat but {len(names)} stream packs')
    wanted = [p for p in args.packs.split(',') if p]

    os.makedirs(args.out, exist_ok=True)
    rows, bad = [], []
    for name, bank in zip(names, banks):
        if wanted and name not in wanted:
            continue
        path = os.path.join(streams, name)
        size = os.path.getsize(path)
        # a pack may end with one more header after its last track
        if not 0 <= size - bank['end'] <= HEADER_SIZE:
            sys.exit(f'{name}: size {size} does not match the bank end {bank["end"]}')
        dec = decode(path)
        for tid in range(bank['first'], bank['last'] + 1):
            tag, off, ln = records[tid]
            ogg = track_ogg(dec, off)
            if ogg is None:
                bad.append((name, tid))
                continue
            info = ogg_duration(ogg)
            seconds = round(info[0], 1) if info else None
            rows.append({'pack': name, 'id': tid, 'seconds': seconds,
                         'rate': info[1] if info else None, 'bytes': len(ogg)})
            if args.excerpt_sec and seconds and seconds >= args.min_sec:
                folder = os.path.join(args.out, name)
                os.makedirs(folder, exist_ok=True)
                mp3 = os.path.join(folder, f'{name}_{tid}.mp3')
                with tempfile.NamedTemporaryFile(suffix='.ogg', delete=False) as tmp:
                    tmp.write(ogg)
                    ogg_path = tmp.name
                try:
                    # skip the intro: cut from a quarter of the way into the track
                    subprocess.run(['ffmpeg', '-v', 'error', '-y', '-ss', f'{seconds * 0.25:.2f}',
                                    '-i', ogg_path, '-t', str(args.excerpt_sec), '-vn',
                                    '-c:a', 'libmp3lame', '-b:a', '96k', mp3], check=True)
                finally:
                    os.remove(ogg_path)
        dec = None
        songs = [r for r in rows if r['pack'] == name and r['seconds'] and r['seconds'] >= args.min_sec]
        print(f'{name:<9} ids {bank["first"]:>4}-{bank["last"]:<4} tracks {bank["last"] - bank["first"] + 1:>3}'
              f'  songs(>={args.min_sec:.0f}s) {len(songs):>3}  {sum(r["seconds"] for r in songs) / 60:6.0f} min')

    with open(os.path.join(args.out, 'tracks.csv'), 'w', newline='', encoding='utf-8') as f:
        w = csv.DictWriter(f, fieldnames=['pack', 'id', 'seconds', 'rate', 'bytes'])
        w.writeheader()
        w.writerows(rows)
    print('tracks written to index:', len(rows))
    if bad:
        print('UNSUPPORTED HEADERS (skipped):', bad)


if __name__ == '__main__':
    main()
