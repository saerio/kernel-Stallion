# panel-harness: stock-vs-port differential for panel-google-stallion

Userspace harness that executes the real port driver
(panel-google-stallion.c, compiled unmodified) and a verbatim-extracted
stock staea model (gen_stock.py pulls functions brace-matched from the
stock sources under src/) against one mock DSI/gpio/regulator wire, and
diffs the event traces.

Build/run: ./run.sh (needs the stock sources under src/, not published;
see docs/HAL-COMPARE.md for where they come from). Scenarios:
s1-normal, s2-fail-init <write-index>, s3-refuse-reads.

## Trace event classes

- W<n> <hex>  - DSI write, n = global write/read index, payload bytes
- R<n> <reg>:<len> - DSI read
- D <us>      - delay (usleep_range/msleep)
- G <pin>=<v> - gpio (reset line)
- PWR <rail>=<0|1> dly=<ms> - regulator enable/disable

## What equality means here (precise)

RAW equality: byte-for-byte identical trace files. This is the primary
result metric. As of the 2026-11-29 checkpoint, s1 RAW traces differ by
exactly 18 event lines, enumerated completely below, and nothing else:

  1. 3x stock prepare block: PWR vddi=1, PWR vci=1, PWR vddd=1, D 11000
  2. 3x stock unprepare block: G reset=0, PWR vddd=0, PWR vci=0,
     PWR vddi=0, D 1000

Note (2) contains a GPIO event: stock drives the reset line LOW at
unprepare (part of its power-off sequence); the port holds reset high
because it never powers the panel down. This is a real output-state
difference, grouped with the rail events because it is part of the same
retained-rails limitation, not because it is a DSI event.

NORMALIZED equality: RAW traces minus exactly the event classes above
(PWR lines, the two rail-settle delays D 11000/D 1000 that directly
follow rail operations, and the unprepare-time G reset=0). No other
event class is excluded. All W, R, reset-toggle G events inside
enable/disable, and all other D delays are compared. s1 and s3 are
NORMALIZED-identical; s2 is NORMALIZED-identical during every
enable/disable and differs between a failed enable and the next one
(stock pipes brightness/rate writes into a panel of unknown state; the
port withholds them until a clean enable - the port's only intentional
behavioral addition, it tracks errors stock cannot report).

## Scope of the accepted finding

Normal-path DSI equivalence for the covered scenarios: staea variant,
revision MP (56 of 58 init rows; the 2 non-MP rows are mask-verified,
not executed), enable/disable/brightness/mode-change/first-enable
reads/error injection/read-refusal. NOT covered: tg4b/tg4c executed
differential (their tables are verified by extraction only), LP/AOD
modes, HBM/IRC paths, and everything that requires hardware: actual
panel behavior, suspend power, fingerprint.
