#!/bin/bash
# SPDX-License-Identifier: MIT
# Builds the stallion first-boot rescue initramfs (Milestone 1). This is
# a bring-up rescue image, NOT the pmaports initramfs: static busybox +
# an init that keeps all storage read-only, offers a USB NCM network +
# ACM serial console (1d6b:0104, the komodo M1 values), and on setup
# failure trips the kernel panic. Only the panic is implemented:
# reboot timing relies on the panic=10 our experimental vendor
# cmdline/DT bootargs add (absent from san's stock unit cmdline) and
# bootloader slot fallback is an unverified assumption; not a
# guaranteed recovery path.
#
#   STALLION_WORK=... scripts/build-initramfs.sh [busybox-path]
#
# Output: $STALLION_WORK/build/initramfs/initramfs.cpio.lz4, plus
# initramfs.BUILDINFO recording the busybox source and hash.
set -euo pipefail

: "${STALLION_WORK:?set STALLION_WORK to your private work directory}"
REPO=$(cd "$(dirname "$0")/.." && pwd -P)
BUSYBOX=${1:-/nix/store/8gd8f0m8q19gm2vkrn3y2b2qxzlbv48c-busybox-aarch64-unknown-linux-gnu-1.37.0/bin/busybox}
OUT_DIR=$STALLION_WORK/build/initramfs
mkdir -p "$OUT_DIR"
WORK=$(mktemp -d)
trap 'rm -rf "$WORK"' EXIT

file "$BUSYBOX" | grep -q "ELF 64-bit.*aarch64.*statically linked" \
  || { echo "error: $BUSYBOX no es un busybox aarch64 estatico" >&2; exit 1; }

mkdir -p "$WORK/bin"
cp "$BUSYBOX" "$WORK/bin/busybox"
chmod 755 "$WORK/bin/busybox"
cp "$REPO/device/stallion-rescue-init" "$WORK/init"
chmod 755 "$WORK/init"

# reproducible cpio: fixed mtimes
find "$WORK" -exec touch -h -d "@${SOURCE_DATE_EPOCH:-1795915475}" {} +
(cd "$WORK" && find . -print0 | LC_ALL=C sort -z | cpio --null -o -H newc --quiet) \
  | lz4 -l -9 -q > "$OUT_DIR/initramfs.cpio.lz4"

{
  echo "busybox: $BUSYBOX"
  echo "busybox.sha256: $(sha256sum "$BUSYBOX" | cut -d' ' -f1)"
  echo "init: device/stallion-rescue-init (repo)"
  echo "initramfs.cpio.lz4.sha256: $(sha256sum "$OUT_DIR/initramfs.cpio.lz4" | cut -d' ' -f1)"
  echo "note: bring-up rescue initramfs, NOT the pmaports initramfs"
} > "$OUT_DIR/initramfs.BUILDINFO"
ls -l "$OUT_DIR/initramfs.cpio.lz4"
