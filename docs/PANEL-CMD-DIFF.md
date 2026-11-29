# Panel command surface: port vs stock, per variant

The panel-google-stallion driver takes over the panel the bootloader
already initialised and - as stock does at its first enable - replays
the variant's full init table over it. Each command it can send is
listed here against its stock source.

## Init tables (translated and byte-verified)

translate_panels.py parses the stock GS_DSI_CMD / GS_DSI_DELAY_CMD /
GS_DSI_REV_CMD / GS_DSI_DELAY_REV_CMD macros and emits the driver's
tables; the run verifies every emitted row's bytes equal the stock
macro's bytes. Results:

| variant | commands | with delays | rev-conditional | table sha256/16 |
|---------|----------|-------------|-----------------|-----------------|
| staea | 58 | 1 (120 ms, the sleep-out tail) | 2 | 015e4b568a3500f1 |
| tg4b | 54 | 1 (60 ms) | 0 | c9d1c74f95f1b6d1 |
| tg4c | 100 | 2 (180 ms total) | 64 | 54318befb44152d7 |

Rev-conditional rows carry the stock PANEL_REV_LT/GE/RANGE masks
(gs_panel/dcs_helper.h bit values). The revision comes from the
bootloader's cmdline id suffix exactly as stock decodes it
(dsim_get_panel_id byte order incl. the 6-hex pad, then each variant's
get_panel_rev build-code math; staea alone remaps rev 4->0 and 5->1);
an absent or unreadable id means PANEL_REV_LATEST, stock's own retail
fallback, which skips the prototype-only commands.

Replay timing: at probe after the ID step (stock's first-enable
equivalent; the panel is awake from the bootloader). Sleep in/out keeps
the registers, so later wakes send only sleep-out + the rate write.
Recovery: a failed command on a live panel marks its state unknown and
the next wake replays the init table instead of trusting the panel. Stock sources are the extracted google-modules
display drivers on the build host:

- staea: `gm/display/panels/stallion/panel-gs-staea.c` (1514 lines)
- tg4b:  `gm/display/panels/tegu/panel-gs-tg4b.c` (828 lines)
- tg4c:  `gm/display/panels/tegu/panel-gs-tg4c.c` (1441 lines); the port
  reuses the tegu port's translation (drivers/gpu/drm/panel/
  panel-google-tg4c.c), whose own header documents its provenance.

## Shared commands (identical in all three stock drivers)

| function | port sends | stock evidence |
|----------|-----------|----------------|
| sleep out | DCS 11h, then 120 ms | staea_init_cmds ends `GS_DSI_DELAY_CMD(120, MIPI_DCS_EXIT_SLEEP_MODE)`; the gs framework's sleep-in/out use the same DCS pair |
| sleep in  | DCS 10h, then 120 ms | gs framework default; tg4c port uses 120 ms |
| display on/off | DCS 29h / 28h (+100 ms) | gs framework default on/off |
| refresh rate | `2F 00` = 120 Hz, `2F 02` = 60 Hz | staea: init tail marks `GS_DSI_CMD(0x2F, 0x02)` as 60 Hz; tg4b: its refresh/brightness update writes `0x2F, 0x00` at 120 and `0x2F, 0x02` at 60; tg4c: tegu port, same values |
| brightness | DCS 51h, 2 bytes | staea init writes `51 0E F2` / `51 0F FE`; gs framework default brightness write is 51h |
| modes | 1080x2424, porch 32/12/16, 12/4/15, 60 Hz preferred + 120 Hz | identical `DRM_MODE_TIMING(...)` lines in all three stock drivers |

## tg4c variant

- Positive hardware ID check before any command: DCS DA/DB/DC + DDB
  start, accept ID1 0x04 with ID3 0x00 or 0x40 (the two stock builds
  google-tg4c.2d008004 / google-tg4c.2d408004 recorded by the tegu
  port). A panel that fails gets no commands.
- LHBM (fingerprint circle), tegu port logic: CMD2 page 2
  (`F0 55 AA 52 08 02`), `6F 07`, gamma set via `87 01..04` by
  brightness (thresholds 3628/2774/2186), on `87 05`, off `87 00`,
  3 s timeout; gated behind the allow_lhbm parameter, default off.
- Brightness limits: max 3628, default 1829 (tegu port; stock
  panel-gs-tg4c.c normal level range 1..3628).

## staea variant

- ID: stock `staea_read_id()` — CMD3 unlock `FF AA 55 A5 81`, DCS read
  0xF2, 11 bytes, relock `FF AA 55 A5 00`. Ported verbatim and logged.
  Not enforced: stock does not compare the bytes, and the values that
  distinguish staea from tg4b are not in any available source.
- Brightness limits: max 3826, default 1870 (stock staea_btr_configs,
  normal level range 1..3826, default_brightness 1870).
- LHBM/HBM: not implemented (omission). The fingerprint circle works
  without local HBM, without the brightness boost.

## tg4b variant

- ID: stock `tg4b_read_id()` — DCS read 0xF2, 8 bytes (no unlock in
  tg4b's read; the port sends the same unlock/relock around it as staea
  for uniformity — see "known delta" below). Logged, not enforced
  (same reason as staea).
- Brightness limits: max 3628, default 1816 (stock tg4b_btr_configs,
  normal level range 1..3628, default_brightness 1816).
- LHBM/HBM: not implemented (omission, as staea).

## Known deltas vs stock

1. tg4b's 0xF2 DDIC read is sent WITHOUT the CMD3 unlock/relock wrapper,
   exactly as stock tg4b_read_id does (staea and tg4c wrap, tg4b does
   not; this was briefly a deviation and now matches stock).
2. Stock's cmdline id suffix (`.2d008004`) is parsed for the label split
   but the hex value is metadata only, exactly as stock treats it
   (gs_panel.c panel_extinfo / get_panel_rev; INVALID_PANEL_ID is a
   debug log and probing continues).
3. Unimplemented stock features: HBM brightness range (levels above the
   normal max are never sent), IRC handling, AOD/LP 30 Hz modes, FFC
   updates, color/CIE calibration reads, ESD checks (the recovery path
   is command-failure-triggered re-init, not stock's periodic ESD
   polling), debugfs, factory test hooks. None of these block
   boot/display/touch operation.

## Not yet verified

- Behaviour on hardware: everything here is source-differential, no unit
  has run it. Whether ABL appends `exynos_drm.panel_name` when booting a
  non-stock boot image is unknown until a unit boot; if it does not, the
  development override parameter selects the panel instead.
- The staea/tg4b distinguishing ID byte values (log-only reads exist so
  a unit boot records them).
