#!/system/bin/sh
# service.sh — late bind, in case post-fs raced the filesystem mount
MODDIR=${0%/*}
KO="$MODDIR/system/lib/modules/bgmi_stealth.ko"

until [ -f "$KO" ]; do sleep 1; done
insmod "$KO" 2>/dev/null
