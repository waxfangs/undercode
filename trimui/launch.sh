#!/bin/sh
# UNDERCODE on the stock TrimUI system (Brick Pro). Everything it writes stays in this folder.
DIR="$(cd "$(dirname "$0")" && pwd)"
cd "$DIR" || exit 1
export LD_LIBRARY_PATH="$DIR/lib:/usr/trimui/lib:/usr/lib:$LD_LIBRARY_PATH"
export HOME="$DIR"
chmod +x ./undercode ./sound.sh 2>/dev/null
for l in undercode-log launch-log; do [ -f $l.txt ] && mv -f $l.txt $l-last-time.txt; done
# another app already knows this pad's buttons? Borrow them.
for app in WAND FOSSIL RASTER SPECIMEN SKIFF GRAFT STITCH FERRIC; do
    [ ! -f pad.cfg ] && [ -f "../$app/pad.cfg" ] && cp "../$app/pad.cfg" pad.cfg
done
# the driver for USB keyboards, if this system keeps it as a separate file
[ -d /sys/module/usbhid ] || modprobe usbhid >/dev/null 2>&1
{
    echo "=== UNDERCODE $(date)"; uname -a
    cat /proc/bus/input/devices
    ls -l /dev/input /dev/hidraw* /dev/ttyACM* /dev/ttyUSB* 2>&1
    zcat /proc/config.gz 2>/dev/null | grep -E "CONFIG_(USB_HID|HID_GENERIC|HIDRAW|USB_ACM|INPUT_EVDEV|USB_SERIAL)[= ]"
} > launch-log.txt 2>&1
# the Brick's sound was turned up and the app ended unexpectedly? Put it back.
sh ./sound.sh restore
{ echo "--- sound"; cat /proc/asound/cards; cat /sys/class/speaker/* 2>/dev/null; amixer -c 0 scontents 2>/dev/null | grep -E "^Simple|\[|Front Left:|Mono:" | head -n 120; } >> launch-log.txt 2>&1
trap 'sh ./sound.sh restore; sync; exit' INT TERM HUP
./undercode >> launch-log.txt 2>&1
code=$?
sh ./sound.sh restore
echo "=== exit $code" >> launch-log.txt
dmesg 2>/dev/null | grep -iE "usb|hid|input" | tail -n 60 >> launch-log.txt
sync
