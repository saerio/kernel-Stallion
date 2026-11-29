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
data. Identical userspace says nothing about identical charging behavior —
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

- max77779 buck main-charger: ENABLED (charger@69, no status override).
  Same deliberately minimal driver story as tegu: the chip runs under its
  factory OTP defaults; the mainline max77779_charger driver only reports
  status and exposes CHARGE_BEHAVIOUR (auto/inhibit). It consumes none of
  the profile tables above, so nothing is copied from tegu — the OTP
  defaults are the per-unit factory programming.
- Fuel gauge: read-only (max77779_battery), shunt 2000 µΩ matching stock.
- TCPC sink limited to 5 V / 3 A, as on tegu.
- HL7132 charge pump: NOT ported. No node in the port DT (the stock node's
  bus hsi2c_10 and its irq via max77779_sgpio do not exist in the
  omamobile tree). Full stock wiring recorded above.
- google_cpm / google_bms / PPS: not ported. Consequences vs stock: no
  HL7132 fast charging, no PPS negotiation, no adaptive charging
  (aacr/aafv), no battery-defend, no charge-pump thermal budgets. Charging
  happens at the main-charger's OTP-default limits.

## HL7132 port sizing (deferred)

The stock driver lives in kernel/google-modules/bms (AOSP):
hl7132_charger.c (~5100 lines), hl7132_charger.h, hl7132_gbms_pps.c,
hl7132_regs.h. It is deeply integrated with the google_bms stack:
google_bms.h, gbms_power_supply.h, google_dc_pps.h, gvotable, logbuffer,
and google_cpm. Mirrors: GrapheneOS-Archive/kernel_google-modules_bms
(branch 16); LineageOS gs-6.1 google-modules carries a stallion-specific
".bms-stallion" variant (Gerrit changes 477986, 493795), the most
stallion-accurate starting point when this leg is taken on. There is no
mainline equivalent.

## Verification status

- DT compiles: exynos/google/zumapro-stallion.dtb builds clean.
- No hardware validation. Images remain NOT FOR FLASH.
- OTP-default charging on stallion hardware is unverified; the expectation
  (buck charging within the factory-programmed envelope) follows the tegu
  pattern. Do not claim stock charge-speed or thermal-behavior parity.
