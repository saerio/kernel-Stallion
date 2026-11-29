# Stallion port plan

Verified 2026-11-28. Sources are linked per claim. "Downstream" means
Google's Android kernel trees (6.1) as mirrored by LineageOS, branch
lineage-24.0:
`github.com/LineageOS/android_kernel_google_gs-6.1_devices/tree/lineage-24.0/google/{tegu,stallion}/dts`.

## 1. What the 10a is, driver-wise

Same SoC as the 9a (Tensor G4, zumapro), different board. File-by-file
diff of the downstream board trees (common files identical after
normalising the board name, apart from copyright years):

| Part | tegu (9a) | stallion (10a) | Consequence |
|---|---|---|---|
| SoC/platform | zumapro | zumapro | Shared: `zumapro.dtsi`, clocks, PMIC, UFS, USB, GPU (Mali-G715) |
| Touch | Synaptics S3908, SPI (`syna,s3908` in linux-omamobile) | FocalTech (`focaltech,ts` downstream), same spi_20 bus, same reset/IRQ pins, same supplies | Different driver; omamobile tree already has `focaltech_ft3658.c` (SPI, written for the Pixel 7's FocalTech). Chip on stallion unconfirmed — first on-device check. Stock clocks 20 MHz vs tegu's 10. |
| Display panel | `google,tg4c` (driver `panel-google-tg4c.c` in tree) | Stock's touch dtsi maps three possible panels: `google_gs_staea`, `google_gs_tg4b`, `google_gs_tg4c` (`goog,panel_map`, in the include chain of the retail "mp" overlay) | The map proves these panels are available to retail builds, not that every unit ships all/any particular one — the unit's actual panel ID is unknown until read from stock Android (pre-flight step). If it is tg4c, tegu's path is the starting point; staea/tg4b need a new minimal panel driver (pattern: komodo's `panel-google-km4`). |
| Modem | Exynos 5300, PCIe (`samsung,s5300-modem`, cpif driver in tree, "Works" on 9a per omamobile) | Exynos 5400, PCIe (stock: `board-cp-s5400-sit.dtsi`, `board-pcie-cp-s5400-a1.dtsi`, `mif_off_during_volte` feature file) | No s5400 support anywhere in linux-omamobile (grep: only s5300/s5100). Real new driver work. Modem node disabled in the draft DT. |
| Wi-Fi/BT | BCM4383-class Broadcom on pcie_1 (pci14e4,4449; `brcm,bcm4383-bt`) | Downstream wlan/ese/nfc dtsi identical to tegu's | Same chip expected. Needs the stallion NVRAM/calibration, extracted from the unit's own factory image (komodo pattern: nothing proprietary in the repo). |
| Battery/charging | MAX77779 TCPC/FG/charger in mainline tegu DT | MAX77779 gauge nodes + HL7132 charge pump downstream; charge profiles differ (5000 mAh, different cv/temp tables) | Gauge/TCPC path shared; charging profiles come from stock's stallion battery dtsi. HL7132 charge pump is stallion-only in the diff — check before claiming charge speed. |
| Audio/NFC/eSE/camera | Downstream files identical to tegu's | same | Reuse candidates, not proof of mainline support. |

Stock builds stallion as base DTB `zumapro-a0/a1-ipop/foplp` + board overlay
(dts/Makefile), same zumapro base as tegu; the mp overlay is the retail
config. The `ripcurrentpro` overlay is a charging daughtercard dev config,
not retail.

## 2. Route

Kernel: linux-omamobile `omamobile` branch (pinned commit `ffd33b7`, the
one the komodo port builds and documents) + `kernel-patches/0001` (adds
`zumapro-stallion.dts`). Userspace: Nura edge via pmbootstrap
(`linux-google-zumapro` + `device-google-stallion` packages, komodo's
versions as the parent).

Boot/install strategy (from the komodo port, all verified there on unit):
stock bootloader stays; slot B gets the five boot images
(`boot_b`, `init_boot_b`, `vendor_boot_b`, `vendor_kernel_boot_b`,
`dtbo_b`, vbmeta kept stock); slot A keeps stock Android as fallback.
Milestone 1 boots RAM-only from slot B — no userdata writes — and takes a
private backup of the identity/calibration partitions (efs, persist,
devinfo, mfg_data, modem_userdata) from that Linux, because Android
without root cannot read them.

## 3. Milestones (komodo's sequence, adapted)

0. **Pre-flight on stock Android** (needs the phone, no changes to it):
   bootloader unlock state (Telekom-sold unit; staff said "software is
   customized" — unverified), panel id, FocalTech chip id, product
   id/pkg_mode for the ABL selector, `adb shell` partition/AVB inventory.
1. RAM-only Linux on slot B: USB gadget serial + SSH, UFS read-only,
   private partition backup.
2. Nura on userdata (this **wipes Android's data** — owner's decision,
   not assumed), console UI, SSH.
3. Display KMS + brightness + GPU (Panthor + CSF firmware, Mesa;
   komodo-verified path on the same SoC).
4. Touch (FocalTech driver bring-up), buttons.
5. Wi-Fi + BT (firmware from the unit's factory image).
6. Battery/charging; audio (TI TAS2572 amps through the AoC card; the amps
   run without their TI protection firmware, so a hard volume ceiling
   applies — komodo's warning. Carryover recipe: docs/AUDIO-CARRYOVER.md).
7. Modem (s5400 driver work — the largest unknown), cameras, fingerprint.

## 4. Decisions that belong to the owner (before any device work)

1. **Unlock**: unlocking wipes the phone. Unlockability of this
   Telekom-sold unit is unverified; OEM unlocking must be checked on it.
2. **Android retention**: Milestone 1 keeps Android fully intact and
   dual-bootable. Milestone 2 (Nura actually installed) wipes Android
   user data. Nothing past Milestone 1 without an explicit yes.
3. **Daily-phone risk**: slot A stays the fallback throughout, but any
   boot work on the daily phone risks downtime; owner said the phone is
   only available for this during a long vacation at home.

## 5. Known gaps in this scaffold

- `zumapro-stallion.dts` compiles only once the kernel is actually built
  (no dtc run yet); the A0/A1-IPOP selector entries are tegu's, FOPLP
  variants unverified.
- s5400 modem: no support anywhere in linux-omamobile (re-verified
  2026-11-29: cpif binds only `samsung,s5300-modem`). The staea/tg4b panels
  (patch 0003) and the HL7132 charge pump (patches 0004-0007) now have ported
  drivers; panels/HL7132 remain disabled in the runnable DT.
- The komodo slot-B tooling (bootctl, boot-success units, UFS read-only
  guard) is not yet carried over; it needs the stallion devinfo layout
  re-verified on the unit first.
