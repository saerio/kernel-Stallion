# Panel differential: port vs stock (checkpoint 2026-11-29)

Method: userspace harness executing the committed driver against
verbatim-extracted stock staea code over a shared mock DSI/gpio/
regulator wire. Sources and traces: kernel-patches/panel-harness/.
Unit context: san's staea, id 3500a040 = revision MP.

Accepted finding: normal-path DSI equivalence for the covered staea MP
scenarios (enable, brightness 1870/100/3826, 60<->120 Hz, disable,
re-enable, mid-init write failure, host read refusal). This is NOT
full-lifecycle equivalence: the raw traces differ by the rail/regulator
blocks and the unprepare-time reset-low (see panel-harness/README.md
for the exact excluded event classes), and fault-path state handling
differs as documented there.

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

## Retained rails: interim limitation (not hardware-proven)

The port keeps the panel supplies (VCI/VDDI/VDDD) as the bootloader set
them; prepare/unprepare are no-ops, so the raw traces show stock's rail
events with no port counterpart. Consequences are NOT established by
mock DCS matching: suspend power draw and any functional effect of
leaving the rails up are unverified until measured on unit. No hardware
proof exists either way.

Grounded supply facts (stock DT): VDDI = BUCKA (s2mpg1x), shared with
the audio codecs (VA-supply x2 in zumapro-stallion-audio-common.dtsi);
VCI = LDO14M 3.1 V, panel-exclusive; VDDD = disp-vddd gpio regulator
(gpp21 4), display-domain. Stock disables all three at unprepare;
BUCKA is only safe to gate through regulator refcounting with the
audio consumers declared.

Follow-up (accepted scope): implement the stock regulator lifecycle in
the port - declare ldo14m/bucka PMIC subnodes and the disp-vddd gpio
regulator in the DT, add panel supply refs (vci/vddi/vddd) and the
audio VA-supply refs needed for shared-supply accounting, claim the
regulators in probe, and run stock's reg_ctrl enable/disable sequences
in prepare/unprepare, including the unprepare-time reset-low. Open
hardware assumption to verify on unit: the audio codec drivers must
bind for BUCKA refcounting to protect audio when the panel unpreps.
