#!/bin/sh
# sets a stage in a folder and runs the whole app on it: go.sh /tmp/stage [script]. Every "shot" is a picture there, heard.f32 is the sound
D="$1"; H="$(cd "$(dirname "$0")/../.." && pwd)"
rm -rf "$D"; mkdir -p "$D/app" "$D/WAND" "$D/in" "$D/root/proc/asound/card0/pcm0p" "$D/root/proc/asound/card1/pcm0p"
cd "$D/app" || exit 1
cp "${2:-$H/test/rehearsal/script.txt}" script.txt; cp "$H/trimui/sound.sh" .
printf '1\t2026-12-24\t-\t9780306406157\n2\t2026-12-24\t*\tHELLO MOSS\n3\t2026-12-24\t-\t4006381333931\n' > ../WAND/scans.txt
printf '4006381333931\tStabilo Boss Highlighter\tOpen Food Facts\t\n' > ../WAND/names.txt
WAND_INPUT="$D/in" WAND_ROOT="$D/root" "$H/rehearse"
