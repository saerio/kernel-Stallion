# Nura on Google Pixel 10a (stallion)

Bringing Nura (formerly postmarketOS) to the Google Pixel 10a
(codename `stallion`, SoC Google Tensor G4 / `zumapro`).

**Status: scaffold. Nothing has been built for, flashed to, or tested on a
device.** The phone is its owner's daily driver; no bootloader unlock,
flash or wipe has been requested or approved.

## What this builds on

- **Kernel base: [Omamobile](https://omamobile.org/)'s
  [linux-omamobile](https://github.com/derekross/linux-omamobile)** (owner's
  choice, 2026-11-28): close-to-mainline (v7.3-rc6 base) with Google Tensor
  support. It already boots the Pixel 9a (`tegu`), the only other
  Tensor G4 / zumapro phone, with display, touch, Wi-Fi, Bluetooth, modem
  and more working (see omamobile.org/devices/).
- **Port template: [luisyr1/komodo-postmarketos](https://github.com/luisyr1/komodo-postmarketos)**
  (MIT): a working, documented Nura port of the Pixel 9 Pro XL (`komodo`),
  the same SoC, built on the same kernel tree. Its pmaports packages,
  slot-B strategy, image scripts and milestone docs are the model here.
- **Board facts: Google's own downstream Android trees** (6.1), via the
  LineageOS mirrors of `kernel/devices/google/tegu` and
  `.../stallion` (branch lineage-24.0), diffed file by file.

## Layout

- `docs/PORT-PLAN.md` — the tegu↔stallion hardware delta, the route, and
  every open question, each with its source.
- `device/zumapro-stallion.dts` — draft mainline board file, adapted from
  omamobile's `zumapro-tegu.dts`. Every unverified board fact is marked
  `STALLION-TODO`.
- `kernel-patches/0001-arm64-dts-add-zumapro-stallion.patch` — that board
  file plus the Makefile entries, as a patch against linux-omamobile
  (`omamobile` branch, commit ffd33b7).
- `pmaports/device/testing/device-google-stallion/` — Nura device package,
  adapted from `device-google-komodo`. Kernel package: the komodo port's
  `linux-google-zumapro` with patch 0001 here added.

## Non-goals for now

No unlock, no flashing, no wiping, no changes to the phone. The owner
decides if and when Android's slot A and its data may go.
