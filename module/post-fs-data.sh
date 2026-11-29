#!/system/bin/sh
# post-fs-data.sh — insmod before the game's anti-cheat fully arms
MODDIR=${0%/*}
KO="$MODDIR/system/lib/modules/bgmi_stealth.ko"

if [ -f "$KO" ]; then
    insmod "$KO" 2>/dev/null
    if [ $? -ne 0 ]; then
        insmod "$MODDIR/bgmi_stealth.ko" 2>/dev/null
    fi
fi
