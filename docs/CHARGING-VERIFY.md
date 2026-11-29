# MAX77779 charging protection analysis (stallion)

Status 2026-11-29. Question: does the minimal mainline driver plus factory
OTP defaults reproduce stock's charging protections? Compared: mainline
drivers/power/supply/max77779_charger.c (401 lines) against stock's
downstream max77779_charger.c (3844 lines, google-modules/bms branch 16),
the register header max77779_0227_v2.h, and the stock DT
(zuma-max777xx.dtsi, zuma-stallion-*.dtsi).

## What the mainline driver does

- probe reads CHG_CNFG_00 and NEVER writes it: found in BUCK-only (0x4)
  it reports CHARGE_BEHAVIOUR inhibit; found in CHG_BUCK (0x5) it reports
  auto; anything else is warned about. The driver alone cannot energize
  charging - the mode the chip was left in (OTP, bootloader, adapter
  autostart) decides.
- The only write path is CHARGE_BEHAVIOUR: auto -> mode 0x5
  (charger+buck), inhibit -> mode 0x4 (buck only).
- Status/charge-type come from CHG_INT_OK + CHG_DETAILS_01, polled every
  10 s. No IRQ thread. CNFG_09 (CHGIN_ILIM) and CNFG_02 (CHGCC) are
  reported read-only.
- No DT properties consumed, no limits programmed, no watchdog, no
  thermal handling.

## Register defaults and OTP shadow

From max77779_0227_v2.h (all marked "OTP:SHADOW, Reset_Type:O", i.e.
power-on values come from per-unit OTP programming):

- CNFG_00 mode: register-map POR 0x4 = buck only, charger off.
- CNFG_02 CHGCC (fast-charge current, 6-bit): POR 0x07.
- CNFG_04 CHG_CV_PRM (battery CV, 6-bit): POR 0x14.
- CNFG_09 CHGIN_ILIM (7-bit) + NO_AUTOIBUS: POR 0x13.
- CNFG_15 WDTEN: POR 0 = charger watchdog off.

The published header carries no uA/uV step formulas for CHGCC,
CHG_CV_PRM or CHGIN_ILIM. Programming concrete current/voltage limits
needs the datasheet or a register dump of the unit's OTP. Open item;
do not guess values.

## Watchdog: parity with stock

The stock downstream driver hard-codes wden = false ("TODO: read from
DT"); the tickle path (WDTCLR) exists only for DC charging when enabled.
Stock ships with the charger watchdog OFF, so Nura not petting it is
parity, not a regression. The COP watchdog belongs to the HL7132/cpm
path, not the main charger.

## Temperature

- Hardware JEITA: the charger reports JEITA as a charge-off reason
  (CHGR_DTLS_OFF_JEITA); thresholds are chip/OTP-configured on the THM
  pin. The downstream driver never programs JEITA thresholds, so this
  protection is hardware on both stock and Nura.
- Software protections stock adds on top, all ABSENT in Nura:
  google_battery battery-defend (stallion: trigger 40 C, resume 30 C),
  temperature/SOC-dependent CC/CV from the profile tables, adaptive
  charging (aacr/aafv), and the thermal current budgets
  (google_charger/cpm mdis tables). Without them, charging runs at
  static OTP limits with hardware JEITA as the only thermal backstop.

## Current/voltage limits

- Stock DT does NOT program charge current or CV for the max77779 (node
  props are psy-name, chg-term-voltage 4400 mV feeding the MSC_LAST
  votable, thm2-monitor, usb-mon, wlc controls). Runtime values come from
  google_bms profile tables through cpm/gvotable.
- The OTP shadow is therefore the per-unit factory baseline for current,
  CV and input limit, and under Nura that baseline governs unchanged.

## What remains unverified (the gate)

1. The actual OTP shadow values on the unit (unknowable from source;
   needs a register dump on device or Google's OTP data).
2. Whether the chip autostarts charging on adapter attach under OTP. If
   it does, enabling the DT node could energize charging at OTP baseline
   without software supervision.
3. The hardware JEITA threshold configuration on this unit.
4. Whether losing battery-defend matters at OTP limits; stock treats bd
   as protection, not only longevity.

Until resolved: charger@69 stays status="disabled" in runnable releases,
and so does hl7132@5e. The ported HL7132 driver additionally defaults to
inhibit even when bound.

## HL7132 hardware protections (verified at init by the ported driver)

The ported driver (patch 0004) mirrors the stock init: soft reset with
CTRL_2 reset-verify, device ID 0x5 check, TS protection enable with the
stock threshold defaults, IBAT OCP disable (per the HW guide), and a
probe-failing verification of the VBAT_OVP/IIN_OCP/IIN_UCP/TRACK_OV/
TRACK_UV default protection thresholds. The watchdog stays disabled,
matching the stock default after soft reset. Static limits from the
stock stallion DT: vbat_reg 4.6 V, switching-frequency value 3. Not
ported: PPS/PD negotiation, cpm routing, thermal budgets, IRQ-driven
fault response (the irq is a max77779_sgpio line absent from this tree),
adaptive tables. Enabling "auto" from userspace would run an open-loop
pump on static limits with hardware protections only - unverified, and
unreachable while the node stays disabled.
