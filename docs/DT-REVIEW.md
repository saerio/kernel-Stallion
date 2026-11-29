# Stallion DT review (zumapro-stallion.dts, patch 0001 + touch update)

Reviewed against the stock facts established in HAL-COMPARE.md. Sources are
the stock dtsi files under /root/hal-compare/src/dev/google/stallion/dts/ on
CT320 and the downstream driver tree. Nothing here is verified on hardware.

## Matches stock

- Touch: `focaltech,ft3683u` on &spi20, 20 MHz, IRQ gpn0-0, reset gpp1-1,
  supplies touch-vdd (VLDO25M) / touch-avdd (VLDO4M), size 1080x2424. Matches
  zuma-stallion-common-touch.dtsi (spi_20, 20 MHz, gpn0-0, gpp1-1, VLDO25M,
  VLDO4M). Port uses pixel-domain size instead of stock display-coords
  10800x24240 + mm2px 17 (intentional, see harness README).
- Touch regulators ldo4m/ldo25m declared on the main PMIC.
- dtbo overlay carries board_id 0x61306 rev 0x10000 (google
  zumapro-stallion-mp.dts). Empty overlay, changes nothing in the base DTB.
- DTB builds clean: exynos/google/zumapro-stallion.dtb.

## Deliberately off / incomplete (first-light scope)

- Panel: dsi0 okay but the panel node is commented out. Stock maps three
  panels via goog,panel_map (staea, tg4b, tg4c); only tg4c has a driver in
  this tree (panel-google-tg4c.c, as tegu). Display will not light up until
  the unit's panel is identified and, if it is staea or tg4b, a driver is
  ported.
- Charger: max77779 buck main-charger present but gated off pending the
  protection verification in docs/CHARGING-VERIFY.md. HL7132 minimal
  control driver ported (patch 0004; node disabled, inhibit default), no
  PPS/cpm/thermal stack. Full stock wiring in docs/CHARGING.md.
- Modem (Exynos s5400): disabled, no cpif work per plan.
- udfps regulator commented out (fingerprint not in scope).

## Open verification items (no hardware access)

- Touch IRQ flags: port uses IRQ_TYPE_LEVEL_LOW; confirm against the stock
  dtsi interrupt flags for spi_20's touch node.
- soc_compatible tuples in the DTB: presence-checked only in
  scripts/mkimages.sh; pin the exact stallion tuples against retail docs.
- DRAM size/configuration: not yet checked against retail SKUs.

## Reads needed from a real unit before flashing

1. Panel id (stock Android sysfs / panel_map index) - picks staea/tg4b/tg4c.
2. Touch chip id and firmware version (stock touchscreen sysfs) - confirms
   the 0x90 FT3683U variant and whether the stock fw upgrade path matters.
3. Board id/rev as the bootloader reports it - confirms the dtbo
   0x61306/0x10000 match (ABL matching rule itself is an omamobile/komodo
   claim, unverified for stallion).
4. AVB rollback index of the installed stock build - the mkimages.sh
   AVB_ROLLBACK_INDEX must stay <= stock.
5. Partition sizes from the unit's GPT - replaces the komodo-derived
   PART_SIZE values in scripts/mkimages.sh.
6. Stock vbmeta os_version/security_patch - confirm the 17.0.0 / 2026-11
   values carried over from the komodo layout (same build train
   CP4A.261105.040.A1, still unverified for stallion).
