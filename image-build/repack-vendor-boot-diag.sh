#!/bin/bash
# SPDX-License-Identifier: MIT
# Repack ONLY vendor_boot.img with diagnostic console/bringup kernel args
# appended to the byte-exact stock stallion cmdline (see pack-images.sh).
#
# Why: the stock cmdline routes the kernel console to ttySAC0 (UART serial,
# not reachable on a retail unit), so a boot gives no on-screen evidence
# until the panel DRM + fbcon take over. Appending console=tty0 (last
# console= wins as primary; serial stays registered) makes the kernel log
# visible IF the panel driver probes (needs CONFIG_DRM_PANEL_GOOGLE_STALLION
# + CONFIG_FRAMEBUFFER_CONSOLE + CONFIG_DRM_FBDEV_EMULATION, all =y in
# config-stallion). clk_ignore_unused / pd_ignore_unused keep clocks and
# power domains of not-yet-probed hardware alive during early bringup;
# they narrow one silent-stall class, they do not fix display or USB.
#
# Only vendor_boot changes. boot/init_boot/vendor_kernel_boot/dtbo/userdata
# are untouched; no rootfs rewrite. Verified by byte-diff against the
# flashed vendor_boot.img: the only payload difference is the appended
# cmdline text (plus the recomputed AVB salt/hash/signature that must
# follow any content change).
set -euo pipefail
IMAGES=${1:?usage: repack-vendor-boot-diag.sh IMAGES_DIR OUT_DIR}
OUT=${2:?}
IMGTOOL=${IMGTOOL:-/tmp/tc/imgtool}

mkdir -p "$OUT"
NEWCMDLINE="$(cat "$IMAGES/vendor_cmdline.txt") console=tty0 clk_ignore_unused pd_ignore_unused"

MK="python3 $IMGTOOL/mkbootimg/mkbootimg.py"
$MK --header_version 4 --pagesize 0x800 \
   --vendor_cmdline "$NEWCMDLINE" \
   --ramdisk_type 1 --ramdisk_name '' \
   --vendor_ramdisk_fragment "$IMAGES/empty.cpio" \
   --vendor_boot "$OUT/vendor_boot.img"

# Same AVB hash-footer parameters as pack-images.sh (AOSP testkey; unlocked
# ABL accepts it, but refuses a chained partition with no footer at all).
salt=$(sha256sum "$OUT/vendor_boot.img" | cut -d' ' -f1)
python3 -I "$IMGTOOL/avb/avbtool.py" add_hash_footer --image "$OUT/vendor_boot.img" \
  --partition_name vendor_boot --partition_size 0x4000000 \
  --algorithm SHA256_RSA4096 --key "$IMGTOOL/avb/test/data/testkey_rsa4096.pem" \
  --salt "$salt" --rollback_index 1791158400 \
  --prop "com.android.build.vendor_boot.os_version:17" \
  --prop "com.android.build.vendor_boot.security_patch:2026-10-05"

sha256sum "$OUT/vendor_boot.img"

# Verify afterwards (ground truth): cmp -l against the flashed vendor_boot.img
# must show only (a) the appended cmdline bytes inside the vendor cmdline
# field (header offset 28..2075) and (b) the AVB salt/hash/signature bytes
# right after the image payload. Any other difference means the repack
# drifted; do not flash it.
