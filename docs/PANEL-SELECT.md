# Stallion panel selection: verified stock behaviour and port design

San's direction (2026-11-29, via main): if the stock 10a HAL supports a
panel, the port supports it too. The missing unit panel ID is not a reason
to omit display. This file records what the stock display stack actually
does and how the port reproduces it without guessing.

## What the stock 10a display stack supports

Three panels, selected at runtime, none hardwired:

| panel | label (connector dtsi) | stock driver | lines |
|-------|------------------------|--------------|-------|
| staea | `google-staea` | `gm/display/panels/stallion/panel-gs-staea.c` | 1514 |
| tg4b  | `google-tg4b`  | `gm/display/panels/tegu/panel-gs-tg4b.c` | 828 |
| tg4c  | `google-tg4c`  | `gm/display/panels/tegu/panel-gs-tg4c.c` | 1441 |

Sources: `zuma-stallion-connector.dtsi` lines 15-74 (gs_connector with
panel@0 staea, panel@1 tg4b, panel@2 tg4c, panel@3 samsung-emul), and
`zuma-stallion-common-touch.dtsi` line 98
(`goog,panel_map = <&google_gs_staea 1>, <&google_gs_tg4b 1>, <&google_gs_tg4c 1>;`
for touch firmware selection). `vendor_kernel_boot.modules.load` loads
`panel-gs-staea.ko` early (docs/BOOT-LAYOUT.md), consistent with runtime
selection among the three.

All three panels share rails and reset (connector dtsi, each panel node):
vci `m_ldo14_reg`, vddi `s_bucka_reg`, vddd `disp_vddd` + `gpp21 5`,
reset `gpp0 0`.

## How stock selects the panel (verified in source)

1. **Selection is by bootloader cmdline name.** `gs_drm_connector.c`
   line 40: `panel_name` is a module parameter (settable on the kernel
   cmdline, e.g. `exynos_drm.panel_name=dsim0:google-tg4c.2d008004`).
   `parse_panel_name()` (line 596) → `get_panel_name()` (line 536)
   matches the `dsimX:` prefix against the connector index and returns
   `preferred_panel`; `dsim_get_panel_id()` (line 569) splits the
   optional `.xxxxxx` / `.xxxxxxxx` hex suffix into
   `gs_connector->panel_id`; `connector_add_mipi_dsi_device()` registers
   a DSI device for exactly the named driver. Only that panel probes.
2. **Hardware DDIC read is verification/metadata, not selection.** Every
   panel driver's probe reads the hardware id after power-on, and probe
   fails only if the DCS *read* fails, never on content:
   - staea: `staea_read_id()` — unlock `FF AA 55 A5 81`, DCS read `0xF2`
     11 bytes (`staea_DDIC_ID_LEN 11`), relock `FF AA 55 A5 00`;
   - tg4b: `tg4b_read_id()` — DCS read `0xF2` 8 bytes
     (`TG4B_DDIC_ID_LEN 8`);
   - tg4c: `tg4c_read_id()` — same unlock/read-0xF2/relock pattern,
     11 bytes (`TG4C_DDIC_ID_LEN 11`).
   The bytes go to `bin2hex(ctx->panel_id, ...)` as metadata (sysfs /
   panel_extinfo). No stock code compares them against expected values.
   The gs_panel framework default (`gs_panel_read_id()`,
   `PANEL_ID_REG_DEFAULT 0xA1`, 13 bytes, offset 6, len 7) is **not used**
   by any of the three stallion panels — all override `read_id`.
   (An earlier report of mine said tg4b/tg4c read a default reg 0x04;
   that was wrong. 0x04/0xDA-DC appear only in the in-tree tg4c port's
   own ID method, see below.)
3. **Bootloader hex suffix is also metadata.** `gs_panel.c` lines
   1792-1800: `gs_connector->panel_id` (the cmdline suffix) feeds
   `panel_extinfo` and `get_panel_rev()`; `INVALID_PANEL_ID` only logs
   "Invalid panel id passed from bootloader" and probing continues.
4. **No cmdline name → no panel.** `panel_name` defaults to
   `panel-gs-simple`; `get_panel_name()` requires the `dsimX:` prefix,
   so the default matches nothing → `-ENODEV`, display off. Stock never
   falls back to a guessed panel.

Consequence: the byte values that distinguish staea/tg4b ids are not in
the kernel sources (nothing compares them). For tg4c, grounded id values
exist in the in-tree port header (`panel-google-tg4c.c`): ID1 0x04,
ID2 0x80, ID3 0x00/0x40, bootloader suffixes `google-tg4c.2d008004` /
`google-tg4c.2d408004`. For staea and tg4b the id byte values are
UNKNOWN until read from a unit.

## Port design (drm/panel stack, this tree)

One stallion panel driver, `compatible = "google,stallion-panel"`, on the
single dsi0 panel node (mainline DSI binding binds one panel child):

1. Parse `exynos_drm.panel_name` from the kernel cmdline with the same
   grammar as stock (`dsim0:<label>[.<idhex>]`). Label → variant:
   `google-staea` / `google-tg4b` / `google-tg4c`. This is the stock
   selection path, not a new selector: if ABL appends its usual
   `panel_name` when booting a Nura boot image, selection works exactly
   as on stock.
2. A module parameter (e.g. `stallion_panel.name=`) may override the
   cmdline for development builds; it is dev-only and never enabled in
   release packaging.
3. Variant tables: modes + init sequences translated from the stock gs
   sources (`staea_init_cmds`, `tg4b_init_cmds`, and tg4c via the
   existing in-tree port's tables). Each translation ships with a
   harness diff of the ported command table against the stock
   `GS_DSI_CMD` arrays, same method as the touch driver.
4. Enable path: shared rails/reset per the connector dtsi, then the
   per-variant id read. tg4c keeps the in-tree port's positive check
   (0xDA/DB/DC + DDB; documented intentional delta from stock's
   unlock+0xF2). staea/tg4b perform the stock unlock+0xF2 read and log
   the bytes; content is not enforced because stock does not enforce it
   and the expected values are unknown. A failed read fails the panel,
   as in stock.
5. No cmdline name and no dev override → the driver registers no panel:
   display stays off and touch keeps working. An identified-but-mismatched
   hardware read (tg4c positive check) likewise refuses commands.
   A guessed panel is never driven with another panel's commands.

## Open items

- Translate `staea_init_cmds` + staea modes/DSC config (source: 1514-line
  stock driver; in-tree tg4c port is the compression pattern, 1441 → 507).
- Translate `tg4b_init_cmds` + tg4b modes.
- Harness: extract and diff command tables for each variant vs stock.
- Whether ABL appends `exynos_drm.panel_name` when booting a non-stock
  boot image: unverifiable until a unit boot. If it does not, the dev
  override is the only selector until the unit's label is read from
  stock Android (`/proc/cmdline` there shows it).
