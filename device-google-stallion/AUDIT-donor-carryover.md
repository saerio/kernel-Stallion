# Donor carryover audit: omamobile (tegu/Pixel 9a) -> Nura device-google-stallion (Pixel 10a)

Status: IN PROGRESS. Sources: derekross/omamobile tree (device/tegu,
packages/), Nura v26.06 + Alpine v3.24 APKINDEXes fetched 2026-11-29,
pmbootstrap master @ gitlab.nura.eco (cloned 2026-11-29).

## Boot-image toolchain (DECIDED)
- pmbootstrap master has NO android boot image v4 support: zero hits for
  init_boot / vendor_boot / vendor_kernel_boot in pmb/; bootimg.py only
  parses header_version <= 3. Stallion (like tegu) boots android-v4 with
  images boot, init_boot, vendor_boot, vendor_kernel_boot, dtbo
  (omamobile device/tegu/device.conf, BOOT_METHOD=android-v4).
- Therefore image assembly uses the omamobile pinned toolchain
  (tools/fetch-toolchain: AOSP mkbootimg + libufdt mkdtboimg.py + avbtool,
  Apache-2.0, sha256-locked, ~small subset fetchable without the 3.5GB
  clang). bin/omamobile's images path is the reference implementation.
- Consequence: the first image is NOT pmbootstrap-built. The rootfs is
  apk-assembled (Alpine v3.24 + Nura v26.06), images packed separately.
  Upstreaming v4 support to pmbootstrap is future work.

## Device descriptor values (verified vs pending)
- codename stallion, SoC zumapro, compatible google,zumapro-stallion: base
  tree DT (zumapro-stallion.dts). VERIFIED in source.
- DTBO board_id 0x61306 rev 0x010000 (MP), pagesize 0x800: stock retail
  dts chain (zumapro-stallion-mp.dts). VERIFIED in stock source.
- Panel 1080x2424: panel-google-stallion.c hdisplay/vdisplay. VERIFIED.
- OS_VERSION/OS_PATCH_LEVEL for AVB: tegu donor uses BP3A 16.0.0/2025-09.
  STALLION VALUE NOT VERIFIED against a matching factory image; do not
  ship until read from the unit's stock image.
- VENDOR_CMDLINE from tegu donor: candidate, NOT validated on stallion.

## Userspace/firmware mapping (omamobile package -> Nura v26.06 reality)
- omamobile-device-tegu (storage guard, USB net, graphics start, AoC
  start): Arch/systemd-specific. Port piece by piece to OpenRC;
  graphics-start equivalent needed for Phosh session. PENDING.
- omamobile-audio (AoC): AoC firmware is proprietary, loaded from the
  device vendor partition; userspace = alsa-ucm-conf (present in Alpine).
  No UCM profile for stallion exists anywhere; audio stays unverified.
- omamobile-modem / -sit / telephony-tegu: modem is unsupported in the
  base kernel tree (s5400, verified by grep); exclude from first image.
- omamobile-gnss: gnss-share exists in repos; stallion GNSS path
  unverified. Exclude from first image.
- omamobile-sensors: iio-sensor-proxy present; sensor drivers are
  exynos/zuma stock - PENDING driver-level check.
- omamobile-fingerprint / libfprint: fingerprint explicitly out of scope
  (no claims, no support).
- WiFi/BT: BCM4383 (brcmfmac, verified in zumapro-stallion.dts).
  linux-firmware-brcm exists in repos BUT the Pixel NVRAM/calibration and
  CLM blob are proprietary per-unit factory-image content (the dts itself
  carries this TODO). Strategy: mount/extract from the device vendor
  partition at install time; NO blob redistribution in any public repo.
- modemmanager, libqmi, libmbim, qrtr, rmtfs, pd-mapper,
  msm-firmware-loader: all present in repos, all Qualcomm-oriented; not
  applicable to stallion's exynos modem.
- unl0kr present (initramfs unlocking), osk-sdl absent in v26.06:
  initramfs UI path needs checking when mkinitfs runs.

## Not carried over (deliberate)
- TG4C panel, synaptics TCM touch, modem-cpif overlay: wrong/unsupported
  hardware on stallion (established earlier).
- omamobile-mmd, -waydroid, -voice, -shell, -settings, hyprland, omacam,
  omamessages: donor desktop/app stack, out of scope for the Phosh image.
