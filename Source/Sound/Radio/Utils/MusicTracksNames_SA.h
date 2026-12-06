#pragma once
#include <string>
#include <utility>
#include <vector>

/*
    by gon_iss (c) 2024 - 2026

    Songs of the stock radio stations. A track id is a record number of the game's audio bank
    (audio/CONFIG/TrakLkup.dat); it is the id the game reports for the track it is streaming.

    A station bank starts with station ids and jingles, then go the songs. A DJ link is a separate
    track laid over the previous song's music, so every id between two songs belongs to the earlier
    song. Titles were matched to ids by listening to every track.
*/

struct SAStationTracks
{
    int stationId;    // game radio station id
    int firstTrackId; // range of the station's track ids in the audio bank
    int lastTrackId;
    std::vector<std::pair<int, std::pair<std::string, std::string>>> songs; // track id -> artist, title
};

static class MusicTracksNames_SA
{
    static inline std::vector<SAStationTracks> Stations = {
        { 1, 185, 314, { // Playback FM
            { 231, { "Masta Ace", "Me and the Biz" } },
            { 238, { "Big Daddy Kane", "Warm It Up, Kane" } },
            { 245, { "Kool G Rap & DJ Polo", "Road to the Riches" } },
            { 252, { "Public Enemy", "Rebel Without a Pause" } },
            { 259, { "Rob Base and DJ E-Z Rock", "It Takes Two" } },
            { 266, { "Eric B. & Rakim", "I Know You Got Soul" } },
            { 273, { "Brand Nubian", "Brand Nubian" } },
            { 280, { "Slick Rick", "Children's Story" } },
            { 287, { "Gang Starr", "B.Y.S." } },
            { 294, { "Ultramagnetic MCs", "Critical Beatdown" } },
            { 301, { "Biz Markie", "Vapors" } },
            { 308, { "Spoonie Gee", "The Godfather" } },
        } },
        { 2, 315, 469, { // K Rose
            { 365, { "Jerry Reed", "Amos Moses" } },
            { 372, { "Conway Twitty and Loretta Lynn", "Louisiana Woman, Mississippi Man" } },
            { 379, { "The Desert Rose Band", "One Step Forward" } },
            { 386, { "The Statler Brothers", "New York City" } },
            { 393, { "The Statler Brothers", "Bed of Roses" } },
            { 400, { "Asleep At The Wheel", "The Letter That Johnny Walker Read" } },
            { 407, { "Juice Newton", "Queen of Hearts" } },
            { 414, { "Hank Williams", "Hey Good Lookin'" } },
            { 421, { "Patsy Cline", "Three Cigarettes in an Ashtray" } },
            { 428, { "Eddie Rabbitt", "I Love a Rainy Night" } },
            { 435, { "Willie Nelson", "Crazy (1961 Demo)" } },
            { 442, { "Mickey Gilley", "Make the World Go Away" } },
            { 449, { "Ed Bruce", "Mammas Don't Let Your Babies Grow Up to Be Cowboys" } },
            { 456, { "Merle Haggard", "Always Wanting You" } },
            { 463, { "Whitey Shafer", "All My Ex's Live in Texas" } },
        } },
        { 3, 470, 625, { // K DST
            { 513, { "Tom Petty", "Runnin' Down a Dream" } },
            { 520, { "Heart", "Barracuda" } },
            { 527, { "Joe Cocker", "Woman to Woman" } },
            { 534, { "Rod Stewart", "Young Turks" } },
            { 541, { "David Bowie", "Somebody Up There Likes Me" } },
            { 547, { "Grand Funk Railroad", "Some Kind of Wonderful" } },
            { 554, { "Kiss", "Strutter" } },
            { 561, { "Toto", "Hold the Line" } },
            { 564, { "Creedence Clearwater Revival", "Green River" } },
            { 570, { "The Who", "Eminence Front" } },
            { 577, { "America", "A Horse with No Name" } },
            { 584, { "Foghat", "Slow Ride" } },
            { 591, { "Billy Idol", "White Wedding" } },
            { 598, { "Humble Pie", "Get Down to It" } },
            { 605, { "Eddie Money", "Two Tickets to Paradise" } },
            { 612, { "Boston", "Smokin'" } },
            { 619, { "Lynyrd Skynyrd", "Free Bird" } },
        } },
        { 4, 767, 945, { // Bounce FM
            { 827, { "Ohio Players", "Love Rollercoaster" } },
            { 834, { "George Clinton", "Loopzilla" } },
            { 841, { "Cameo", "Candy" } },
            { 848, { "The Gap Band", "You Dropped a Bomb on Me" } },
            { 855, { "Rick James", "Cold Blooded" } },
            { 862, { "Zapp", "I Can Make You Dance" } },
            { 869, { "Kool & the Gang", "Hollywood Swinging" } },
            { 876, { "Maze", "Twilight" } },
            { 883, { "Fatback Band", "Yum Yum (Gimme Some)" } },
            { 890, { "Ronnie Hudson and The Street People", "West Coast Poplock" } },
            { 897, { "Lakeside", "Fantastic Voyage" } },
            { 904, { "Dazz Band", "Let It Whip" } },
            { 911, { "The Isley Brothers", "Between The Sheets" } },
            { 918, { "MFSB feat. The Three Degrees", "Love Is The Message (Love Groove Bonus)" } },
            { 925, { "Ohio Players", "Funky Worm" } },
            { 932, { "Roy Ayers", "Running Away" } },
            { 939, { "Johnny Harris", "Odyssey (7\" Single)" } },
        } },
        { 5, 946, 1060, { // SF UR
            { 981, { "Joe Smooth feat. Anthony Thomas", "Promised Land (Club Mix)" } },
            { 986, { "808 State", "Pacific 202" } },
            { 991, { "A Guy Called Gerald", "Voodoo Ray (Original Mix)" } },
            { 996, { "Frankie Knuckles feat. Jamie Principle", "Your Love" } },
            { 1001, { "Raze", "Break 4 Love" } },
            { 1006, { "Cultural Vibe", "Ma Foom Bey (Love Chant Version)" } },
            { 1011, { "Jomanda", "Make My Body Rock (The Basic Mix)" } },
            { 1016, { "CeCe Rogers", "Someday" } },
            { 1021, { "Nightwriters", "Let The Music Use You" } },
            { 1026, { "Mr. Fingers", "Can You Feel It? (Chuck D. Mix)" } },
            { 1031, { "Marshall Jefferson", "Move Your Body" } },
            { 1036, { "Maurice", "This Is Acid (A New Dance Craze) (K & T Mix)" } },
            { 1041, { "The Todd Terry Project", "Weekend" } },
            { 1046, { "Fallout", "The Morning After (Sunrise Mix)" } },
            { 1051, { "Robert Owens", "I'll Be Your Friend (Original DEF Mix)" } },
            { 1056, { "The 28th Street Crew", "I Need A Rhythm" } },
        } },
        { 6, 1061, 1212, { // Radio Los Santos
            { 1111, { "Dr. Dre feat. Snoop Dogg + Jewell + RBX", "Fuck wit Dre Day (And Everybody's Celebratin')" } },
            { 1118, { "2Pac feat. Pogo", "I Don't Give a Fuck" } },
            { 1125, { "Dr. Dre feat. Snoop Dogg", "Nuthin' But A 'G' Thang" } },
            { 1132, { "Compton's Most Wanted", "Hood Took Me Under" } },
            { 1139, { "The D.O.C.", "It's Funky Enough" } },
            { 1146, { "N.W.A", "Alwayz Into Somethin'" } },
            { 1152, { "N.W.A", "Express Yourself" } },
            { 1158, { "Kid Frost", "La Raza" } },
            { 1164, { "Cypress Hill", "How I Could Just Kill a Man" } },
            { 1169, { "Above the Law", "Murder Rap" } },
            { 1176, { "Eazy-E", "Eazy-Er Said Than Dunn" } },
            { 1183, { "Da Lench Mob", "Guerillas in tha Mist" } },
            { 1190, { "Ice Cube", "It Was a Good Day" } },
            { 1195, { "Ice Cube feat. Das EFX", "Check Yo Self" } },
            { 1202, { "Dr. Dre feat. Snoop Dogg", "Deep Cover" } },
            { 1208, { "Too Short", "The Ghetto" } },
        } },
        { 7, 1213, 1359, { // Radio X
            { 1259, { "Faith No More", "Midlife Crisis" } },
            { 1266, { "Primal Scream", "Movin' on Up" } },
            { 1273, { "Depeche Mode", "Personal Jesus" } },
            { 1280, { "Danzig", "Mother" } },
            { 1287, { "Helmet", "Unsung" } },
            { 1294, { "Living Colour", "Cult of Personality" } },
            { 1301, { "Ozzy Osbourne", "Hellraiser" } },
            { 1308, { "Rage Against the Machine", "Killing in the Name" } },
            { 1315, { "Guns N' Roses", "Welcome to the Jungle" } },
            { 1322, { "Jane's Addiction", "Been Caught Stealing" } },
            { 1329, { "Soundgarden", "Rusty Cage" } },
            { 1336, { "L7", "Pretend We're Dead" } },
            { 1343, { "The Stone Roses", "Fools Gold" } },
            { 1350, { "Alice in Chains", "Them Bones" } },
            { 1357, { "Stone Temple Pilots", "Plush" } },
        } },
        { 8, 1360, 1489, { // CSR 103.9
            { 1399, { "Soul II Soul", "Keep On Movin'" } },
            { 1406, { "Samuelle", "So You Like What You See" } },
            { 1413, { "Ralph Tresvant", "Sensitivity" } },
            { 1420, { "En Vogue", "My Lovin' (You're Never Gonna Get It)" } },
            { 1427, { "SWV", "I'm So Into You" } },
            { 1434, { "Guy", "Groove Me" } },
            { 1441, { "Johnny Gill", "Rub You the Right Way" } },
            { 1448, { "Boyz II Men", "Motownphilly" } },
            { 1455, { "Bobby Brown", "Don't Be Cruel" } },
            { 1462, { "Aaron Hall", "Don't Be Afraid" } },
            { 1469, { "Bell Biv DeVoe", "Poison" } },
            { 1476, { "Wreckx-n-Effect", "New Jack Swing" } },
            { 1483, { "Today", "I Got the Feeling" } },
        } },
        { 9, 1490, 1650, { // K Jah West
            { 1542, { "Augustus Pablo", "King Tubby Meets Rockers Uptown" } },
            { 1549, { "Toots & The Maytals", "Funky Kingston" } },
            { 1556, { "Blood Sisters", "Ring My Bell" } },
            { 1563, { "Black Harmony", "Don't Let It Go to Your Head" } },
            { 1570, { "Dennis Brown", "Revolution" } },
            { 1577, { "I-Roy", "Sidewalk Killer" } },
            { 1584, { "Shabba Ranks", "Wicked Inna Bed" } },
            { 1591, { "Buju Banton", "Batty Rider" } },
            { 1598, { "Dillinger", "Cokane in My Brain" } },
            { 1605, { "Willi Williams", "Armagideon Time" } },
            { 1612, { "Barrington Levy", "Here I Come" } },
            { 1619, { "Black Uhuru", "Great Train Robbery" } },
            { 1625, { "Reggie Stepper", "Drum Pan Sound" } },
            { 1632, { "Toots & The Maytals", "Pressure Drop" } },
            { 1639, { "Max Romeo & The Upsetters", "Chase The Devil" } },
            { 1645, { "Pliers", "Bam Bam" } },
        } },
        { 10, 1651, 1820, { // Master Sounds 98.3
            { 1706, { "Charles Wright & the Watts 103rd Street Rhythm Band", "Express Yourself" } },
            { 1713, { "Booker T. & the MG's", "Green Onions" } },
            { 1720, { "Maceo & The Macks", "Cross The Tracks (We Better Go Back)" } },
            { 1727, { "Bobby Byrd", "Hot Pants - I'm Coming, I'm Coming, I'm Coming" } },
            { 1734, { "Lyn Collins", "Think (About It)" } },
            { 1741, { "The Blackbyrds", "Rock Creek Park" } },
            { 1748, { "Bob James", "Nautilus" } },
            { 1754, { "James Brown", "Funky President (People It's Bad)" } },
            { 1761, { "The JB's", "The Grunt" } },
            { 1768, { "The Chakachas", "Jungle Fever" } },
            { 1775, { "War", "Low Rider" } },
            { 1782, { "Maceo & The Macks", "Soul Power '74" } },
            { 1787, { "Gloria Jones", "Tainted Love" } },
            { 1790, { "Sir Joe Quarterman & Free Soul", "(I Got) So Much Trouble In My Mind" } },
            { 1796, { "Lyn Collins", "Rock Me Again And Again" } },
            { 1803, { "Bobby Byrd", "I Know You Got Soul" } },
            { 1809, { "James Brown", "The Payback" } },
            { 1814, { "Harlem Underground Band", "Smokin' Cheeba Cheeba" } },
        } },
        { 11, 1821, 1921, { // a talk station: no songs // WCTR
        } },
    };

public:

    // Artist and title of the song a track id belongs to, looked up in the songs of one
    // station only. A track streamed by another station is never that station's song, even
    // for the moment at a retune when the audio engine already names the new station but
    // still streams the old one. False for other stations' tracks, station ids and jingles
    // before the first song, unknown ids.
    static bool GetStationSongByTrackId(int stationId, int trackId, std::string& artist, std::string& title) {

        for (const SAStationTracks& station : Stations) {
            if (station.stationId != stationId) continue;

            if (trackId < station.firstTrackId || trackId > station.lastTrackId) return false;

            for (auto song = station.songs.rbegin(); song != station.songs.rend(); ++song) {
                if (song->first <= trackId) {
                    artist = song->second.first;
                    title = song->second.second;
                    return true;
                }
            }

            return false;
        }

        return false;
    }
};
