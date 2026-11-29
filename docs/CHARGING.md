# Charging on stallion (Pixel 10a)

Status 2026-11-29. Sources: factory-image extractions of CP4A.261105.040.A1
(tegu and stallion) under /root/hal-compare, downstream dtsi copies under
/root/hal-compare/src/dev/google, and the module-load metadata cited in
docs/BOOT-LAYOUT.md.

## Userspace (HAL) layer: identical to tegu

All five charging-related service binaries are byte-identical between the
tegu and stallion factory images:

- google_battery-service
- google_battery.ekf.service
- battery_mitigation
- wireless_charger.service-default
- wireless_charger-default

They drive the generic google_bms sysfs interface
(/sys/class/power_supply/battery/*, including the aacr/aact/aafv/bd/bpst
adaptive-charging controls). The interface is chip-agnostic; all
device-specific behavior lives in the kernel drivers and their DT profile
data. Identical userspace says nothing about identical charging behavior;
behavior comes from the layers below.

## Stock kernel control path

Common to both devices: MAX77779 TCPC + buck main-charger (I2C charger@69)
+ fuel gauge (fuel-gauge@36, 2 mΩ shunt), USB-PD input. (Stallion's 5 mΩ
shunt in zumapro-stallion-pmic.dtsi belongs to the top-speaker rail
monitor, s_ext6_rail, not the fuel gauge.)

Routing: google_cpm ("google,cpm", zuma-charging.dtsi) picks between
"main-charger" (max77779, out-0) and "dc-mains" (out-1) and applies
thermal current budgets (zuma-stallion-charging-common.dtsi: mdis-out0 up
to 4.0 A, mdis-out1 up to 6.0 A; the budget table matches tegu's
thermal-mitigation-budgets).

The fast-charge leg differs per device:

| | tegu (Pixel 9a) | stallion (Pixel 10a) |
| --- | --- | --- |
| Direct-charge IC | RT9471 buck charger | HL7132 switched-cap charge pump |
| DT | zumapro-buck-charge-rt9471.dtsi, enabled | zumapro-charge-pump-hl7132.dtsi, enabled (mp chain) |
| Early module | rt9471_charger.ko (vendor_kernel_boot) | hl7132.ko (vendor_kernel_boot) |
| Later module | hl7132.ko (vendor_dlkm; auxiliary, no DT node) | rt9471_charger.ko + ln8282_regulator.ko (vendor_dlkm; auxiliary, no DT nodes) |

Early load matches each device's enabled DT node; it supports the
configured path but does not prove primary-vs-auxiliary hardware operation.

Stock stallion HL7132 wiring (zumapro-charge-pump-hl7132.dtsi, recorded for
the future port): hsi2c_10 @ 400 kHz, address 0x5e, compatible "hl,hl7132",
psy name "dc-mains", vbat_reg 4.6 V, input-itopoff 500 mA, switching
frequency 980 kHz, irq-gpio <&max77779_sgpio 6 ACTIVE_LOW>, ntc-threshold 0
(disabled), usb-port-tz "usbc-therm-adc", bound to google_cpm. The driver
is PPS/PD-integrated (power supplies hl7132-battery,
hl7132-charger-monitor, hl7132-mains; pd_online / pps_stage state).

Battery profiles (zuma-stallion-battery.dtsi, consumed by google_bms, not
by any driver in the Nura tree): 5000 mAh; chg-cv-limits
<4200000 4300000 4350000 4400000 4500000>; chg-temp-limits
<0 100 200 440 460 480 550>; cc-limits up to 120 (tegu max 100); topoff
250-500 mA; aacr/aafv adaptive tables for batt-ids 1/4/17/20 (ATL/LWN);
battery-defend trigger 40 C, resume 30 C. Fuel-gauge model
STA5_ATL_3837_G1, model-version 2, nDesignCap/nFullCAP 0x081d (tegu:
BC79_TG4_2mOhm, 0x07fc), with different QR/RCOMP/TempCo/IChgTerm values.

## What the Nura port does

- max77779 buck main-charger: node present, GATED OFF (status disabled)
  pending the protection verification in docs/CHARGING-VERIFY.md. The
  minimal mainline driver consumes no profile tables (nothing is copied
  from tegu) and, key probe fact, never writes the mode register, so the
  driver alone cannot energize charging; the OTP/bootloader mode decides.
- Fuel gauge: read-only (max77779_battery), shunt 2000 µΩ matching stock.
- TCPC sink limited to 5 V / 3 A, as on tegu.
- HL7132 charge pump: minimal control driver ported (patch 0004) plus a
  DT node on hsi2c10, status disabled. The driver runs the stock hardware
  init sequence (soft reset, ID check, TS protection, protection-threshold
  verification), programs static stock limits (vbat_reg 4.6 V, fsw 3),
  exposes read-only VBAT/IIN telemetry, and gates the pump behind a
  charge-behaviour control that defaults to inhibit. No PPS/PD, no
  google_cpm routing, no thermal budgets, no IRQ fault response (the irq
  is a max77779_sgpio line not in this tree). Full stock wiring recorded
  above.
- google_cpm / google_bms / PPS: not ported. Consequences vs stock: no
  HL7132 fast charging, no PPS negotiation, no adaptive charging
  (aacr/aafv), no battery-defend, no charge-pump thermal budgets. Charging
  happens at the main-charger's OTP-default limits.

## HL7132 port status and remaining stack

The stock driver lives in kernel/google-modules/bms (AOSP):
hl7132_charger.c (~5100 lines), hl7132_charger.h, hl7132_gbms_pps.c,
hl7132_regs.h. It is deeply integrated with the google_bms stack:
google_bms.h, gbms_power_supply.h, google_dc_pps.h, gvotable, logbuffer,
and google_cpm. Mirrors: GrapheneOS-Archive/kernel_google-modules_bms
(branch 16); LineageOS gs-6.1 google-modules carries a stallion-specific
".bms-stallion" variant (Gerrit changes 477986, 493795), the most
stallion-accurate starting point for the rest of the stack. There is no
mainline equivalent.

First milestone landed as patch 0004 (see "What the Nura port does").
Still missing for real fast charging: google_cpm routing, google_dc_pps /
PPS negotiation, thermal budget voting (gvotable), battery-defend and the
supervision state machine; an in-tree max77779_sgpio expander for the irq
line; hardware validation.

## Verification status

- Charging activation is gated at two levels: charger@69 and hl7132@5e
  both ship status disabled, and the HL7132 driver defaults to inhibit
  even when bound.
- The HL7132 driver compiles (CONFIG_CHARGER_HL7132=m); DT compiles:
  exynos/google/zumapro-stallion.dtb builds clean.
- No hardware validation. Images remain NOT FOR FLASH.
- OTP-default charging on stallion hardware is unverified; the expectation
  (buck charging within the factory-programmed envelope) follows the tegu
  pattern. Do not claim stock charge-speed or thermal-behavior parity.

## 2026-11-29: MAX77779 PMIC chain + HL7132 interrupt (kernel 735d8fa3e, patch 0005)

Stock-derived port of the MAX77779 IF-PMIC support chain from
google-modules/bms: core MFD + i2c glue, the nested interrupt
controller, and the SGPIO expander. The HL7132's stock interrupt line
is SGPIO pin 6; our DT wires it identically (hl7132,irq-gpio on the
hl7132 node, pmic@66 on hsi2c6 with pmic_irq + sgpio children,
if_pmic_irq pin gpa8-0). pmic@66 is status okay - infrastructure only,
it exposes interrupt/GPIO lines and cannot energize charging. Both
charger nodes remain disabled.

Forward-port adaptations (documented in the kernel commit): post-6.3
i2c probe signature, of_gpio API removed upstream -> fwnode gpiod
lookup (gpiolib's foo-gpio fallback matches the stock property
names), irq_domain_add_linear -> irq_domain_create_linear, void
remove(), gpio_chip fwnode, int-returning .set. Deliberate omissions:
the unused google_bms.h include and the stock pinctrl child (input-only
use needs no pinmux control).

hl7132_charger now reports interrupts the way stock does: dump of the
INT..STATUS_C register block (stock hl7132_check_state path) plus a
power_supply notification. Shutoff remains with the chip's hardware
protections, same as stock.

Correction: the earlier claim that .shutdown clearing CHG_EN means the
pump "can never be left running across a reboot" was wrong - crash or
hard reset paths never run .shutdown. The driver comment now says so;
the hardware protections are the backstop on those paths.

## 2026-11-29: HL7132 differential harness + patch 0007

`kernel-patches/hl7132-diff/` runs the ported driver side by side with eight
verbatim-extracted stock functions against a POR-accurate mocked register
file and diffs the operation traces. All seven scenario groups pass:
init-sequence register ops identical (sleeps normalised: stock waits
1000+20 ms, the port the HW-guide minimum 100+20 ms), charge enable/disable
traces identical including stock's CTRL_0 read-back, charging-state reporting
and VBAT ADC conversion equal, and the fault-IRQ dump matches stock
`hl7132_check_state`'s INT..STATUS_C block.

Qualifications: scenario-trace equality against mocks is not wire-identical
charging on hardware and not a safety proof. Documented deltas: stock's
runtime iin path leaves TWO 50 mA steps of headroom (the port clamps exactly,
the conservative side); stock reads six extra ADC channels on faults (the
port reports the fault registers and notifies userspace instead); on a
device-ID mismatch stock's `hl7132_hw_init` returns success on that specific
path (it reuses `ret` from a prior successful read), while the port fails
probe with -ENODEV.

Patch 0007 fixes the bug the harness review caught: the INT flag-clear read
clobbered the return code.

Correction: patch 0006's commit message said stock adds "one extra step" of
iin headroom; the harness-verified delta is two steps.
