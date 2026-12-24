# UNDERCODE, notes for whoever works on this next

What the owner wants: minimal, beautiful and strange, its own creature, albino. A waiting screen; then the scan and a little about it;
then falling into the lines, cracks, holes and towers and playing them. A tone far out, a granulator deep down, one continuous change.
Pieces carved out as clean samples. No clutter. Straight to the Brick, no computer version.

| File | What it does |
|---|---|
| world.c | the place: one height for every point, from the code. Also cuts the ground into squares of 64 x 64, made when seen |
| fly.c | the eye: columns filled from the bottom up, near to far. `lens` is the whole look of falling. Pink light |
| voice.c | tone (the line across the screen as a wave) and grains (cut from `voice_mother`, the code struck like bells) |
| play.c | the sound card. From WAND: read its comments before touching the outputs |
| sliver.c | carved pieces: WAV, picture, the way back |
| codes.c | own scans, then WAND's vault next door (read only) |
| main.c | the buttons, the screens, the background worker (mother and carving) |
| the rest | from WAND, unchanged but for names |

- `make brick` builds with TrimUI's own toolchain and SDK (github.com/trimui/toolchain_sdk_smartpro, release 20231018), unpacked in KIT/tc and KIT/sdk.
- `make rehearse && sh test/rehearsal/go.sh /tmp/stage` runs the whole app with everything pretended; script.txt is the plot.
- The world must not change once people have slivers: the way back leads to a place. Only add below what's there.
- Sizes: a barcode is 100 x 58, a QR code 66 x 66, z 0..1 is 132 to about 2 across the screen.
- `screen:` lines in undercode-log.txt say how fast it draws. Over 22 ms for the ground it draws every second column while moving.

0.1.0: the first. Not yet on a real Brick.
0.1.1: Y deep down keeps the last minute played; the shelf no longer loses the clouds.
