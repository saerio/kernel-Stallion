# HAL / protocol comparison: tegu (Pixel 9a) vs stallion (Pixel 10a)

Status: DRAFT — binary sections pending stallion extraction completion.
Purpose: ground the Nura (postmarketOS) port effort estimate in actual stock
HAL/driver differences, not SoC-spec reasoning.

## Method and provenance

- Factory images: BOTH devices on the **same build** `CP4A.261105.040.A1`
  (Nov 2026), so version drift between images is eliminated at the top level.
  Per-component versions are fingerprinted separately (vermagic, build strings)
  because a matching build ID does not prove every HAL version matches.
- tegu: `tegu-cp4a.261105.040.a1-factory-c2c4d4f6.zip`, sha256
  `c2c4d4f64f0c33a1a1737af17517a4eacb9910e42c579327bcc484707fcf7bb9` — full-hash
  verified OK after download.
- stallion: `stallion-cp4a.261105.040.a1-factory-45cdadb1.zip`, sha256
  `45cdadb1e34b4dd4462069a36c131ebe3a05d9d4be5f567f9cd61b7c69d5dbe8` —
  full-hash verified OK after download.
- Hash provenance limit: both hashes come from LineageOS Gerrit change 513398
  (vendor vars update) and match the 8-hex prefix in Google's official
  dl.google.com URLs. They are NOT read from a Google-published checksum page
  (that page is JS-gated and was not captured).
- Driver sources: LineageOS mirror
  `android_kernel_google_gs-6.1_google-modules`, branch `lineage-24.0` —
  single branch for both devices, so source diffs below carry no version drift.
- Retained payloads (private, analysis only, never published): all
  `/vendor/bin/hw` service binaries, all `vendor_dlkm` stock kernel modules,
  vintf manifest, init rc files, subsystem-scoped vendor libs/firmware, plus a
  sha256 inventory (`keep.sha256`) per device.

## Stock kernel modules vs the Nura kernel

All 61 retained tegu stock `.ko` files carry vermagic
`6.1.172-android14-11-ga63f728c2f5f-ab16432953 SMP preempt mod_unload
modversions aarch64`. The Nura kernel base (derekross/linux-omamobile, pinned
ffd33b7) is 7.3-rc6-zumapro. Module loading checks vermagic plus per-symbol
modversions CRCs; both mismatch here. Consequence: these stock vendor modules
cannot be loaded on the Nura kernel as-is. This is an ABI-evidence statement,
not a claim that only the exact 6.1.172 build could work — any kernel built to
the matching GKI ABI with matching symbol CRCs would accept them. Practical
conclusion for the port: every needed driver must be built from source against
the Nura kernel; there is no stock-module reuse shortcut.

## Modem: Exynos s5300 (tegu) vs s5400 (stallion) — cpif host drivers

File-level diff of `radio/samsung/s5300` vs `radio/samsung/s5400`
(84 comparable files):

- 46 files byte-identical, 28 differ (1830 changed lines total),
  10 s5300-only, 3 s5400-only.
- s5400-only: `cp_pmic.c`, `cp_pmic.h`, `cpif_pcie_shim_exynos.h`.
- s5300-only: `dit.c`, `dit_hal.c/h`, `dit_net.c/h` (DIT offload engine),
  `link_ctrlmsg_iosm.c/h`, `modem_argos_notifier.c`, `exynos-modem-ctrl.h`,
  `boot_device_spi.c/h`, `bootdump_io_device.c`, `modem_toe_device.c/h`
  (partial list).

Wire-protocol evidence (the part that decides whether the IPC protocol changed):

- `shm_ipc.c` (shared-memory IPC core): **byte-identical**.
- `link_device_memory_sbd.c` (SBD queue/descriptor engine): differs by exactly
  one include path line.
- `link_device_memory.h`: ifdef shuffle only.
- `modem_v1.h`: one added GPIO enum entry (`CP_GPIO_AP2CP_PARTIAL_RST_N`).
- `s51xx_pcie.h`: diff present (register/MSI handling), not yet line-classified.

Control-plane deltas (host-side management, not wire format):

- `modem_ctrl_s5100.c` (924 diff lines): adds partial-reset GPIO handling,
  cp_pmic integration, MSI-space debug dump, throughput-monitor thresholds.
  Power-on/off/reset sequencing glue.
- `link_rx_pktproc.c` (219), `s51xx_pcie.c` (199), `link_device.c` (118):
  RX packet path and PCIe link management changes.

Interpretation (qualified): the AP↔CP shared-memory wire protocol is the same
SBD/SHM framework on both modems; the s5400 deltas concentrate in power/reset
control, PCIe shim, and RX packet processing. Porting path: bring the **s5400
cpif tree** (not s5300) forward as an out-of-tree module against the Nura
kernel, as the komodo port did for its own modem generation. NOT established:
the modem *firmware* protocol (the radio image was not retained; per decision,
no re-download for inventory alone). Binary firmware protocol claims remain
UNKNOWN.

## Touch: FocalTech ft3658 (tegu) vs ft3683u (stallion)

Same `focaltech_*` driver framework, chip-specific core:

- `focaltech_core.c`: 2093 diff lines. `focaltech_core.h`: 349.
  `focaltech_ex_fun.c`: 1022. Test infra: ~1700. `focaltech_spi.c`: 38
  (transport essentially unchanged).
- ft3683u adds `focaltech_goog.c` (Google glue) and a new report/message-type
  enum absent from ft3658: `TOUCH_PROTOCOL_v2 (0x02)`, `TOUCH_EXTRA_MSG
  (0x08)`, `TOUCH_PEN (0x0B)`, `TOUCH_GESTURE (0x80)`, `TOUCH_FW_INIT (0x81)`,
  `TOUCH_DEFAULT_HI_RES (0x82)`. ft3658 uses a simpler mode enum
  (`MODE_NORMAL_IDLE`, `MODE_LOW_POWER_IDLE`, ...). This is evidence the
  **report protocol changed**, not just initialization.
- omamobile's mainline driver (`focaltech_ft3658.c`, derekross tree) covers
  ft3658, a different chip. Effort: adapt it with ft3683u init sequence,
  report-format handling, and firmware-update flow from the downstream
  ft3683u sources. Unknown until device testing or register-level trace:
  exact report descriptor and coordinate scaling on retail units.

## Panels

- tegu device dir: `panel-gs-tg4a/b/c.c`. stallion device dir:
  `panel-gs-staea.c` only. Zero shared files between the device dirs.
- stallion's touch DT panel_map references tg4b/tg4c as alternates; those
  sources exist only in the tegu dir (no `display/common/panels` copy —
  that dir holds only `panel-gs-simple.c`).
- Sizes: staea 1514 lines / 156 hex command bytes; tg4c 1441 / 247.
  Different DSI init command sets — expected for different panels.
- Mainline coverage (derekross tree): tg4c yes (via tegu), staea no.
- Per-unit panel selection is NOT knowable from these sources; it requires
  reading the actual device. Production selection traced only as far as the
  DT overlay include chain.

## Charging / battery

- **Correction (retracts earlier uniqueness claim): HL7132 charge pump ships
  on BOTH devices** — tegu's stock dlkm contains `hl7132.ko` alongside
  `max77729_uic.ko`, `max77729_charger.ko`, `max77779-fwupdate.ko`. Source:
  `.bms/` and `.bms-stallion/` in the google-modules tree
  (`hl7132_charger.c`, `hl7132_gbms_pps.c`).
- The charging CONFIG diff between devices is therefore about profiles and
  wiring, not about a stallion-unique pump.
- Port DT keeps the charger node DISABLED until stallion's own battery
  profiles and the HL7132 path are grounded. Do not enable with copied tegu
  profiles.

## Shared, unchanged silicon (no port delta expected)

- Wi-Fi/BT: Broadcom BCM4383 on both.
- GPS: Broadcom BCM47765 on both.

## HAL services / AIDL (binary comparison)

PENDING stallion extraction. Planned: vintf manifest version diff, hw-service
set diff, `getInterfaceHash`/`getInterfaceVersion` string extraction from
paired service binaries. Limit: AIDL interface version/hash equality is a
*framework interface* statement only; it says nothing about the hardware
protocol behind the HAL. Unequal AIDL ≠ changed wire protocol; equal AIDL ≠
unchanged wire protocol.

## Effort summary (grounded in the above)

| Subsystem | Delta size (evidence) | Porting path | Risk |
| --- | --- | --- | --- |
| Kernel DT | stallion DTS draft compiles clean | tegu DTS + stallion downstream DT | low |
| Modem | same SBD/SHM wire protocol; control-plane additions | port s5400 cpif out-of-tree | medium-high (runtime validation needed) |
| Touch | new report protocol enum + 2k-line core diff | adapt mainline ft3658 driver w/ ft3683u flow | medium |
| Panel | no shared files; staea has no mainline driver | new mainline panel driver (or unit ships tg4c) | medium |
| Charging | HL7132 on both; profiles differ | keep disabled until grounded | high if wrong (safety) |
| Wi-Fi/BT/GPS | same chips | reuse tegu path | low-medium (firmware) |

## Limits of this analysis

- No disassembly-level reverse engineering of firmware protocols was done;
  binary claims are symbol/string/vermagic level.
- Modem firmware (radio image) not analyzed.
- Per-unit facts (panel, touch chip, product ID) stay unknown until read from
  the actual device.
- Build success of any driver against the Nura kernel is not a bootability
  claim.
