#!/bin/bash
# SPDX-License-Identifier: MIT
# Pack Nura android-v4 boot images for Pixel 10a (stallion).
# All load-bearing values verified against stallion-cp3a.261005.005
# (factory zip, dl.google.com; members CRC32-verified; vbmeta parsed with
# AOSP avbtool). See AUDIT-donor-carryover.md and IMAGES-MANIFEST.md.
#
# Gates: this script packs only. Flashing requires fastboot getvar all on
# the real unit first (device build may be NEWER than CP3A - san's unit
# reports baseband g5400i-260818-261007-B-16536938, newer than the factory
# zip's g5400i-260604-260807-B-16035863).
set -euo pipefail
KERNEL_OUT=${1:?usage: pack-images.sh KERNEL_OUT ROOTFS INITRAMFS OUT_DIR}
ROOTFS=${2:?}; INITRAMFS=${3:?}; OUT=${4:?}
IMGTOOL=${IMGTOOL:-/tmp/tc/imgtool}

OS_VERSION=17.0.0        # AVB prop com.android.build.*.os_version -> 17
OS_PATCH=2026-10-05      # CP3A.261005.005
ROLLBACK=1791158400      # stock vbmeta rollback index (2026-10-01)
PAGESIZE=0x800           # stallion MP vendor pagesize (verified)
DTBO_ID=0x61306          # MP board id (verified in factory dtbo + unit "MP1.0")
DTBO_REV=0x10000

mkdir -p "$OUT"
# empty generic ramdisk (init_boot): TRAILER-only newc archive
python3 - "$OUT/empty.cpio" <<'PY'
import sys
def rec(name, data=b""):
    h = b"070701" + b"".join(f"{v:08x}".encode() for v in [0,0,0o100644,0,0,1,len(data),0,0,0,0,len(name)+1,0])
    pad = (4 - (len(h)+len(name)+1) % 4) % 4
    return h + name.encode() + b"\0" + b"\0"*pad + data + b"\0"*((4-len(data)%4)%4)
out = rec("TRAILER!!!"); out += b"\0" * ((512 - len(out)%512) % 512)
open(sys.argv[1],"wb").write(out)
PY

# vendor cmdline: byte-exact from the stock vendor_boot header (offset 28,
# 2048 bytes, NUL-terminated) - extracted by extract-stock-members.py, not typed
cp vendor_cmdline.txt "$OUT/"   # produced by extract-stock-members.py
cp "$KERNEL_OUT/arch/arm64/boot/Image" "$OUT/Image.raw"
cp "$KERNEL_OUT/arch/arm64/boot/dts/exynos/google/zumapro-stallion.dtb" "$OUT/dtb.img"
cp "$INITRAMFS" "$OUT/initramfs.cpio.gz"

dtc -q -@ -I dts -O dtb -o "$OUT/stallion-mp.dtbo" stallion-mp-overlay.dts
python3 "$IMGTOOL/libufdt/utils/src/mkdtboimg.py" create "$OUT/dtbo.img" \
  --page_size=4096 --id=$DTBO_ID --rev=$DTBO_REV "$OUT/stallion-mp.dtbo"

MK="python3 $IMGTOOL/mkbootimg/mkbootimg.py"
$MK --header_version 4 --kernel "$OUT/Image.raw" --cmdline '' --output "$OUT/boot.img"
$MK --header_version 4 --ramdisk "$OUT/empty.cpio" \
   --os_version $OS_VERSION --os_patch_level $OS_PATCH --output "$OUT/init_boot.img"
$MK --header_version 4 --pagesize $PAGESIZE \
   --vendor_cmdline "$(cat "$OUT/vendor_cmdline.txt")" \
   --ramdisk_type 1 --ramdisk_name '' \
   --vendor_ramdisk_fragment "$OUT/empty.cpio" --vendor_boot "$OUT/vendor_boot.img"
$MK --header_version 4 --pagesize $PAGESIZE --vendor_cmdline '' \
   --dtb "$OUT/dtb.img" --ramdisk_type 1 --ramdisk_name '' \
   --vendor_ramdisk_fragment "$OUT/initramfs.cpio.gz" \
   --vendor_boot "$OUT/vendor_kernel_boot.img"

# AVB hash footers (AOSP testkey; Pixel ABL accepts with unlocked bootloader,
# refuses a chained partition with no footer). Sizes = stock partition sizes.
for spec in boot:0x4000000 init_boot:0x800000 vendor_boot:0x4000000 vendor_kernel_boot:0x4000000; do
  name=${spec%%:*}; size=$((${spec#*:}))
  salt=$(sha256sum "$OUT/$name.img" | cut -d' ' -f1)
  python3 -I "$IMGTOOL/avb/avbtool.py" add_hash_footer --image "$OUT/$name.img" \
    --partition_name "$name" --partition_size "$size" \
    --algorithm SHA256_RSA4096 --key "$IMGTOOL/avb/test/data/testkey_rsa4096.pem" \
    --salt "$salt" --rollback_index $ROLLBACK \
    --prop "com.android.build.$name.os_version:${OS_VERSION%%.*}" \
    --prop "com.android.build.$name.security_patch:$OS_PATCH"
done
sha256sum "$OUT"/*.img
