# UNDERCODE, notes for whoever works on this next

What the owner wants: minimal, beautiful and strange, its own creature, albino. A waiting screen; then the scan and a little about it;
then falling into the lines, cracks, holes and towers and playing them. A tone far out, a granulator deep down, one continuous change.
Pieces carved out as clean samples. No clutter. Straight to the Brick, no computer version.

| File | What it does |
|---|---|
| world.c | the place: one height for every point, from the code. Also cuts the ground into squares of 64 x 64, made when seen |
| fly.c | the eye: columns filled from the bottom up, near to far. `lens` is the whole look of falling. Pink light |
| sky.c | the law, painted as a sky: once, when you land. After that `sky_rows` in fly.c only slides it by |
| voice.c | cold air for flying; `voice_scan` turns one patch into a loop: who sings here (`land_lean`, or the pink light), then the law, the planet's body (`planet_body`), its echo, and last the knobs in `bend`. The second voice sings on its own thread (`part_sing`) |
| moods.c | the twelve moods: which one a code gets, the marks on its ground, its light, greys and haze. Sky pictures per mood are in sky.c (`of_mood`), the sound of a mood is the `FEEL` table in species.c |
| species.c | the nineteen kinds of sound, and planets (`planet_of`): a mood's `FEEL` gives scale, echo, speed, grit, silence, material, law and a family of 3 to 5, the last one rare. Reads the land as a score (`read_land`). Each `sing_*` fills a ring as long as the loop; what never stops uses `seam`. In a singer `c->ins` is the instrument (fixed per planet), `c->r` the arrangement (new each spot and take): keep them apart, or a planet loses its vibe |
| play.c | the sound card. From WAND: read its comments before touching the outputs |
| sliver.c | the hold: WAV, picture, the way back |
| voyage.c | bringing it home: folder, voyage.wav, card.png. Nothing in the hold is touched until the rest is on the card |
| codes.c | own scans, then WAND's vault next door (read only) |
| main.c | the buttons, the screens, the background worker (mother and scans) |
| test/probe.c, measure.py, drawbench.c | measuring sticks, not in the app: scans of many planets, how far apart they are, how long the ground and a frame take |
| the rest | from WAND, unchanged but for names |

- `make brick` builds with TrimUI's own toolchain and SDK (github.com/trimui/toolchain_sdk_smartpro, release 20231018), unpacked in KIT/tc and KIT/sdk.
- `make rehearse && sh test/rehearsal/go.sh /tmp/stage` runs the whole app with everything pretended; script.txt is the plot.
- The world must not change once people have slivers: the way back leads to a place. Only add below what's there.
- Sizes: a barcode is 100 x 58, a QR code 66 x 66, z 0..1 is 132 to about 2 across the screen.
- `screen:` lines in undercode-log.txt say how fast it draws. Over 22 ms for the ground it draws every second column while moving.

0.1.0: the first. Not yet on a real Brick.
0.1.1: Y deep down keeps the last minute played; the shelf no longer loses the clouds.
0.1.1 was tried on the real Brick and works. What the owner said about it: too noisy while moving, couldn't tell which sound belonged to the place.
0.2.0: flying is silent but for cold air. A stops the ship and scans one patch; only that patch sounds. Clouds, the edge carving and the live tape are gone.
What they want: quiet, echoey and cold while flying; plenty of places to find on every code; focus on a spot, make the sound, bend it to taste, then take it aboard; bring everything home in a creative but simple way.
0.2.0 on the real Brick: loved, but seeing the ship was disorienting and it was a wash of white.
0.3.0: first person, a window and a console; the ground is ink and paper under a black sky; the beam comes from under us; the light settles on life when let go (gone since 0.7.0), lies on the real height of the ground (`patch_rest`); time and loop are knobs, so scanning needs only the sticks, A, X, B. `print_at` in world.c is colour only: heights must stay as they are.
0.3.0 on the real Brick: loved, but everything sounded the same, being cut from one mother sound.
0.4.0: species.c. `voice_scan` picks who sings: the sign of life in the light, else who's at home in that region; X (roll) steps through all of them (since 0.7.0 only through the family). The old grains live on as S_DUST. The look of 96 scans, old against new, was measured: about twice as far apart. No one with ears has judged them yet except the owner.
0.4.0: the owner loves the sounds in the reel and wants the sound engine to be the biggest focus. An audit (60 planets, 480 scans) showed planets were hardly further apart than places on one planet, motion did nothing for choir, aurora and storm, strings were samey, machine was all bass.
0.5.0: laws (`planet_law`), gravity (`pull`), four species a planet with one that rules, six ways to play strings, five machine kits, motion works for all. Weakest now: choir and storm vary least from planet to planet.
0.5.0: the owner: "things feel great", wants to get lost; more sounds, more planets, more chance, but super smooth on the Pro.
0.6.0: six new species, six new laws (18), a second law on some planets, X can bring a foreign law; choir and storm have six ways each. The law is the sky. Land, heights and the old voices untouched. To pay for it: the land stops where the haze is total, the window frame is worked out once (`frame_`), the worker runs at nice 5. On the same trip the new one does about 12% less work a frame than 0.5.0 (on a PC). The log now says how long each scan took.
Rule from here on: time the rehearsal before and after (build it with -O3, no sanitizers). If it's slower, it doesn't ship.
0.6.1: 0.6.0 had thrown nearly every known planet new dice; now the old throws are as in 0.5.0 (63% of planets keep law, ruler and their three main species) and the newcomers come from a second set. Not yet on a real Brick.
0.6.1: the owner: any planet can make any sound, so the barcode doesn't matter. And scanning is awkward to steer.
0.7.0: the code picks a mood (moods.c), and the mood sets sound and look together. A planet only ever plays its own family; pink lights are special moments from it, X is the next take, Y goes back one. No strangers, no second or foreign laws. The light never moves by itself any more. Heights, and where the pink lights are, are bit for bit as in 0.6.1; known planets do sound different, on purpose.
Measured with test/probe.c and measure.py, 48 planets x 8 spots, four sets of codes: two planets are 2.0 to 2.2 times as far apart as two spots on one planet (0.6.1: 1.13 to 1.15). The price: about 1 spot in 8 has a near twin on its planet (0.6.1: 1 to 3 in 100). If it's ever retuned, watch both numbers.
Speed on a PC against 0.6.1: scans, ground and frames the same or a little faster. With a single core scans were about 9% slower: the second voice needs its thread. Not timed on a real Brick yet.
Also fixed: a chanting choir on a loop under a third of a second read outside its notes.
0.7.0 on the reel: the owner loves it. 0.7.1: the D-pad goes the way the dashboard looks: left/right picks a knob, up/down turns it (it was the other way round, and awkward).
NEXT, agreed with the owner, not built: (1) RIDE: SELECT while listening takes the loop along while flying, unsaved; B lets go, A keeps, a new scan replaces; otherwise flying stays quiet. (2) a HERMIT, one per planet, bald and bearded, wanders the white tops, stops at edges, leans on his staff, looks out. (3) ROBOT colonies on the dark floor, in lines around the towers, some carrying stripes; they scatter from the light and come back; the code decides how many, what shape, how busy. Silent in flight, faintly heard when scanned.
Their look is settled ("perfect"): docs/who-lives-there.png, recipe in docs/who-lives-there.py. Made of the land: same dots and grain, no outlines, no clean white (the first, cartoon version stood out too much). Hermit = ink on the white, robots = almost floor-coloured with one small light. Greys and haze follow the mood; walls must hide them.
