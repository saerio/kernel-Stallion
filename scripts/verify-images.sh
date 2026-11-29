#!/bin/bash
# SPDX-License-Identifier: MIT
# Offline verification of the slot-B images built by scripts/mkimages.sh.
# Never touches a device and downloads nothing. Uses the same pinned
# toolchain as mkimages.sh (mkbootimg/mkdtboimg/avbtool on PATH).
#
#   STALLION_WORK=... scripts/verify-images.sh
#
# Checks, per image: hash footer verifies against the AOSP testkey,
# rollback index is the (UNVERIFIED) stock-CP4A.261105.040.A1 value,
# partition size is the layout's, and the file matches SHA256SUMS.
# Also checks the release gate: BUILDINFO must carry the
# "UNVERIFIED ... (NOT FOR FLASH)" line whenever the AVB values were
# not taken from the stock vbmeta of the installed build.
set -euo pipefail

: "${STALLION_WORK:?set STALLION_WORK to your private work directory}"
IMG_DIR=${STALLION_IMG_DIR:-$STALLION_WORK/build/images}
AVB_KEY=${STALLION_AVB_KEY:-$STALLION_WORK/downloads/avb/testkey_rsa4096.pem}
ROLLBACK_EXPECT=1793836800
die() { printf 'verify: FAIL: %s\n' "$*" >&2; exit 1; }
ok() { printf 'verify: ok: %s\n' "$*"; }

[ -d "$IMG_DIR" ] || die "$IMG_DIR no existe"
[ -f "$IMG_DIR/BUILDINFO" ] || die "falta BUILDINFO"
grep -q "NOT FOR FLASH" "$IMG_DIR/BUILDINFO" \
  || die "BUILDINFO no lleva la marca UNVERIFIED (NOT FOR FLASH)"
ok "release gate: BUILDINFO marca UNVERIFIED (NOT FOR FLASH)"

[ -f "$IMG_DIR/SHA256SUMS" ] || die "falta SHA256SUMS"
(cd "$IMG_DIR" && sha256sum -c SHA256SUMS >/dev/null) || die "SHA256SUMS no cuadra"
ok "SHA256SUMS cuadra"


declare -A PART_SIZE=(
  [boot]=67108864 [init_boot]=8388608 [vendor_boot]=67108864
  [vendor_kernel_boot]=67108864 [dtbo]=16777216
)
found=0
for img in "$IMG_DIR"/*.img; do
  name=$(basename "$img" .img)
  [ "$name" = dtb ] && { ok "dtb.img (sin pie AVB, va dentro de vendor_kernel_boot)"; continue; }
  size=${PART_SIZE[$name]:-}
  [ -n "$size" ] || die "imagen desconocida: $name.img"
  [ "$(stat -c %s "$img")" -eq "$size" ] || die "$name.img no mide $size"
  info=$(avbtool info_image --image "$img")
  echo "$info" | grep -q "Algorithm: *SHA256_RSA4096" || die "$name: algoritmo inesperado"
  echo "$info" | grep -q "Rollback Index: *$ROLLBACK_EXPECT" \
    || die "$name: rollback index distinto de $ROLLBACK_EXPECT"
  avbtool verify_image --image "$img" --key "$AVB_KEY" >/dev/null \
    || die "$name: verify_image falla (hash o firma)"
  ok "$name.img: pie AVB verificado, rollback $ROLLBACK_EXPECT, $size bytes"
  found=$((found + 1))
done
[ "$found" -ge 4 ] || die "solo $found imagenes con pie AVB (minimo boot/init_boot/vendor_boot/dtbo)"
if [ ! -f "$IMG_DIR/vendor_kernel_boot.img" ]; then
  ok "vendor_kernel_boot.img omitido (sin initramfs), como documenta mkimages.sh"
fi
printf 'verify: PASS (%d imagenes verificadas, NINGUNA APTA PARA FLASH)\n' "$found"
