# FT3683U differential harness

Runs the actual ported driver (`drivers/input/touchscreen/focaltech_ft3683u.c`,
compiled with stub kernel APIs and `-Dstatic=`) side by side with the stock
FocalTech downstream code, and diffs their SPI framing and input-event output
on identical synthetic frames.

Stock side (`stock_model.c`) is a verbatim extraction from the downstream
sources, not a re-implementation:

- `fts_input_report_key`, `fts_input_report_b`, `fts_read_parse_touchdata`
  from `focaltech_core.c` (brace-balanced function extraction)
- touch etype enum and report macros from `focaltech_core.h`
- `crckermit`, `rdata_check`, SPI frame build from `focaltech_spi.c`
- `GOOGLE_REPORT_TIMESTAMP_MODE 1` from `focaltech_config.h`

Mock SPI (`harness.c`) answers register reads (chip id 0x90 / fw 0x11),
computes CRC-16/KERMIT over the payload, stamps each 90-byte frame with a
monotonically increasing firmware-style timestamp (bytes 84-87, big-endian),
and can corrupt the CRC. Stock and ported sides always parse byte-identical
frames.

Scenarios:

- S0: probe/init op trace with chip id 0x90; rejection of a 0x56 id
- S1: SPI frame build equality (1-byte and 90-byte reads, incl. the 4-byte
  DMA alignment datalen adjustment for transfers over 64 bytes)
- S2: CRC accept/reject on both sides
- S3: TOUCH_PROTOCOL_v2 decode (20-bit pixel*16 coords)
- S4: v2 contact lifecycle: down, absent-slot release, explicit up,
  all-0xff recovery frame releasing everything
- S5: TOUCH_DEFAULT decode (6-byte records, id >= 10 sentinel termination)
- S6: corrupt frames dropped: default DOWN with header count 0, v2 count 15
- S7: slots absent from a frame are released (bitmask diff)
- S8: duplicate firmware timestamp drops the whole frame
- S9: SPI retry (stock SPI_RETRY_NUMBER semantics): one corrupt CRC is
  retried and decoded; three bad attempts in a row fail the read silently
- S10: suspend writes the power-mode sleep register (0xa5=0x03) and
  releases all contacts; resume polls the chip id until it answers

S9/S10 exercise the ported driver's read-retry loop, register-write path
and PM handlers against the stock semantics documented in focaltech_spi.c
(fts_spi_transfer_buf) and focaltech_core.c (fts_ts_suspend/resume,
is_incell branch). The stock side of the harness does not execute those
stock functions; the comparison is source-grounded, not differential.

Build and run (host gcc; point FT_DRIVER at the driver source):

    FT_DRIVER=../focaltech_ft3683u.c ./run.sh

All 40 checks pass. `S3c` documents the intentional coordinate-domain delta:
stock reports 10x coordinates (DT display-coords 10800x24240, mm2px 17),
the port reports pixels (touchscreen-size 1080x2424).
