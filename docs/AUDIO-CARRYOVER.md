# Audio carryover (stallion)

Status: scoped 2026-11-29, not implemented. Donor support EXISTS. An earlier
assessment ("no audio/mic in the donor tree") was wrong: it checked
`zumapro-komodo.dts` (model string: Pixel 9 Pro XL) and missed
`zumapro-tegu.dts` (Pixel 9a) and the in-tree AoC driver stack. Our kernel
base is linux-omamobile @ ffd33b7dd (2026-11-23), the same project whose
device matrix lists 9a Speakers/mics "Works".

## Already in the kernel base

- `drivers/soc/google/aoc/`: AoC core (`google,zumapro-aoc`), `mailbox-wc`,
  and the ALSA card driver (`aoc_alsa_card.c`, platform driver matching
  `google-aoc-snd-card`, registered from module_init; needs a DT node with
  that compatible to probe).
- `drivers/soc/google/gsa.c`, `cpif/` (modem, s5300 only), `gnssif_spi`.
- `sound/soc/codecs/tas2781-*`: binds the amps (`ti,tas2572`,`ti,tas2781`).
- `zumapro-tegu.dts` (9a): `&aoc` enabled (`aoc-tegu.bin`), AoC mailboxes,
  TAS2572 amps top@0x48 / bottom@0x49.
- `zumapro-stallion.dts` (ours, patch 0001): `&aoc` + mailboxes already
  enabled (`aoc-tegu.bin`, stock board-id 0x60b02, rev 0x10000, gnss-type 2,
  sensor supplies).

## What stallion still needs

1. DT: the `google-aoc-snd-card` node, TAS2572 amp nodes, DAI/clock wiring,
   mic config. Neither our base revision nor current linux-omamobile master
   carries the card node in-tree; the working nura recipe is
   luisyr1/komodo-postmarketos kernel patches 0019-0021 (DT audio, speakers,
   AoC sound card) plus aoc-alsa fixes 0022-0023. Hardware truth for stallion:
   stock `zumapro-stallion-audio-common-tas2572.dtsi` (tas25xx@0x48, irq/rst
   pinctrls, TDM0 rx/tx), `zumapro-stallion-audio-common.dtsi`,
   `zumapro-stallion-audio.dtsi`, and the SoC-family
   `zumapro-ripcurrentpro-audio.dtsi` (defines `aoc_snd_card`).
2. Microphones: three PDM mics wired to the AoC, not the AP; capture via the
   AoC card's capture device (komodo milestone 6 verified `EP1 capture`,
   mic id 0, closed-loop tone test).
3. Firmware: the AoC image is a signed Google blob (`aoc-tegu.bin` on tegu;
   confirm stallion's name from the stock image when implementing). Extract
   from the unit's own factory image at install time; never publish it.
   The amps run WITHOUT TI protection firmware/calibration in every nura /
   omamobile bring-up so far: keep a hard volume ceiling (komodo used minimal
   gain, omamobile caps at -10 dB). Speakers can be damaged without it.
4. Userspace: komodo's `scripts/audio/` (komodo-aoc-start, komodo-audio.conf,
   komodo-first-tone.sh) + alsa-utils; omamobile uses PipeWire + a UCM profile
   (omarchy-mobile PR #44) with the AoC started at boot by
   omamobile-device-tegu.

## Sensors note

Sensors ride the same AoC (omamobile 9a: accelerometer/light/proximity/
compass/gyro "Works" via AoC + sensor proxy). Stallion's `&aoc` is already
enabled, so sensors are carryover too, not new driver work.
