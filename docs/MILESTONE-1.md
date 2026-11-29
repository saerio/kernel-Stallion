# Milestone 1: slot-B images for first Linux boot

Status: 2026-11-29, all five images build and verify offline.
NOT FOR FLASH: the AVB values are unverified against the stock vbmeta
of the installed build (see docs/BOOT-LAYOUT.md). The single source of
truth for what the images contain is docs/MANIFEST.md.

## What exists

- `scripts/mkimages.sh` builds `boot.img`, `init_boot.img`,
  `vendor_boot.img`, `vendor_kernel_boot.img` and `dtbo.img`, each
  with an AVB hash footer signed with the AOSP RSA-4096 test key.
  Inputs, tool pins and the release gate: `scripts/README.md`.
- `scripts/build-initramfs.sh` builds the bring-up rescue initramfs
  (static busybox + repo `device/stallion-rescue-init`): all storage
  read-only, USB NCM network + ACM serial console (1d6b:0104, komodo
  M1 values), kernel panic on setup failure. Only the panic is
  implemented: reboot timing relies on the panic=10 our experimental
  vendor cmdline/DT bootargs add (absent from san's stock unit
  cmdline), and bootloader slot fallback is an unverified assumption,
  so this is not a guaranteed recovery path. This is a bring-up
  rescue image, NOT the pmaports initramfs (pmbootstrap is future
  work and needs network access).
- `scripts/verify-images.sh` verifies the set offline (signature,
  hash, rollback index, sizes, gate mark).

## State of the images (2026-11-29 run, canonical)

Built from the pinned-metadata Phase B kernel (build-tree 38a0bd30b,
Image d2484c74..) plus the rescue initramfs, under
`STALLION_UNVERIFIED_AVB_VALUES=1`: all five images built and verified
offline (5/5 pass verify-images.sh). Hashes: docs/MANIFEST.md.

## Before any flash

1. Verify os_version / security_patch / rollback index against the
   stock vbmeta of the build actually installed on the unit
   (docs/BOOT-LAYOUT.md); never use a rollback index higher than
   stock's. Test-key footer self-consistency is not device
   compatibility: ABL acceptance of a test-key image is itself
   unverified on this unit.
2. Replace the rescue initramfs with the pmaports initramfs when that
   exists, or accept the rescue image as the boot target for a
   controlled first-boot test.
3. Re-run verify-images.sh; only then is the set a flash candidate.
