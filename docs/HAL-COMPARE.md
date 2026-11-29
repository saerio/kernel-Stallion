# HAL / protocol comparison: tegu (Pixel 9a) vs stallion (Pixel 10a)

Status: source + retained-binary comparison complete. Conflicts between
evidence layers are marked explicitly; per-unit facts remain unknown.
Purpose: ground the Nura (postmarketOS) port effort estimate in actual stock
HAL/driver differences, not SoC-spec reasoning.

## Sources (exact)

- Factory images (Google official host):
  - `https://dl.google.com/dl/android/aosp/tegu-cp4a.261105.040.a1-factory-c2c4d4f6.zip`
    sha256 `c2c4d4f64f0c33a1a1737af17517a4eacb9910e42c579327bcc484707fcf7bb9` — verified OK
  - `https://dl.google.com/dl/android/aosp/stallion-cp4a.261105.040.a1-factory-45cdadb1.zip`
    sha256 `45cdadb1e34b4dd4462069a36c131ebe3a05d9d4be5f567f9cd61b7c69d5dbe8` — verified OK
- Checksum provenance: LineageOS Gerrit change
  `https://review.lineageos.org/c/LineageOS/android_vendor_lineage/+/513398`
  (vendor vars update). NOT read from a Google-published checksum page (that
  page is JS-gated and was not captured). Each hash also matches the 8-hex
  prefix embedded in its official Google URL.
- Driver/DT sources (same branch both devices, no version drift):
  `https://github.com/LineageOS/android_kernel_google_gs-6.1_google-modules`
  branch `lineage-24.0` (radio/samsung/{s5300,s5400},
  touch/focaltech/{ft3658,ft3683u}, display/panels/{tegu,stallion}) and
  `https://github.com/LineageOS/android_kernel_google_gs-6.1_devices`
  branch `lineage-24.0` (google/{stallion,tegu,zuma,zumapro}/dts).
- Nura kernel base: `https://github.com/derekross/linux-omamobile` pinned
  ffd33b7 (cpif at drivers/soc/google/cpif, DTs at
  arch/arm64/boot/dts/exynos/google/).
- Template port: `https://github.com/luisyr1/komodo-postmarketos`.

Method: both factory images are build `CP4A.261105.040.A1` (Nov 2026).
Retained per device (private, analysis only): all `/vendor/bin/hw` service
binaries, all `vendor_dlkm` kernel modules + modules.load, vintf manifest,
init rc (stallion: 106 files; tegu init rc lost to an early extraction bug —
minor gap, vintf is the authoritative interface list), subsystem-scoped
libs/firmware, sha256 inventory. Counts below are machine-generated from the
retained payloads.

## Layer 1 — stock vendor binaries

- vintf `manifest.xml`: **byte-identical** (158 lines each). Same declared
  HAL interfaces/versions. Framework-interface statement only; says nothing
  about hardware protocols, in either direction.
- hw service binaries: tegu 57, stallion 60, paired 57:
  **51 byte-identical, 6 differ** — `android.hardware.audio.service-aidl.aoc`,
  `android.hardware.gnss-service`, `android.hardware.power.stats-service.pixel`,
  `gnssd`, `vendor.google.radioext@1.0-service`, `wpa_supplicant`.
  stallion-only: `gnss_test`, `vendor.google.aam-service`,
  `vendor.google.ambience_hub-service`. tegu-only: none.
  Sampled differing pairs (sensors/gnss/health) have identical AIDL symbol
  sets: content-level, not interface-level, differences.
- vendor_dlkm vermagic: tegu `6.1.172-android14-11-ga63f728c2f5f-ab16432953`,
  stallion `6.1.172-android14-11-g2c4d7154031d-ab16432954`. Same base version,
  DIFFERENT GKI build — per-component drift exists even under one factory
  build ID; stock modules would not cross-load between the two stock devices.
- Neither set loads on the Nura kernel (7.3-rc6-zumapro): vermagic +
  modversions CRC mismatch. ABI-evidence statement only. Practical conclusion:
  all drivers built from source against the Nura kernel.
- dlkm module-set diff. stallion-only: `focal_touch.ko`,
  `ggauge_health_monitor.ko`, `google_ccd.ko`, `ln8282_regulator.ko`,
  `rt9471_charger.ko`. tegu-only: `hl7132.ko`, `syna_touch.ko`.
  Touch modules match the known chip split (stallion FocalTech, tegu
  Synaptics), which cross-validates the device labeling of both extractions.

## Layer 2 — charging: RESOLVED via vendor_kernel_boot

The apparent DT-vs-modules contradiction came from reading only
vendor_dlkm's modules.load. Stock loads charger drivers from TWO boot
partitions; reading both (LineageOS `-kernels` metadata, agreeing with our
own dlkm extraction) resolves it without inference:

- stallion `vendor_kernel_boot.modules.load` (early): **hl7132.ko** —
  matches its DT (mp chain → `zumapro-charge-pump-hl7132.dtsi`, enabled).
- stallion `vendor_dlkm.modules.load` (later): rt9471_charger.ko,
  ln8282_regulator.ko — auxiliary paths, no DT nodes.
- tegu `vendor_kernel_boot.modules.load` (early): **rt9471_charger.ko** —
  matches its DT (`zumapro-buck-charge-rt9471.dtsi`, status okay).
- tegu `vendor_dlkm.modules.load` (later): hl7132.ko — auxiliary, no DT node.

Final: **configured charge path per DT + early module load: stallion =
HL7132 charge pump, tegu = RT9471 buck charger** (early load matching the
DT supports the configured path; it does not prove primary-vs-aux hardware
operation). The earlier "built-in driver" hypothesis is discarded. Stallion's
battery profiles and HL7132 path are now grounded end-to-end: see
docs/CHARGING.md. The port enables the max77779 main-charger leg with the
same OTP-defaults minimal driver story as tegu (the mainline driver
consumes no profile tables, so no tegu profiles are copied); the HL7132
fast-charge leg and the google_cpm/google_bms stack are documented there
and deferred. See docs/BOOT-LAYOUT.md for the full layout comparison.

## Layer 3 — modem: s5300 (tegu) vs s5400 (stallion)

### Stock device delta (downstream, same branch)

84 comparable cpif files: 46 byte-identical, 28 differ (1830 changed lines),
10 s5300-only, 3 s5400-only (`cp_pmic.c/h`, `cpif_pcie_shim_exynos.h`).
Wire-relevant: `shm_ipc.c` identical; `link_device_memory_sbd.c` one include
line; `link_device_memory.h` ifdef shuffle; `modem_v1.h` +1 GPIO enum
(`AP2CP_PARTIAL_RST_N`). Control-plane: `modem_ctrl_s5100.c` 924 lines
(partial reset, cp_pmic, MSI debug, throughput thresholds),
`link_rx_pktproc.c` 219, `s51xx_pcie.c` 199, `link_device.c` 118.
Interpretation (qualified): same SBD/SHM wire-protocol family; s5400 deltas
concentrate in PCIe shim, power/reset, RX packet path.

### vs the CURRENT omamobile implementation

omamobile's cpif (`drivers/soc/google/cpif`) is a mainline-integrated
adaptation, not a stock copy: ~17 files match stock, ~25 diverge from BOTH
stock trees; adds shims `cpif-compat.h`, `pcie-gs201-compat.c`. Its DT wiring
is s5300-oriented: `shm_ipc.c` looks up `compatible = "samsung,s5300-modem"`;
`zumapro-tegu.dts` carries the s5300 modem node; `zumapro-komodo.dts` has NO
modem node — no working omamobile s5400 reference exists. omamobile vs stock
s5400 line diffs: `modem_ctrl_s5100.c` 1111, `link_rx_pktproc.c` 363,
`s51xx_pcie.c` 323, `link_device.c` 271, `shm_ipc.c` 104 (mostly DT glue),
`modem_main.c` 46.

Porting path (API/dependency-qualified, not a wholesale Android cpif port):
extend omamobile's cpif with an s5400 variant — the stock s5400 deltas
(PCIe shim exynos, cp_pmic over bitbang SPMI per
`zumapro-board-cp-s5400-sit.dtsi`, partial-reset GPIO, RX pktproc changes)
reconciled into omamobile's adapted files, plus a stallion modem DT node from
stock's `zuma-cp-s5400-phone-gnss.dtsi` / `zumapro-board-cp-s5400-sit.dtsi`
(both present downstream; the stallion mp dts includes them). GNSS rides the
modem (Kepler GNSS core inside it; `samsung,exynos-gnss`), so GNSS depends on
this work. NOT established: modem firmware protocol (radio image not
analyzed). `vendor.google.radioext@1.0-service` bounded disassembly
(llvm-objdump, layout-normalized): 131 functions each; pervasive small
codegen diffs (~1730/16k normalized instruction lines, 423 hunks,
binary-wide) — consistent with a rebuild from modified source, not a single
localized patch. The only semantic string-level delta found: display
coexistence sysfs paths (panel0-backlight/ssc_en, dsi2host hs_clock,
dwc_dptx link_rate), tracking the panel/DSI topology change. No modem IPC
device-node or symbol changes. LIMITS: the normalization strips immediates — protocol constants changed
between builds would be invisible to this count, so the diff size is not a
semantic distance. The count also does not explain every codegen hunk, and
none of this proves unchanged radio semantics; establishing that needs
function-level semantic diffing or the device. Radio-semantics verdict:
UNKNOWN, not "probably unchanged".

## Layer 4 — touch: ft3658 (tegu) vs ft3683u (stallion)

Same `focaltech_*` framework; `focaltech_core.c` 2093 diff lines,
`focaltech_core.h` 349, `focaltech_ex_fun.c` 1022, `focaltech_spi.c` 38
(transport near-identical). ft3683u adds `focaltech_goog.c` and a message-type
enum absent from ft3658: `TOUCH_PROTOCOL_v2 (0x02)`, `TOUCH_EXTRA_MSG (0x08)`,
`TOUCH_PEN (0x0B)`, `TOUCH_GESTURE (0x80)`, `TOUCH_FW_INIT (0x81)`,
`TOUCH_DEFAULT_HI_RES (0x82)` — evidence the chip RECOGNIZES additional report
formats; which mode a retail unit selects is a runtime/config fact, not
established. Path: adapt omamobile's mainline `focaltech_ft3658.c` with
ft3683u init/report/fw-update flow from downstream sources.

## Layer 5 — panels

tegu dir: `panel-gs-tg4a/b/c.c`; stallion dir: `panel-gs-staea.c` only; zero
shared files. `display/common/panels` holds only `panel-gs-simple.c`, so
stallion's tg4b/tg4c DT alternates rely on the tegu-dir sources. staea: 1514
lines / 156 hex cmd bytes; tg4c: 1441 / 247. Mainline (derekross): tg4c yes,
staea no. Per-unit panel unknown until read from the device.

## Layer 6 — unchanged silicon

Wi-Fi/BT BCM4383, GPS BCM47765 (host-side) on both. Note `wpa_supplicant` and
the gnss binaries are among the 6 differing service binaries (sampled AIDL
strings identical).

## Effort assessment

| Subsystem | Grounded tasks | Uncertainties |
| --- | --- | --- |
| Kernel DT | stallion DTS draft compiles clean; refine from downstream stallion dts | per-unit facts |
| Modem | (1) reconcile stock s5400 deltas (1830 diff lines; cp_pmic, PCIe shim, partial reset, RX pktproc) into omamobile's adapted cpif, WITH the s5400 variant actually selected in config/DT (a disabled-modem DT compile validates nothing); (2) stallion modem DT node from stock s5400 dtsi set; (3) runtime bring-up + validation on device | firmware protocol UNKNOWN; radioext codegen diff unexplained beyond display paths (radio semantics UNKNOWN); power sequencing on real unit; no existing omamobile s5400 reference |
| Touch | adapt mainline ft3658 driver: ft3683u init, new report msg types, fw update flow | unit-selected report mode unknown |
| Panel | port staea driver (1514-line downstream source) or confirm unit ships tg4c (mainline exists) | per-unit panel |
| Charging | max77779 main-charger present, gated off pending protection verification (docs/CHARGING-VERIFY.md); HL7132 minimal control driver ported (patch 0004: stock init, static limits, telemetry, inhibit default), node disabled | OTP behavior on stallion hardware unverified; no PPS/cpm/thermal stack; activation stays gated |
| Vendor HAL userspace | 51/57 binaries identical → reuse patterns from komodo/tegu packaging | the 6 differing binaries mostly ride hardware deltas above |
| Wi-Fi/BT/GPS | reuse tegu path for bcm4383; GNSS blocked on modem | wpa_supplicant/gnssd binary diffs unexplained |

## Limits

- No disassembly-level RE; binary claims are hash/symbol/string/vermagic
  level. Where a binary diff is unresolved (radioext, gnssd, wpa_supplicant),
  it is named UNKNOWN above rather than analyzed.
- Modem firmware (radio image) not analyzed; not re-downloaded (scope
  decision: inventory alone was not the ask).
- AIDL/vintf identity is framework-interface evidence, not hardware-protocol
  evidence, in both directions.
- Per-unit facts (panel, touch chip, product ID, selected touch mode) unknown
  until read from the actual device.
- Build success against the Nura kernel is not a bootability claim.
