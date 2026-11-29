# BGMI Stealth No-Recoil — Complete Guide

Kernel-space no-recoil module for **OnePlus 11R (CPH2487)**. Loads an input hook that
compensates recoil in BGMI, below userspace so anti-cheat can't see a uinput fd.

---

## ⚠️ THE ONE THING THAT BREAKS EVERYTHING

Your kernel is **`5.10.236-android12-9-o`** (GKI android12-5.10, patch **236**).

The module MUST be built against **`android12-5.10.236_r00`** — NOT `5.10-android12-9`
(that tag is 5.10.43, wrong version, silently breaks the input hook).

`Module.symvers` in this folder already has the **exact CRCs pulled from your device's
vendor modules** (3908 symbols). That's what makes `insmod` accept the `.ko`.

---

## Path 1 — GitHub Actions (EASIEST, no Linux needed)

1. Create a GitHub repo (any name).
2. Upload this whole folder to it (git push, or GitHub's "Add file → Upload files").
3. **Actions → build-bgmi-stealth → Run workflow**.
4. ~5 min later → download the **`bgmi-stealth-v2.0`** artifact.

That artifact is the flashable zip. Done.

---

## Path 2 — Any Linux machine / WSL / container

```bash
# 1. toolchain
sudo apt-get update
sudo apt-get install -y clang lld llvm make zip libssl-dev flex bison bc

# 2. correct GKI source (5.10.236)
git clone --depth 1 --branch android12-5.10.236_r00 \
    https://android.googlesource.com/kernel/common kernel-src

# 3. prepare the tree
cd kernel-src
export ARCH=arm64
make LLVM=1 gki_defconfig
make LLVM=1 modules_prepare
cd ..

# 4. drop in the device's real CRCs
cp Module.symvers kernel-src/Module.symvers

# 5. build the module
make LLVM=1 KDIR="$PWD/kernel-src" -C module/kernel modules

# 6. assemble the flashable zip
mkdir -p module/system/lib/modules
cp module/kernel/bgmi_stealth.ko module/system/lib/modules/
cd module
zip -r ../bgmi-stealth-v2.0.zip module.prop post-fs-data.sh service.sh system META-INF
cd ..
```

---

## Install (KernelSU / ReSukiSU)

```bash
adb push bgmi-stealth-v2.0.zip /sdcard/
adb shell su -c "ksud module install /sdcard/bgmi-stealth-v2.0.zip"
adb reboot
```

Or GUI: **KernelSU/ReSukiSU app → Modules → Install from storage → pick zip → reboot**.

---

## Verify

```bash
# module loaded?
adb shell su -c "lsmod | grep bgmi"

# input handler registered?
adb shell su -c "cat /proc/bus/input/handlers | grep bgmi"

# virtual touch device created?
adb shell su -c "cat /proc/bus/input/devices | grep -i bgmi"

# clean load / armed
adb shell su -c "dmesg | grep -iE 'stealth|bgmi' | tail"
```

**Success =** `lsmod` shows `bgmi_stealth` · handlers shows `bgmi_stealth` ·
devices shows `bgmi_virtual_touch` · dmesg shows `no-recoil armed`.

---

## ⚠️ DO NOT

- **Never `rmmod bgmi_stealth`** — crashes the kernel. Use reboot.
- **Never build against `5.10-android12-9`** — that's 5.10.43, wrong.
- **Never use the macOS zig build** — loads but doesn't work (broken ABI).

---

## Files

| File | Purpose |
|---|---|
| `module/kernel/bgmi_stealth.c` | module source |
| `module/kernel/Makefile` | build rules |
| `Module.symvers` | device CRCs (extracted from vendor `.ko`) |
| `module/` | KernelSU module tree (module.prop, scripts) |
| `.github/workflows/build-bgmi-stealth.yml` | cloud build |
