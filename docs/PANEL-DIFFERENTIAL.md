# Panel differential: port vs stock (checkpoint 2026-11-29)

Method: userspace harness executing the committed driver against
verbatim-extracted stock staea code over a shared mock DSI/gpio/
regulator wire. Sources and traces: kernel-patches/panel-harness/.
Unit context: san's staea, id 3500a040 = revision MP.

Accepted finding: normal-path DSI equivalence for the covered staea MP
scenarios (enable, brightness 1870/100/3826, 60<->120 Hz, disable,
re-enable, mid-init write failure, host read refusal). With Phase B
(regulator lifecycle, below), s1-normal and s3-refuse-reads are
RAW-identical to the stock model including the rail/regulator blocks
and the unprepare-time reset-low (0 diff lines, 216 and 176 events).
s2-fail-init keeps the documented intentional post-failure divergence
(see panel-harness/README.md). Mock event matching is not hardware
proof; no hardware has run this code.

## Fixes this differential produced

1. Brightness <= 255 now writes 0x51 with a 2-byte BE payload (stock
   staea_set_brightness semantics); the _large helper wrote 1 byte.
2. Init-table write failures: the port now attempts every row and
   finishes the enable (frequency/dimming/display-on) exactly like
   stock, keeping the first error only for its own state tracking.
3. First-enable reads follow gs_panel_first_enable_helper one-for-one:
   extinfo stops at the first failed register, read_id runs regardless,
   panel_init only when read_id succeeds, and the block is retried at
   the next enable under the same conditions stock retries.
4. First enable now performs the stock staea_lhbm_brightness_init gamma
   readback (log-only; staea LHBM itself remains unimplemented, so the
   local-HBM brightness boost is absent; fingerprint functionality
   under the port is unestablished).

## Regulator lifecycle implemented (Phase B, 2026-11-29 02:20 UTC)

prepare/unprepare now run the stock staea reg_ctrl sequences and the
unprepare-time reset-low:

- prepare: enable VDDI, VCI, VDDD, then 11 ms (panel-gs-staea.c
  reg_ctrl; regulator_enable on an already-on rail is a refcount, the
  always-on VDDI is never physically gated).
- unprepare: reset low first (stock _gs_panel_set_power(false)), then
  VDDD, VCI, VDDI, then 1 ms.
- probe claims vci/vddi/vddd (devm_regulator_get) and takes over the
  rails the bootloader left up, so the first unprepare balances and
  the regulator core's late cleanup cannot cut VCI/VDDD under a live
  panel.

New support code, grounded in Google's GPL zuma kernel sources
(s2mpg14-regulator.c, s2mpg15-regulator.c and their register headers,
via the AOSP mirror repo kernel_google-modules_soc_gs-zuma):

- Nura's s2mps11.c had no s2mpg14 LDO14M and no s2mpg15 BUCKA
  descriptor, and the Nura mfd headers lacked their register
  constants. Added: LDO14M at 0x38 (voltage group 5: 1.8 V + 63 x
  25 mV, enable BIT(7)) and BUCKA OUT 0x2a / CTRL 0x29 (group 2:
  600 mV + 255 x 12.5 mV, enable bits 7:6). Every pre-existing Nura
  register value was cross-checked against Google's headers first and
  matches exactly.
- DT: panel_vci (ldo14m, 3.1 V fixed, panel-exclusive as on stock),
  panel_vddi (bucka, 1.7-2.1 V, regulator-always-on exactly as stock's
  s_bucka_reg), disp_vddd (fixed regulator on gpp21 pin 4,
  enable-active-high, regulator-boot-on as stock), and the panel
  node's vci/vddi/vddd supply refs.

Key stock finding: stock declares BUCKA (VDDI) regulator-always-on -
even stock never physically gates VDDI. On stock it is shared with the
audio codecs' VA-supply (zumapro-stallion-audio-common.dtsi); the Nura
DT's TAS2572 amps declare no supply, so the panel is bucka's only
declared consumer here, and always-on keeps that sharing question
moot.

Unresolved hardware assumptions (nothing measured on a unit):

1. The LDO14M selector for 3.1 V is written from Google's group-5
   table (selector 52); that the hardware decodes it as 3.1 V is
   source-grounded but unverified on unit.
2. The unprepare power-down and system-suspend behaviour of VCI/VDDD
   have never run on hardware; suspend draw is unmeasured.
3. VDDI stays physically on at all times (regulator-always-on), as on
   stock.
4. Mock trace equality (s1/s3) covers control flow only, not
   electrical behaviour.

Error paths reviewed after the mainline-style check: prepare unwinds a
partial enable (a failed VCI or VDDD enable releases the rails already
taken); probe unwinds a partial bootloader-takeover the same way, and a
late probe failure after a successful takeover deliberately keeps the
references, because the bootloader left the panel running and holding
the rails on is the safe state. Harness scenario s4-prepare-fail-{vddi,
vci,vddd} injects each enable failure and asserts balanced
enable/disable counts plus the error return (all three pass; s1/s3
unchanged, s2 divergence unchanged).

Build: build-tree commit 38a0bd30b, Image sha256
7ebb3f78d5969aca0a8664f0e8b587fa78598b20d747986eb642a3ffabc62f8e,
dtb carries ldo14m/bucka/disp-vddd and the panel supply refs
(dtc-verified).
