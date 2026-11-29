# Nura Pixel 10a image set - manifest and install gates (PRIVATE)

Built 2026-11-29 by Instinct. NOT verified to boot. No charging support
(both charger nodes disabled by policy; no charging claims). Phosh UI is
package-complete (phosh 0.55.0-r2 + phoc + greetd) but NOT runtime-verified
(no full-system emulation available; first boot on the device is the first
real UI test).

## Contents
- boot.img / init_boot.img / vendor_boot.img / vendor_kernel_boot.img /
  dtbo.img - android-v4 images, AVB hash footers (AOSP testkey), sha256 in
  SHA256SUMS.txt
- rootfs.img - 3.2GB sparse ext4, label pmOS_root (flash to userdata)

## Verified source values (stallion-cp3a.261005.005 factory zip)
- Android 17, patch 2026-10-05, rollback index 1791158400
- board: stallion; bootloader req: stallion-17.0-15819938; baseband req:
  g5400i-260604-260807-B-16035863
- dtbo board_id 0x61306 rev 0x10000 (MP1.0 - matches the unit's report)
- vendor cmdline: byte-exact from stock vendor_boot header

## Login
- user "pmos", password = the SM-T515 tablet password (same one)

## MANDATORY before any write
1. `fastboot getvar all` on the unit. The unit reports baseband
   g5400i-260818-261007-B-16536938, NEWER than this image set's source
   build - reconcile bootloader version, build and rollback indices first.
2. Extract vendor-partition firmware (WiFi/BT BCM4383 NVRAM/clm, etc.)
   BEFORE anything that could modify the vendor partition. These images
   touch only boot slots + userdata, but keep this order.
3. Unlocking wipes userdata - backup done (confirmed by san 2026-11-29).

## Install sequence (after gates pass)
fastboot flash boot boot.img
fastboot flash init_boot init_boot.img
fastboot flash vendor_boot vendor_boot.img
fastboot flash vendor_kernel_boot vendor_kernel_boot.img
fastboot flash dtbo dtbo.img
# userdata: fastboot flash userdata rootfs.img (sparse) OR
#   fastboot erase userdata + mkfs.ext4/push via recovery
fastboot reboot

## Recovery
Stock restore: stallion-cp3a.261005.005 factory zip (dl.google.com),
flash-all after relock-state decision. The unit's newer build may require
the matching newer factory image - check Google's listing at restore time.
