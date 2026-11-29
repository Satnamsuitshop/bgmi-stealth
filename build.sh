#!/usr/bin/env bash
# build.sh — cross-compile bgmi_stealth.ko and assemble the flashable zip
set -euo pipefail

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
KDIR="${KDIR:-$1}"
CROSS="${CROSS:-aarch64-linux-gnu-}"
ARCH="${ARCH:-arm64}"

if [ -z "${KDIR:-}" ]; then
    echo "usage: $0 /path/to/kernel/source  [cross-prefix]"
    echo "  e.g. $0 ../android_kernel_oneplus_sm8475 aarch64-linux-gnu-"
    exit 1
fi

echo "==> building bgmi_stealth.ko against ${KDIR}"
make ARCH="${ARCH}" CROSS_COMPILE="${CROSS}" KDIR="${KDIR}" -C "${HERE}/kernel"

KO="${HERE}/kernel/bgmi_stealth.ko"
if [ ! -f "$KO" ]; then
    echo "ERROR: no ${KO} produced" >&2
    exit 1
fi

if ! head -c4 "$KO" | grep -q $'\x7fELF'; then
    echo "ERROR: ${KO} is not an ELF object" >&2
    exit 1
fi

echo "==> staging .ko into module tree"
mkdir -p "${HERE}/module/system/lib/modules"
cp "$KO" "${HERE}/module/system/lib/modules/bgmi_stealth.ko"

OUT="${HERE}/bgmi-stealth-v2.0.zip"
rm -f "$OUT"
echo "==> assembling ${OUT}"
cd "${HERE}/module"
zip -r "$OUT" module.prop post-fs-data.sh service.sh system META-INF
cd "$HERE"

echo ""
echo "DONE -> ${OUT}"
echo "flash:"
echo "  adb push bgmi-stealth-v2.0.zip /sdcard/"
echo '  adb shell su -c "ksud module install /sdcard/bgmi-stealth-v2.0.zip"'
echo "  adb reboot"
