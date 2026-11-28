# Boot-image / partition layout: tegu (Pixel 9a) vs stallion (Pixel 10a)

Scope: build-declared layout from factory-archive metadata + the LineageOS
zumapro BoardConfig (which mirrors stock). NOT verified: the actual GPT on a
retail unit, per-unit sizes, bootloader unlockability, rollback state.

## Declared layout: SAME for both devices

Both devices share `device/google/zumapro` `BoardConfig-common.mk`
(`https://github.com/LineageOS/android_device_google_zumapro`,
branch lineage-24.0); neither device's LineageOS makefile overrides these:

| Item | Value (both) |
| --- | --- |
| Slot scheme | A/B (AB_OTA_UPDATER) |
| boot | 64 MiB (0x04000000), boot header v4, chained to vbmeta |
| init_boot | 8 MiB (0x800000), chained vbmeta location 4 |
| vendor_boot | 64 MiB (0x04000000) |
| vendor_kernel_boot | 64 MiB (0x04000000) |
| dtbo | 16 MiB (0x01000000) |
| pvmfw | 1 MiB (0x00100000) |
| vbmeta | + chained vbmeta_system, vbmeta_vendor |
| super | 8,531,214,336 bytes (dynamic partitions incl. system_dlkm) |
| userdata (Lineage value) | 11,796,480,000 bytes — stock may differ |
| Kernel style | GKI (BOARD_USES_GENERIC_KERNEL_IMAGE) |
| Page size | 16K-capable build system; our Nura build is 4K (`CONFIG_ARM64_4K_PAGES=y`); stock per-unit page size not established from these artifacts |

Boot-packaging meaning for the Nura port: the packaging shape is identical to
the komodo template (mkbootimg header v4, same partition set, slot-B
approach). No new partition scheme work is indicated by this evidence.

## What DIFFERS between the devices (content, not scheme)

- dtbo.img: different board DT sets.
- vendor_kernel_boot content: different kernel builds
  (ab16432953 tegu vs ab16432954 stallion) and different module lists — the
  charging/panel/touch splits from HAL-COMPARE.md live here (see below).
- bootloader + radio images: tegu flashes
  `bootloader-tegu-tegu-17.0-16433847.img` and
  `radio-tegu-g5300t-260818-261007-b-16536936.img` (from the retained tegu
  `flash-base.sh`). Stallion's equivalents were NOT retained (outer zip
  deleted); only known: a radio image exists in the outer factory zip.
- vbmeta keys/rollback indexes are per-device stock values — not compared
  (needs the vbmeta images, not retained).

## Charging conflict RESOLVED (was: DT vs dlkm contradiction)

The earlier contradiction came from reading only vendor_dlkm's modules.load.
Stock loads charger modules from TWO partitions; the `-kernels` metadata repos
(`https://github.com/LineageOS/android_device_google_stallion-kernels` and
`..._tegu-kernels`, path 6.1/) carry both lists:

- stallion `vendor_kernel_boot.modules.load` (early boot): **hl7132.ko** +
  max77779 charger stack + panel-gs-staea.ko. No rt9471 early.
- stallion `vendor_dlkm.modules.load` (later): rt9471_charger.ko,
  ln8282_regulator.ko (auxiliary/secondary paths).
- tegu `vendor_kernel_boot.modules.load`: **rt9471_charger.ko** + max77779
  stack + panel-gs-tg4a/b/c.ko. No hl7132 early.
- tegu `vendor_dlkm.modules.load`: hl7132.ko (auxiliary).

This agrees with the retail DT include chains (stallion mp → hl7132 enabled;
tegu mp → rt9471 enabled). The "built-in driver" inference is discarded.
Final: **configured charge path per DT + early module load: stallion =
HL7132 charge pump, tegu = RT9471 buck charger**. Early load matching the
DT supports this as the configured path; it does not by itself prove
primary-vs-aux hardware operation. The port DT still keeps charging
DISABLED until stallion's battery profiles + HL7132 path are grounded.

Caveat on provenance: the `-kernels` module lists are LineageOS-published
extractions from stock, not Google-published files; they agree with our own
vendor_dlkm extraction from the verified factory images for the dlkm half.

## DT and dtbo selection (how an image matches the board)

From the komodo port's mkimages.sh + overlay (same zumapro platform, layout
adapted from Omamobile's bin/omamobile boot packing):

- vendor_kernel_boot packs exactly ONE DTB (dtb.img = the device's own
  zumapro-<board>.dtb; komodo: exynos/google/zumapro-komodo.dtb). No
  multi-DTB table; ABL does not choose among kernel DTBs in the image.
- ABL applies a dtbo entry matching the unit's board_id/board_rev. Per the
  omamobile/komodo bring-up, a matching entry is REQUIRED for boot; both
  ship an otherwise-empty overlay carrying only id/rev (their claim;
  ABL is proprietary, we have not verified the no-match behavior).
- board_id/board_rev, MP stage, from Google's own kernel dts
  (android_kernel_google_gs-6.1_devices, lineage-24.0):
  stallion mp 0x61306/0x010000 (zumapro-stallion-mp.dts),
  tegu mp 0x60b06/0x010000 (zumapro-tegu-mp.dts),
  komodo mp 0x60806/0x10000 (per komodo's overlay, from
  zumapro-komodo-mp.dts). All distinct.

Implication for the "unchanged 9a/komodo build boots" hypothesis: the
existing images carry their own board ids; stallion's 0x61306/0x010000 is
in none of them. If the required-match claim holds, an unchanged image does
NOT boot on stallion. Minimum adaptation is TWO small rebuilds, not one:
(1) dtbo.img with the stallion id (empty overlay, only the id/rev values
change) and (2) vendor_kernel_boot repacked with zumapro-stallion.dtb
(already in our tree, compiled clean). The shared, board-independent
parts: header v4, same declared partition sizes, pagesize 0x800, and the
milestone-1 root being a RAM-resident Alpine minirootfs INSIDE the
initramfs (ram-rescue), so no rootfs partition/device identification is
needed at first boot; a later pmOS rootfs is found by GPT label, also
device-agnostic. NOT established as board-agnostic and still needing
verification: the bring-up vendor_cmdline values (they are komodo's),
memory/firmware configuration carried in the packed DTB, and AVB rollback
state on the stallion unit.

AVB note: komodo signs all five images with the AOSP testkey and pins
rollback index/os props to stock build CP4A.261105.040.A1 values, with an
explicit rule to never use a rollback index higher than the stock images
actually installed. Stallion's unit rollback index is unverified (vbmeta
images not retained), and unlock remains a prerequisite.

## Not established (needs device or retained boot images)

- Actual GPT / partition start+size on a retail unit; factory metadata is
  build-declared, not unit-read.
- Bootloader unlockability, active slot, anti-rollback indexes.
- ABL behavior when no dtbo entry matches the unit (fail vs boot without
  overlay); claimed-required by omamobile/komodo, not verified by us.
- Boot-image header fields of the actual stock boot.img/vendor_boot.img
  (header v4 is build-declared; images not retained).

## Source URLs (verified live 2026-11-28)

- https://github.com/LineageOS/android_device_google_zumapro/blob/lineage-24.0/BoardConfig-common.mk
- https://github.com/LineageOS/android_device_google_zumapro/blob/lineage-24.0/BoardConfig-16k-common.mk
- https://github.com/luisyr1/komodo-postmarketos/blob/main/scripts/mkimages.sh
- https://github.com/luisyr1/komodo-postmarketos/blob/main/device/komodo-board-overlay.dts
- https://github.com/luisyr1/komodo-postmarketos/blob/main/scripts/mkinitramfs.sh
- https://github.com/LineageOS/android_kernel_google_gs-6.1_devices/blob/lineage-24.0/google/stallion/dts/zumapro-stallion-mp.dts
- https://github.com/LineageOS/android_kernel_google_gs-6.1_devices/blob/lineage-24.0/google/tegu/dts/zumapro-tegu-mp.dts
