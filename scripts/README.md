# scripts/

## mkimages.sh

Builds the slot-B boot images for the Pixel 10a (stallion) first boot.
It only writes files: it never calls fastboot or adb and downloads
nothing. Layout and values follow docs/BOOT-LAYOUT.md and stock build
CP4A.261105.040.A1.

Inputs (all under `$STALLION_WORK`, defaults shown):

| variable             | default                                            | content |
|----------------------|----------------------------------------------------|---------|
| `STALLION_KOUT`      | `$STALLION_WORK/build/kernel-out`                  | kernel build out dir: `arch/arm64/boot/Image`, the stallion DTB, `scripts/dtc/dtc` |
| `STALLION_INITRAMFS` | `$STALLION_WORK/build/initramfs/initramfs.cpio.lz4`| initramfs; if missing, `vendor_kernel_boot.img` is skipped |
| `STALLION_AVB_KEY`   | `$STALLION_WORK/downloads/avb/testkey_rsa4096.pem` | AOSP RSA-4096 test key |
| `STALLION_IMG_DIR`   | `$STALLION_WORK/build/images`                      | output dir (must be inside `STALLION_WORK`) |

Host tools must be the pinned AOSP sources, same SHA-256 as
`omamobile/tools/toolchain.lock` (android-tools 37): `mkbootimg`
(system/tools/mkbootimg @ 4a27dd13adf9), `mkdtboimg`
(system/libufdt @ 70c20864187d), `avbtool` (external/avb @ ba2dec4b035b,
1.4.0). The script refuses any other binary. Fetch the pinned files
from the URLs in the lock and verify the hashes before running.

Release gate: without `STALLION_UNVERIFIED_AVB_VALUES=1` the script
refuses to build, because the os_version/patch/rollback values are not
yet verified against the stock vbmeta of the build actually installed.
With the flag it builds experimental images and marks `BUILDINFO` with
`UNVERIFIED ... (NOT FOR FLASH)`. Do not flash images produced this
way until the values are verified per docs/BOOT-LAYOUT.md.

## build-initramfs.sh

Builds the bring-up rescue initramfs `$STALLION_WORK/build/initramfs/initramfs.cpio.lz4`
from a static aarch64 busybox (default path recorded in
initramfs.BUILDINFO) and the repo's `device/stallion-rescue-init`.
Bring-up rescue only, NOT the pmaports initramfs. Reproducible: fixed
mtimes from `SOURCE_DATE_EPOCH`.

## verify-images.sh

Offline verification of what mkimages.sh built. Runs `avbtool
verify_image` (hash + SHA256_RSA4096 signature) on every image with a
footer, checks the rollback index (1793836800, the UNVERIFIED
CP4A.261105.040.A1 value), partition sizes, `SHA256SUMS`, and that the
NOT-FOR-FLASH gate mark is present in `BUILDINFO`. A missing
`vendor_kernel_boot.img` is reported, not an error, when no initramfs
was provided. Prints PASS only when everything checks out.
