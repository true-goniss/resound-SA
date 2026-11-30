"""
Build review.html: an offline page for matching SA radio track ids to song titles by ear.

Reads tracks.csv and the excerpts written by sa_audio.py and lists every song of a station with a
player, so each one can be listened to and given a title (the published tracklist of the station is
offered as a hint). The page exports "PACK ID<TAB>Artist — Title[<TAB>(unconfirmed)]<TAB>Station",
which make_track_table.py turns into the mod's table. Songs already in that table are prefilled.

Usage: python -I make_review.py --review <dir with tracks.csv and excerpts> [--out review.html] [--table MusicTracksNames_SA.h]
"""
import argparse
import csv
import json
import os
import re

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(os.path.dirname(HERE))
TABLE = os.path.join(REPO, 'Source', 'Sound', 'Radio', 'Utils', 'MusicTracksNames_SA.h')
MIN_SECONDS = 60.0

# stream pack -> station. Pack codes follow the station genre (CO = country, RE = reggae, ...) and
# the number of long tracks in every pack equals the published song count of that station.
STATIONS = [
    ('CH', 'Playback FM'),
    ('CO', 'K Rose'),
    ('CR', 'K-DST'),
    ('DS', 'Bounce FM'),
    ('HC', 'SF-UR'),
    ('MH', 'Radio Los Santos'),
    ('MR', 'Radio X'),
    ('NJ', 'CSR 103.9'),
    ('RE', 'K-Jah West'),
    ('RG', 'Master Sounds 98.3'),
    ('TK', 'WCTR'),
]

# Songs of each station as published on GTA Wiki (original 2004 tracklists; the order there is not the
# in-game order). They are candidates to confirm by ear, not an assignment.
TRACKLISTS = {
    'Playback FM': [
        'Kool G Rap & DJ Polo — Road to the Riches',
        'Big Daddy Kane — Warm It Up, Kane',
        'Spoonie Gee — The Godfather',
        'Masta Ace — Me and the Biz',
        'Slick Rick — Children\'s Story',
        'Public Enemy — Rebel Without a Pause',
        'Eric B. & Rakim — I Know You Got Soul',
        'Rob Base and DJ E-Z Rock — It Takes Two',
        'Gang Starr — B.Y.S.',
        'Biz Markie — Vapors',
        'Brand Nubian — Brand Nubian',
        'Ultramagnetic MCs — Critical Beatdown',
    ],
    'K Rose': [
        'Jerry Reed — Amos Moses',
        'Conway Twitty and Loretta Lynn — Louisiana Woman, Mississippi Man',
        'Hank Williams — Hey Good Lookin\'',
        'Juice Newton — Queen of Hearts',
        'The Statler Brothers — New York City',
        'Asleep At The Wheel — The Letter That Johnny Walker Read',
        'The Desert Rose Band — One Step Forward',
        'Willie Nelson — Crazy (1961 Demo)',
        'Patsy Cline — Three Cigarettes in an Ashtray',
        'The Statler Brothers — Bed of Roses',
        'Mickey Gilley — Make the World Go Away',
        'Ed Bruce — Mammas Don\'t Let Your Babies Grow Up to Be Cowboys',
        'Merle Haggard — Always Wanting You',
        'Whitey Shafer — All My Ex\'s Live in Texas',
        'Eddie Rabbitt — I Love a Rainy Night',
    ],
    'K-DST': [
        'Foghat — Slow Ride',
        'Creedence Clearwater Revival — Green River',
        'Heart — Barracuda',
        'Kiss — Strutter',
        'Toto — Hold the Line',
        'Rod Stewart — Young Turks',
        'Tom Petty — Runnin\' Down a Dream',
        'Joe Cocker — Woman to Woman',
        'Humble Pie — Get Down to It',
        'Grand Funk Railroad — Some Kind of Wonderful',
        'Lynyrd Skynyrd — Free Bird',
        'America — A Horse with No Name',
        'The Who — Eminence Front',
        'Boston — Smokin\'',
        'David Bowie — Somebody Up There Likes Me',
        'Eddie Money — Two Tickets to Paradise',
        'Billy Idol — White Wedding',
    ],
    'Bounce FM': [
        'Dazz Band — Let It Whip',
        'Fatback Band — Yum Yum (Gimme Some)',
        'The Gap Band — You Dropped a Bomb on Me',
        'Kool & the Gang — Hollywood Swinging',
        'Cameo — Candy',
        'MFSB feat. The Three Degrees — Love Is The Message (Love Groove Bonus)',
        'Johnny Harris — Odyssey (7" Single)',
        'Roy Ayers — Running Away',
        'Ohio Players — Love Rollercoaster',
        'The Isley Brothers — Between The Sheets',
        'Zapp — I Can Make You Dance',
        'Rick James — Cold Blooded',
        'Ronnie Hudson and The Street People — West Coast Poplock',
        'George Clinton — Loopzilla',
        'Ohio Players — Funky Worm',
        'Maze — Twilight',
        'Lakeside — Fantastic Voyage',
    ],
    'SF-UR': [
        'Joe Smooth feat. Anthony Thomas — Promised Land (Club Mix)',
        '808 State — Pacific 202',
        'A Guy Called Gerald — Voodoo Ray (Original Mix)',
        'Frankie Knuckles feat. Jamie Principle — Your Love',
        'Raze — Break 4 Love',
        'Cultural Vibe — Ma Foom Bey (Love Chant Version)',
        'Jomanda — Make My Body Rock (The Basic Mix)',
        'CeCe Rogers — Someday',
        'Nightwriters — Let The Music Use You',
        'Mr. Fingers — Can You Feel It? (Chuck D. Mix)',
        'Marshall Jefferson — Move Your Body',
        'Maurice — This Is Acid (A New Dance Craze) (K & T Mix)',
        'The Todd Terry Project — Weekend',
        'Fallout — The Morning After (Sunrise Mix)',
        'Robert Owens — I\'ll Be Your Friend (Original DEF Mix)',
        'The 28th Street Crew — I Need A Rhythm',
    ],
    'Radio Los Santos': [
        '2Pac feat. Pogo — I Don\'t Give a Fuck',
        'Compton\'s Most Wanted — Hood Took Me Under',
        'Dr. Dre feat. Snoop Dogg — Nuthin\' But A \'G\' Thang',
        'Too $hort — The Ghetto',
        'N.W.A. feat. Admiral Dancehall — Alwayz into Somethin\'',
        'Ice Cube feat. Das EFX — Check Yo Self (The Message Remix) (Clean version)',
        'Kid Frost — La Raza',
        'Cypress Hill — How I Could Just Kill a Man',
        'Dr. Dre feat. Snoop Dogg, RBX, Jewell — Fuck wit Dre Day (And Everybody\'s Celebratin\')',
        'The D.O.C. — It\'s Funky Enough',
        'N.W.A. — Express Yourself',
        'Ice Cube — It Was a Good Day',
        'Eazy-E — Eazy-Er Said Than Dunn',
        'Above the Law — Murder Rap',
        'Dr. Dre feat. Snoop Dogg — Deep Cover',
        'Da Lench Mob feat. Ice Cube — Guerillas in tha Mist',
    ],
    'Radio X': [
        'Helmet — Unsung',
        'Depeche Mode — Personal Jesus',
        'Faith No More — Midlife Crisis',
        'Danzig — Mother',
        'Living Colour — Cult of Personality',
        'Primal Scream — Movin\' on Up',
        'Guns N\' Roses — Welcome to the Jungle',
        'L7 — Pretend We\'re Dead',
        'Ozzy Osbourne — Hellraiser',
        'Soundgarden — Rusty Cage',
        'Rage Against the Machine — Killing in the Name',
        'Jane\'s Addiction — Been Caught Stealing',
        'The Stone Roses — Fools Gold',
        'Alice in Chains — Them Bones',
        'Stone Temple Pilots — Plush',
    ],
    'CSR 103.9': [
        'SWV — I\'m So Into You',
        'Soul II Soul — Keep On Movin\'',
        'Samuelle — So You Like What You See',
        'Johnny Gill — Rub You the Right Way',
        'Ralph Tresvant — Sensitivity',
        'Guy — Groove Me',
        'Aaron Hall — Don\'t Be Afraid',
        'Boyz II Men — Motownphilly',
        'Bell Biv DeVoe — Poison',
        'Today — I Got the Feeling',
        'Wreckx-n-Effect — New Jack Swing',
        'Bobby Brown — Don\'t Be Cruel',
        'En Vogue — My Lovin\' (You\'re Never Gonna Get It)',
    ],
    'K-Jah West': [
        'Black Harmony — Don\'t Let It Go to Your Head',
        'Blood Sisters — Ring My Bell',
        'Shabba Ranks — Wicked Inna Bed',
        'Buju Banton — Batty Rider',
        'Augustus Pablo — King Tubby Meets Rockers Uptown',
        'Dennis Brown — Revolution',
        'Willi Williams — Armagideon Time',
        'I-Roy — Sidewalk Killer',
        'Toots & The Maytals — Funky Kingston',
        'Dillinger — Cokane in My Brain',
        'Toots & The Maytals — Pressure Drop',
        'Pliers — Bam Bam',
        'Barrington Levy — Here I Come',
        'Reggie Stepper — Drum Pan Sound',
        'Black Uhuru — Great Train Robbery',
        'Max Romeo & The Upsetters — Chase The Devil',
    ],
    'Master Sounds 98.3': [
        'Charles Wright & the Watts 103rd Street Rhythm Band — Express Yourself',
        'Maceo & The Macks — Cross The Tracks (We Better Go Back)',
        'Harlem Underground Band — Smokin\' Cheeba Cheeba',
        'The Chakachas — Jungle Fever',
        'Bob James — Nautilus',
        'Booker T. & the MG\'s — Green Onions',
        'The Blackbyrds — Rock Creek Park',
        'Bobby Byrd — Hot Pants - I\'m Coming, I\'m Coming, I\'m Coming',
        'James Brown — Funky President (People It\'s Bad)',
        'Lyn Collins — Rock Me Again And Again',
        'Maceo & The Macks — Soul Power \'74',
        'Bobby Byrd — I Know You Got Soul',
        'James Brown — The Payback',
        'Lyn Collins — Think (About It)',
        'The JB\'s — The Grunt',
        'War — Low Rider',
        'Gloria Jones — Tainted Love',
        'Sir Joe Quarterman & Free Soul — (I Got) So Much Trouble In My Mind',
    ],
    # a talk station: the list is its programs, the long tracks are parts of the shows
    'WCTR': [
        'WCTR News',
        'The Tight End Zone',
        'The Wild Traveler',
        'Entertaining America',
        'Gardening with Maurice',
        'I Say/You Say',
        'Lonely Hearts',
        'Area 53',
    ],
}

# a song line of the mod's table: { 1111, { "artist", "title" } },
SONG_LINE = re.compile(r'\{\s*(\d+),\s*\{\s*"((?:[^"\\]|\\.)*)",\s*"((?:[^"\\]|\\.)*)"\s*\}\s*\}')


def unescape(literal):
    return re.sub(r'\\(.)', r'\1', literal)


def table_entries(path):
    """track id -> 'artist — title' for the songs that are already in the mod's table."""
    text = open(path, encoding='cp1251').read()
    return {m.group(1): f'{unescape(m.group(2))} \u2014 {unescape(m.group(3))}' for m in SONG_LINE.finditer(text)}


def mmss(seconds):
    s = int(round(seconds))
    return f'{s // 60}:{s % 60:02d}'


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--review', required=True, help='directory with tracks.csv and the excerpts, see sa_audio.py')
    ap.add_argument('--out', help='page to write, default review.html inside --review')
    ap.add_argument('--table', default=TABLE, help='the mod\'s MusicTracksNames_SA.h to prefill from')
    args = ap.parse_args()
    out = args.out or os.path.join(args.review, 'review.html')

    rows = list(csv.DictReader(open(os.path.join(args.review, 'tracks.csv'), encoding='utf-8')))
    known = table_entries(args.table)
    stations = []
    for pack, name in STATIONS:
        tracks = sorted((r for r in rows if r['pack'] == pack and float(r['seconds']) >= MIN_SECONDS),
                        key=lambda r: int(r['id']))
        if not tracks:
            continue   # the scan was limited to other packs
        if name != 'WCTR' and len(tracks) != len(TRACKLISTS[name]):
            raise SystemExit(f'{name}: {len(tracks)} long tracks in {pack} but {len(TRACKLISTS[name])} published songs')
        stations.append({
            'pack': pack,
            'name': name,
            'candidates': TRACKLISTS[name],
            'tracks': [{
                'id': t['id'],
                'seconds': mmss(float(t['seconds'])),
                'file': f'{pack}/{pack}_{t["id"]}.mp3',
                'initial': known.get(t['id'], ''),
            } for t in tracks],
        })

    template = os.path.join(HERE, 'review_page.html.tpl')
    page = open(template, encoding='utf-8').read()
    if '/*__DATA__*/null' not in page:
        raise SystemExit('review_page.html.tpl has no data placeholder')
    data = json.dumps(stations, ensure_ascii=False).replace('</', '<\\/')
    with open(out, 'w', encoding='utf-8') as f:
        f.write(page.replace('/*__DATA__*/null', data))
    for s in stations:
        pref = sum(1 for t in s['tracks'] if t['initial'])
        print(f"{s['name']:<20} {s['pack']}  tracks {len(s['tracks']):>3}  candidates {len(s['candidates']):>3}  prefilled {pref}")
    print('page written to', out)


if __name__ == '__main__':
    main()
