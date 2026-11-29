# Build and image manifest (2026-11-29)

The single current reference for what the published artifacts are and
exactly which source, config and kernel each one contains. Supersedes
the per-phase Image identifiers (see the history table).

## Source

- Port repo: `stallion-nura` main = dead2dd (+ this manifest commit).
- Kernel build tree: commit `38a0bd30b` (panel regulator lifecycle +
  probe takeover unwind). The published patch series 0001+0002+0003
  (kernel-patches/) applied in order onto the base commit
  (`a71a972e9~1`) produces exactly this tree's content
  (diff -qr clean).
- Panel variant scope: staea MP (san's unit, id 3500a040) for all
  equivalence findings; tg4b/tg4c conditional, never guessed.

## Kernel build

- Config: `pmaports/linux/testing/linux-google-zumapro/config-google-zumapro.aarch64`
  sha256 `6555a52b36f1340db1679e2bc099a67dfeccde1a7947b2f7104e0be3686c1fdc`;
  clean `olddefconfig` reproduces the build `.config` byte-identically.
- Pinned build metadata: `SOURCE_DATE_EPOCH=1795915475`,
  `KBUILD_BUILD_TIMESTAMP=2026-11-29T01:24:35Z` (commit time of
  38a0bd30b) and `KBUILD_BUILD_VERSION=1` (pins the per-build counter;
  recorded after hermetic run 2, no rebuild run for it), toolchain
  llvm-19 (`make O=... ARCH=arm64 LLVM=1`).
- Canonical artifacts:
  - `Image` sha256 `d2484c7443dd9a8dfef9176c7bb1140a889bf2c2ce13f1ffef7e2ff558348402`
  - `zumapro-stallion.dtb` sha256 `7568b8ca5ff65a398779cf77cf62aa41c21d322b535a790e9c13d3b125e915af`
- Image identifier history (all the same source lineage):
  48b38da8.. = Phase A close (commit 202288822, unpinned);
  45491c35.. = first Phase B build (7a3d745ac, unpinned);
  7ebb3f78.. = 38a0bd30b unpinned (probe unwind fix added; this is the
  artifact earlier reports called "Phase B");
  d2484c74.. = 38a0bd30b with pinned metadata = canonical.
  Only metadata changed between 7ebb3f78 and d2484c74; code is
  identical (38a0bd30b both times).
- Reproducibility: same tree path + same out path + pinned metadata
  rebuilds byte-identically (relink stability verified). Cross-path
  builds differ only in path-induced BTF/DWARF ordering and the
  downstream address immediates.
- Hermetic same-path reproduction (committed tree vs patch-series
  tree, both built as `/root/herm-src` -> `/root/herm-out` with the
  pinned metadata above):
  - Run 1 (patches applied as uncommitted changes in
    /root/repro/linux, a linked git worktree of the committed tree):
    dtb byte-identical; Image DIFFERED in 2,653,932 bytes (~4.4%,
    spread across data sections). Root cause is NOT a source
    difference: the trees are file-identical (diff -qr clean). The
    repro build lost the scm "+" kernelrelease marker
    ("7.3.0-rc6-zumapro" vs "7.3.0-rc6-zumapro+") because git
    worktree identity resolution failed for the linked worktree
    through the stacked bind mount left over from an earlier failed
    run, so scripts/setlocalversion returned an empty scm string.
    A 1-char release-string shift cascades through rodata and the
    compressed kallsyms tables, matching the observed diff
    distribution. The exact mount trigger is not fully isolated
    (a plain single bind of the same tree reproduces "+").
  - Run 2 (/root/repro2: standalone clone of base ffd33b7dd with
    0001-0003 applied via git apply and committed as 3c5aa77e6;
    content diff vs the committed tree is empty; kernelrelease is
    "7.3.0-rc6-zumapro+"):
    dtb byte-identical; Image differed in exactly 22 bytes, fully
    accounted for: the 20-byte GNU build-id (content-derived, must
    differ once any byte differs) and two ASCII 1->2 digits = the
    per-build counter in the two embedded version strings ("#1" vs
    "#2"). Cause: scripts/build-version increments
    $(objtree)/.version on each of two FORCE-rule expansions per
    build and the assignment of the two numbers to the two embedded
    strings is parallelism-dependent. `KBUILD_BUILD_VERSION=1` pins it
    and is now part of the pinned metadata above; per instruction no
    rebuild was run solely to chase byte equality, so the 22-byte
    delta stands as the recorded reproducibility limit.
  - Conclusion: the committed patch series plus the pinned config
    reproduce the committed tree: source content identical
    (diff -qr), .config byte-identical, dtb byte-identical, and
    Image content identical except build-system counters/markers
    with identified mechanisms and known pin levers.


## Initramfs (vendor_kernel_boot)

- Bring-up rescue initramfs (NOT the pmaports initramfs):
  static busybox 1.37.0 aarch64
  (sha256 `fd3250e4d75033b1730a5dbbbffd037d8e0cc0b65c34864d862925e0f9de5118`,
  nix store path recorded in initramfs.BUILDINFO) + repo
  `device/stallion-rescue-init` (all storage read-only, USB NCM+ACM
  1d6b:0104, kernel panic on setup failure; reboot timing relies on
  the panic=10 our experimental cmdline/DT bootargs add - absent from
  san's stock unit cmdline - and stock bootloader slot fallback is an
  unverified assumption, so this is not a guaranteed recovery path).
- `initramfs.cpio.lz4` sha256 `26f6588fb02644177619f9071954b9b0ff48f855ca87ff8fe252281850d1b499`.
- The real Nura/pmaports rootfs+initramfs (pmbootstrap) remains
  future work: pmbootstrap setup and package downloads have not been
  run in this environment. Network use for that is permitted; the
  offline scope only excludes interacting with san's phone, which
  this step does not need.

## Slot-B images (built from the canonical kernel + rescue initramfs)

AVB: SHA256_RSA4096 hash footers, AOSP test key, rollback index
1793836800, os_version 17 / patch 2026-11 (values from stock build
CP4A.261105.040.A1, UNVERIFIED against the installed unit's vbmeta).
Salt = sha256 of the raw image (reproducible output).

| image                 | sha256 |
|-----------------------|--------|
| boot.img              | 6ea1be61a6b95bfdc539e509e615e16b8e6a18c75f61f7876196eca2f4d16ac3 |
| init_boot.img         | 47af69aefea39270311aa9167fc56e7c64596cb2436badb56df740769078455d |
| vendor_boot.img       | 16d5a29f43f703b8bf021fa8489728c922f7772324b2658665e46f146ea86029 |
| vendor_kernel_boot.img| 5e0b83af4ae55cb71cda6f3f6049410e18446fb690014fb9f9721addbf38943f |
| dtbo.img              | 3be942a27ec35ca7993e49a050d36c4ff01e90862d054826cddb939cac61ac31 |
| dtb.img (payload)     | 7568b8ca5ff65a398779cf77cf62aa41c21d322b535a790e9c13d3b125e915af |

`scripts/verify-images.sh`: PASS (5/5). BUILDINFO carries
"UNVERIFIED ... (NOT FOR FLASH)"; verify-images.sh refuses a set
without it.

Toolchain pins (all sha256-verified against omamobile
tools/toolchain.lock): mkbootimg `37d84b3d..`, mkdtboimg `81656c0e..`,
avbtool 1.4.0 `1aa6f2b4..`, generate_gki_certificate.py `1bb1feee..`,
testkey_rsa4096.pem `6a224754..` (full hashes in the lock; sources:
android.googlesource.com).

## What the AVB footer does and does not mean

Test-key footer self-consistency (what verify-images.sh checks) only
proves the images are internally consistent and reproducible. It says
NOTHING about compatibility with this device: the ABL's acceptance of
a test-key-signed image, the rollback index relative to the installed
stock build, and the dtbo board tuples (A0_IPOP/A1_IPOP, unverified vs
retail) all remain gated assumptions. Nothing has been flashed; no
device contact has occurred.
