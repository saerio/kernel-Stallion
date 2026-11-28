# HAL / protocol comparison: tegu (Pixel 9a) vs stallion (Pixel 10a)

Status: complete for source + retained-binary comparison; modem firmware and
per-unit facts remain unknown (see Limits).
Purpose: ground the Nura (postmarketOS) port effort estimate in actual stock
HAL/driver differences, not SoC-spec reasoning.

## Method and provenance

- Factory images: BOTH devices on the **same build** `CP4A.261105.040.A1`
  (Nov 2026). Note this does NOT make all components identical — see the
  vermagic finding below.
- tegu: `tegu-cp4a.261105.040.a1-factory-c2c4d4f6.zip`, sha256
  `c2c4d4f64f0c33a1a1737af17517a4eacb9910e42c579327bcc484707fcf7bb9` —
  full-hash verified OK after download.
- stallion: `stallion-cp4a.261105.040.a1-factory-45cdadb1.zip`, sha256
  `45cdadb1e34b4dd4462069a36c131ebe3a05d9d4be5f567f9cd61b7c69d5dbe8` —
  full-hash verified OK after download (twice: initial pull and the dlkm
  re-pull).
- Hash provenance limit: both hashes come from LineageOS Gerrit change 513398
  (vendor vars update) and match the 8-hex prefix in Google's official
  dl.google.com URLs. They were NOT read from a Google-published checksum page
  (that page is JS-gated and was not captured).
- Driver sources: LineageOS mirror
  `android_kernel_google_gs-6.1_google-modules`, branch `lineage-24.0` —
  single branch for both devices, so source diffs carry no version drift.
- Retained payloads (private, analysis only, never published): all
  `/vendor/bin/hw` service binaries, all `vendor_dlkm` stock kernel modules,
  vintf manifest, init rc files (stallion: 106; tegu init rc lost to an early
  extraction bug — minor gap, vintf manifest is the authoritative interface
  list), subsystem-scoped vendor libs/firmware, sha256 inventory per device.

## Stock vendor binaries: what the hashes say

- vintf `manifest.xml`: **byte-identical** between the devices (158 lines).
  Same declared HAL interfaces and versions. This is a framework-interface
  statement only — it says nothing about hardware protocols behind the HALs.
- Paired `/vendor/bin/hw` service binaries (57 pairs): **51 byte-identical**,
  6 differ: `android.hardware.audio.service-aidl.aoc`,
  `android.hardware.gnss-service`, `android.hardware.gnss-service.pixel`
  (strings-level interface sets identical; binary content differs),
  `android.hardware.power.stats-service.pixel`, `gnssd`,
  `vendor.google.radioext@1.0-service`, `wpa_supplicant`.
- stallion-only services: `gnss_test`, `vendor.google.aam-service`,
  `vendor.google.ambience_hub-service`.
- vendor_dlkm modules (vermagic): tegu
  `6.1.172-android14-11-ga63f728c2f5f-ab16432953`, stallion
  `6.1.172-android14-11-g2c4d7154031d-ab16432954`. Same base version,
  DIFFERENT GKI build — per-component version drift exists even under one
  factory build ID; stock modules from one device would not load on the other
  device's stock kernel.
- Neither set can load on the Nura kernel (7.3-rc6-zumapro): vermagic and
  modversions CRCs mismatch. ABI-evidence statement, not a claim that only the
  exact 6.1.172 build could work. Practical conclusion: all drivers must be
  built from source against the Nura kernel; no stock-module reuse.

## dlkm module set diff (what silicon actually differs, binary truth)

- stallion-only: `focal_touch.ko` (FT3683U), `ggauge_health_monitor.ko`,
  `google_ccd.ko`, `ln8282_regulator.ko`, `rt9471_charger.ko`.
- tegu-only: `hl7132.ko`, `syna_touch.ko` (Synaptics).

## Charging / battery — corrected from binary evidence

Earlier source-based readings said "stallion has an HL7132 charge pump" and
then "HL7132 ships on both". The shipped-module truth: **hl7132.ko is
tegu-only**. stallion instead ships `rt9471_charger.ko` (Richtek) +
`ln8282_regulator.ko`. The `.bms-stallion` source dir contains
`hl7132_charger.c`, but it is not in stallion's shipped module set — source
presence is not production selection. Port DT keeps the charger node DISABLED
until stallion's rt9471/ln8282 path and battery profiles are grounded. Never
enable with copied tegu profiles.

## Modem: s5300 (tegu) vs s5400 (stallion)

### Stock device delta (downstream trees, same branch)

84 comparable cpif files: 46 byte-identical, 28 differ (1830 changed lines),
10 s5300-only, 3 s5400-only (`cp_pmic.c/h`, `cpif_pcie_shim_exynos.h`).
Wire-relevant files: `shm_ipc.c` identical; `link_device_memory_sbd.c` one
include line; `link_device_memory.h` ifdef shuffle; `modem_v1.h` +1 GPIO enum
(`AP2CP_PARTIAL_RST_N`). The 924-line `modem_ctrl_s5100.c` diff is
power/reset/control-plane glue (partial reset, cp_pmic, MSI debug,
throughput thresholds), not wire format. Other control deltas:
`link_rx_pktproc.c` 219, `s51xx_pcie.c` 199, `link_device.c` 118.

Interpretation (qualified): the AP↔CP shared-memory wire protocol is the same
SBD/SHM family on both; s5400 changes concentrate in PCIe shim, power/reset,
and RX packet processing.

### vs the CURRENT omamobile implementation

The derekross/linux-omamobile tree carries a mainline-integrated cpif at
`drivers/soc/google/cpif` — it is NOT a copy of either stock tree
(~17 files identical to stock, ~25 diverge from both; it adds mainline compat
shims `cpif-compat.h`, `pcie-gs201-compat.c`). Its DT wiring is
**s5300-oriented**: `shm_ipc.c` looks up `compatible = "samsung,s5300-modem"`;
`zumapro-tegu.dts` has the s5300 modem node with stock control lines;
`zumapro-komodo.dts` has NO modem node — there is no working omamobile s5400
reference today. omamobile cpif vs stock s5400 diffs: `modem_ctrl_s5100.c`
1111 lines, `link_rx_pktproc.c` 363, `s51xx_pcie.c` 323, `link_device.c` 271,
`shm_ipc.c` 104 (mostly DT glue adaptation), `modem_main.c` 46.

Porting path for stallion (API/dependency-qualified, not a wholesale Android
cpif port): extend the EXISTING omamobile cpif with an s5400 variant — the
s5400 stock deltas (PCIe shim exynos, cp_pmic, partial-reset GPIO, RX pktproc
changes) reconciled into omamobile's already-mainline-adapted files, plus a
stallion modem DT node taking control lines from stock's cpif dtsi (same
method the tegu node used). The bulk of the IPC framework is already
mainline-clean in omamobile's tree.

NOT established: modem firmware protocol (radio image not analyzed; not
re-downloaded per scope decision). Binary firmware claims remain UNKNOWN.
Radio-adjacent userspace (`vendor.google.radioext@1.0-service`) is among the 6
differing binaries.

## Touch: ft3658 (tegu) vs ft3683u (stallion)

Same `focaltech_*` framework, chip-specific core: `focaltech_core.c` 2093 diff
lines, `focaltech_core.h` 349, `focaltech_ex_fun.c` 1022, `focaltech_spi.c`
38 (transport near-identical). ft3683u adds `focaltech_goog.c` and a new
message-type enum absent from ft3658: `TOUCH_PROTOCOL_v2 (0x02)`,
`TOUCH_EXTRA_MSG (0x08)`, `TOUCH_PEN (0x0B)`, `TOUCH_GESTURE (0x80)`,
`TOUCH_FW_INIT (0x81)`, `TOUCH_DEFAULT_HI_RES (0x82)` — evidence the chip
RECOGNIZES additional report formats; which mode a retail unit actually
selects is a config/runtime fact, not established here. Shipped-module truth
matches: `focal_touch.ko` stallion-only, `syna_touch.ko` tegu-only.
Effort: adapt omamobile's mainline `focaltech_ft3658.c` with ft3683u init,
report handling, fw-update flow from downstream sources; exact report
descriptor and scaling need device testing.

## Panels

tegu dir: `panel-gs-tg4a/b/c.c`; stallion dir: `panel-gs-staea.c` only; zero
shared files. `display/common/panels` holds only `panel-gs-simple.c`, so
stallion's tg4b/tg4c DT alternates rely on the tegu-dir sources. staea: 1514
lines / 156 hex cmd bytes; tg4c: 1441 / 247. Mainline (derekross): tg4c yes
(via tegu), staea no. Per-unit panel unknown until read from the device.

## Unchanged silicon

Wi-Fi/BT BCM4383 and GPS BCM47765 on both — though `wpa_supplicant` and the
gnss binaries are among the 6 differing service binaries (build/config-level;
interface strings identical in sampled checks).

## Effort summary

| Subsystem | Delta (evidence) | Path | Risk |
| --- | --- | --- | --- |
| Kernel DT | stallion DTS draft compiles clean | tegu DTS + downstream stallion DT | low |
| Modem | same SBD/SHM wire family; omamobile cpif is s5300-wired, no s5400 reference | extend omamobile cpif with s5400 variant + stallion DT node | high |
| Touch | new report formats; 2k-line core diff | adapt mainline ft3658 driver | medium |
| Panel | no shared files; staea no mainline driver | new mainline panel driver (or unit has tg4c) | medium |
| Charging | stallion = rt9471+ln8282 (binary truth) | keep disabled until grounded | high if wrong (safety) |
| Vendor HAL services | 51/57 binaries identical; vintf identical | userspace mostly reusable | low |
| Wi-Fi/BT/GPS | same chips; gnss/wpa binaries differ | reuse tegu path, verify firmware | low-medium |

## Limits

- No disassembly-level RE; binary claims are hash/symbol/string/vermagic
  level.
- Modem firmware (radio image) not analyzed.
- AIDL/vintf identity is framework-interface evidence, not hardware-protocol
  evidence — in both directions.
- Per-unit facts (panel, touch chip, product ID) unknown until read from the
  actual device.
- Build success against the Nura kernel is not a bootability claim.
