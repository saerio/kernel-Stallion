# Milestone 1: slot-B images for first Linux boot

Status: 2026-11-29, images build and verify offline. NOT FOR FLASH:
the AVB values are unverified against the stock vbmeta of the
installed build (see docs/BOOT-LAYOUT.md).

## What exists

- `scripts/mkimages.sh` builds `boot.img`, `init_boot.img`,
  `vendor_boot.img`, `dtbo.img` and, when an initramfs is provided,
  `vendor_kernel_boot.img`, each with an AVB hash footer signed with
  the AOSP RSA-4096 test key. Inputs, tool pins and the release gate:
  `scripts/README.md`.
- `scripts/verify-images.sh` verifies the set offline (signature,
  hash, rollback index, sizes, gate mark).

## State of the images (2026-11-29 run)

Built from the Phase B kernel (build-tree 38a0bd30b, panel regulator
lifecycle) under `STALLION_UNVERIFIED_AVB_VALUES=1`:

- boot.img, init_boot.img, vendor_boot.img, dtbo.img: built and
  verified offline (4/4 pass verify-images.sh).
- vendor_kernel_boot.img: not built; needs
  `build/initramfs/initramfs.cpio.lz4` (pmbootstrap initramfs for
  device-google-stallion, not yet produced).
- Open item flagged by mkimages.sh: the dtbo `/soc_compatible` board
  tuples A0_IPOP/A1_IPOP are unverified against retail units.

## Before any flash

1. Verify os_version / security_patch / rollback index against the
   stock vbmeta of the build actually installed on the unit
   (docs/BOOT-LAYOUT.md); never use a rollback index higher than
   stock's.
2. Produce the initramfs and rebuild so vendor_kernel_boot.img exists.
3. Re-run verify-images.sh; only then is the set a flash candidate.
