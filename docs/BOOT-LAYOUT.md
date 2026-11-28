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
Final: **stallion primary charge path = HL7132 charge pump (early-loaded,
DT-enabled); tegu = RT9471 buck charger**. The port DT still keeps charging
DISABLED until stallion's battery profiles + HL7132 path are grounded.

Caveat on provenance: the `-kernels` module lists are LineageOS-published
extractions from stock, not Google-published files; they agree with our own
vendor_dlkm extraction from the verified factory images for the dlkm half.

## Not established (needs device or retained boot images)

- Actual GPT / partition start+size on a retail unit; factory metadata is
  build-declared, not unit-read.
- Bootloader unlockability, active slot, anti-rollback indexes.
- Boot-image header fields of the actual stock boot.img/vendor_boot.img
  (header v4 is build-declared; images not retained).
