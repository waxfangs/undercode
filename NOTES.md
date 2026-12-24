# UNDERCODE, notes for whoever works on this next

What the owner wants: minimal, beautiful and strange, its own creature, albino. A waiting screen; then the scan and a little about it;
then falling into the lines, cracks, holes and towers and playing them. A tone far out, a granulator deep down, one continuous change.
Pieces carved out as clean samples. No clutter. Straight to the Brick, no computer version.

| File | What it does |
|---|---|
| world.c | the place: one height for every point, from the code. Also cuts the ground into squares of 64 x 64, made when seen |
| fly.c | the eye: columns filled from the bottom up, near to far. `lens` is the whole look of falling. Pink light |
| voice.c | cold air for flying; `voice_scan` turns one patch into a loop: tone and grains from the ground, plus the six kinds of life in `life`, then the knobs in `bend`. All cut from `voice_mother`, the code struck like bells |
| species.c | the thirteen species, planets (`planet_of`), reading the land as a score (`read_land`). Each `sing_*` fills a ring as long as the loop; what never stops uses `seam` |
| play.c | the sound card. From WAND: read its comments before touching the outputs |
| sliver.c | the hold: WAV, picture, the way back |
| voyage.c | bringing it home: folder, voyage.wav, card.png. Nothing in the hold is touched until the rest is on the card |
| codes.c | own scans, then WAND's vault next door (read only) |
| main.c | the buttons, the screens, the background worker (mother and scans) |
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
0.3.0: first person, a window and a console; the ground is ink and paper under a black sky; the beam comes from under us; the light settles on life when let go, lies on the real height of the ground (`patch_rest`); time and loop are knobs, so scanning needs only the sticks, A, X, B. `print_at` in world.c is colour only: heights must stay as they are.
0.3.0 on the real Brick: loved, but everything sounded the same, being cut from one mother sound.
0.4.0: species.c. `voice_scan` picks who sings: the sign of life in the light, else who's at home in that region; X (roll) steps through all of them. The old grains live on as S_DUST. The look of 96 scans, old against new, was measured: about twice as far apart. No one with ears has judged them yet except the owner.
0.4.0: the owner loves the sounds in the reel and wants the sound engine to be the biggest focus. An audit (60 planets, 480 scans) showed planets were hardly further apart than places on one planet, motion did nothing for choir, aurora and storm, strings were samey, machine was all bass.
0.5.0: laws (`planet_law`), gravity (`pull`), four species a planet with one that rules, six ways to play strings, five machine kits, motion works for all. Weakest now: choir and storm vary least from planet to planet.
