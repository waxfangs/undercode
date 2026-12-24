#!/bin/sh
# The Brick's own sound, for UNDERCODE.   sound.sh speaker | phones | both | restore
# The chip's volume sits at 0 until something raises it, and the speaker has a switch of its own.
# Everything it changes is written down first in .sound-was, and put back when the app closes.
cd "$(dirname "$0")" || exit 1
WAS=.sound-was
MUTE="${SPEAKER_MUTE:-/sys/class/speaker/mute}"
CARD=$(sed -n 's/^ *\([0-9]*\) \[audiocodec.*/\1/p' "${CARDS:-/proc/asound/cards}" 2>/dev/null | head -n 1)
CARD=${CARD:-0}
has() { command -v amixer >/dev/null 2>&1; }
note() { grep -q "^$1|" $WAS 2>/dev/null || echo "$1|$2" >> $WAS; }

if [ "$1" = restore ]; then
    [ -f $WAS ] || exit 0
    while IFS='|' read -r what v; do
        if [ "$what" = mute ]; then echo "$v" > "$MUTE" 2>/dev/null
        elif has; then amixer -q -c "$CARD" sset "$what" "$v" >/dev/null 2>&1; fi
    done < $WAS
    rm -f $WAS
    exit 0
fi

switch() {   # a switch this chip may or may not have
    s=$(amixer -c "$CARD" sget "$1" 2>/dev/null | sed -n 's/.*\[\(on\|off\)\].*/\1/p' | head -n 1)
    [ -z "$s" ] || [ "$s" = "$2" ] || { note "$1" "$s"; amixer -q -c "$CARD" sset "$1" "$2" >/dev/null 2>&1; echo "sound: $1 was $s, now $2"; }
}
if has; then
    for name in 'DAC volume' 'DAC Volume'; do
        v=$(amixer -c "$CARD" sget "$name" 2>/dev/null | sed -n 's/.*Front Left:[^0-9]*\([0-9][0-9]*\).*/\1/p;s/.*Mono:[^0-9]*\([0-9][0-9]*\).*/\1/p' | head -n 1)
        [ -n "$v" ] && [ "$v" -lt 120 ] && { note "$name" "$v"; amixer -q -c "$CARD" sset "$name" 160 >/dev/null 2>&1; echo "sound: $name was $v, now 160"; }
    done
    case "$1" in
        speaker) switch SPK on; switch Speaker on; switch LINEOUTL on; switch LINEOUTR on ;;
        phones)  switch HPOUT on; switch Headphone on; switch SPK off; switch Speaker off ;;
        both)    switch HPOUT on; switch Headphone on ;;       # the jack can't be seen: leave the speaker as the system has it
    esac
fi
if [ -w "$MUTE" ]; then
    m=$(cat "$MUTE" 2>/dev/null)
    case "$1" in speaker) to=0 ;; phones) to=1 ;; *) to=$m ;; esac
    [ "$m" = "$to" ] || { note mute "$m"; echo "$to" > "$MUTE"; echo "sound: speaker mute was $m, now $to"; }
fi
exit 0
