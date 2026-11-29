# hl7132 differential harness (stallion / Pixel 10a Nura port)

Runs the ported HL7132 charge-pump driver (`../../../../` kernel tree
`drivers/power/supply/hl7132_charger.c`, here `../../hl7132_charger.c`) and the
verbatim-extracted stock functions (`stock_model.c`, from the Pixel 10a stock
`hl7132_charger.c`) side by side against one mocked regmap/register file, and
compares operation traces, register state and return codes.

Build & run (host gcc, no kernel build needed). Exit 0 = PASS:

    HL_DRIVER=../hl7132_charger.c ./run.sh

HL_DRIVER defaults to `../hl7132_charger.c`; point it at the driver source
(`drivers/power/supply/hl7132_charger.c` in a kernel tree with patch series
0001-0007 applied, or extracted from patch 0004 with 0005-0007 on top).

## How it works
- `kapi.h` + `mock.c`: minimal kernel API stubs (regmap, power_supply, gpiod,
  device properties) backed by a POR-accurate HL7132 register file (0x00-0x2a)
  with soft-reset emulation; every register op and msleep is recorded as a
  trace token (`R/W/U/B/Z`).
- `stock_model.c`: the stock driver's `hl7132_hw_init`, `hl7132_hw_ping`,
  `hl7132_read_adc`, `hl7132_set_vbat_reg`, `hl7132_set_input_current`,
  `hl7132_get_charging_enabled`, `hl7132_set_charging`, `hl7132_check_state`,
  copied verbatim (verified by `check-verbatim.sh`) and compiled with
  `-Dstatic=` + symbol renames. Built with `init_sleep=1000` (stock pdata
  default).
- Both objects see the same mock, so identical behavior must produce identical
  traces.

## Scenarios
- S1: init-sequence trace equality (ported `hl7132_probe` init prefix vs stock
  `hl7132_hw_init`), sleep tokens normalised.
- S2: device-ID mismatch handling.
- S3: protection-threshold mismatch rejected by both (`-EINVAL`).
- S4: DT limit programming (vbat 4.6 V, iin 2 A, fsw 750 kHz).
- S5: charge enable/disable trace equality including stock's CTRL_0 read-back.
- S6: charging-active reporting from scripted INT_STS_A.
- S7: fault-IRQ register dump vs stock `hl7132_check_state`; S7b ADC conversion
  equality.

## Verified equivalences
- Init sequence: identical register ops in identical order (soft reset, CTRL_2
  confirm reads, ID check, TS protection setup, IBAT OCP replication, 5
  protection-threshold checks, TS_TEMP unmask + flag clear, ADC channel mask,
  ADC enable).
- Charge enable/disable: identical traces including read-back.
- Charging-state detection and VBAT ADC conversion: equal values.
- Fault dump covers exactly stock's INT..STATUS_C block.

## Documented deltas (asserted, not ignored)
1. Init sleep: stock 1000+20 ms (pdata default), port 100+20 ms (HW-guide
   minimum). Register-invisible.
2. iin programming: stock `set_input_current()` rounds the request up by one
   PD step and then adds one more (2 A request -> 0x16 = 2.1 A); the port
   programs the exact clamp (0x14 = 2.0 A). The port is on the conservative
   side. (Stock's runtime PPS path needs the headroom; static DT programming
   does not.)
3. Stock `hl7132_hw_init` swallows a device-ID mismatch: `hw_ping()` fails but
   `hw_init` returns `ret` (0) from the earlier successful read, so stock
   continues with a non-HL7132. The port fails probe with `-ENODEV`. The same
   swallowed-`ret` pattern exists in stock's soft-reset confirm. The port is
   strictly safer; on real HL7132 hardware both paths proceed identically.
4. Stock `hl7132_check_state` additionally reads six ADC channels after the
   fault block; the port reports the same fault registers and notifies
   userspace instead.
5. Stock's PPS state machine (`hl7132_set_charging_enabled`, timer work) is
   driven by google_charger/google_cpm and is out of scope here; it arrives
   with the cpm/PPS vendoring work.

## Known port bug found by review while building this harness
`hl7132_hw_init`'s flag-clear read passes `&ret` as the value buffer,
clobbering the return code (harmless in practice: the register value is never
negative, but the real error code is lost). Fix staged for the next patch.
