# FT3683U probe/init vs stock (source-grounded comparison)

Stock sequence from fts_ts_probe_entry (focaltech_core.c) + fts_spi probe
(focaltech_spi.c), FT3683U downstream tree. Port sequence from
drivers/input/touchscreen/focaltech_ft3683u.c probe.

| Step | Stock | Port | Status |
| --- | --- | --- | --- |
| DT parse | fts_parse_dt (display-coords 10x, mm2px, irq/reset gpios, supplies, fw name) | of properties: touchscreen-size, reset gpio, vdd/avdd, 20 MHz | intentional delta (pixel domain) |
| Input device | fts_input_init + input_register_device, before gpio/power | registered before IRQ request (fixed; was after) | match |
| GPIO / supplies | fts_gpio_configure, fts_power_source_init; incell power owned by display | avdd+vdd enabled, reset held asserted | port enables supplies unconditionally; incell stock leaves power to the display - documented delta |
| Reset + chip id | fts_reset_proc (fw reset reg 0xb6, gpio pulse, 200ms settle) + fts_get_ic_information, up to 3 tries | same loop added: 0xb6 write, 20ms, gpio pulse, 200ms, wait_ready poll (25x20ms) | match (added) |
| Firmware version | read in ic info | read after chip id | match |
| IRQ | fts_irq_registration, after all init | devm_request_threaded_irq, after input_register (fixed) | match |
| FW upgrade | fts_fwupg_init: async workqueue after IRQ, conditional version compare, probe completes regardless | not implemented; chip runs from own flash | documented omission |

## Suspend/resume (fts_ts_suspend/resume, is_incell)

Stock incell: suspend = disable IRQ, write power-mode sleep (0xa5=0x03),
release all contacts; power stays on (display owns it). Resume = release
all, wait_tp_to_valid (poll chip id, resets on -EIO), recover modes,
enable IRQ. Port: same shape (suspend: IRQ off, 0xa5=0x03, release all;
resume: release all, poll chip id 25x20ms, IRQ on). Not ported: gesture
wake, ESD check, mode recovery (glove/cover/charger), resume/suspend
workqueues, fb/DRM notifier integration - suspend/resume here is plain
PM sleep ops, not display-panel-synchronized.

## Not compared / unverified

- Actual signal timing on hardware (scope-level).
- Regulator electrical constraints (voltages come from the DT, match
  stock dtsi names VLDO25M/VLDO4M).
- Behavior when the display panel driver is absent (stock assumes the
  panel powers the rail in incell).
- 0xb6 firmware-reset register semantics are taken from stock source;
  not verified against a datasheet.
