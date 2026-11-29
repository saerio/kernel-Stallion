#ifndef STOCK_ENV_H
#define STOCK_ENV_H
/* Minimal gs_panel environment for the extracted stock model.
 * Field names and semantics follow gs_panel.h / panel-gs-staea.c.
 * Extraction targets use only what is defined here.
 */
#include "kapi.h"

/* ---- rev bits: verbatim from dcs_helper.h (included below) ---- */

/* ---- timing ---- */
typedef s64 ktime_t;
static inline ktime_t ktime_get(void) { return 0; }
static inline ktime_t ktime_sub(ktime_t a, ktime_t b) { return a - b; }
static inline ktime_t ktime_add_us(ktime_t a, u64 us) { return a + us; }
#define GS_VREFRESH_TO_PERIOD_USEC(v) (1000000 / (v))
static inline u32 mult_frac(u32 x, u32 num, u32 den) { return (u32)(((u64)x * num) / den); }

/* ---- enums (verbatim names) ---- */
enum gs_hbm_mode { GS_HBM_OFF = 0, GS_HBM_ON_IRC_ON, GS_HBM_ON_IRC_OFF, GS_HBM_STATE_MAX };
#define GS_IS_HBM_ON(m) ((m) == GS_HBM_ON_IRC_ON || (m) == GS_HBM_ON_IRC_OFF)
#define GS_IS_HBM_ON_IRC_OFF(m) ((m) == GS_HBM_ON_IRC_OFF)
enum glocal_hbm_state { GLOCAL_HBM_DISABLED = 0, GLOCAL_HBM_ENABLED };
enum gcabc_mode { GCABC_OFF = 0 };
enum panel_reset_timing {
	PANEL_RESET_TIMING_HIGH = 0,
	PANEL_RESET_TIMING_LOW,
	PANEL_RESET_TIMING_INIT,
	PANEL_RESET_TIMING_COUNT
};
enum panel_reg_id {
	PANEL_REG_ID_INVALID = 0,
	PANEL_REG_ID_VCI,
	PANEL_REG_ID_VDDI,
	PANEL_REG_ID_VDDD,
	PANEL_REG_ID_VDDR_EN,
	PANEL_REG_ID_VDDR,
	PANEL_REG_ID_AVDD,
	PANEL_REG_ID_AVEE,
	PANEL_REG_ID_MAX
};
#define PANEL_REG_COUNT 8
#define IS_VALID_PANEL_REG_ID(id) ((id) > PANEL_REG_ID_INVALID && (id) < PANEL_REG_ID_MAX)

struct panel_reg_ctrl {
	enum panel_reg_id id;
	u32 post_delay_ms;
};
struct gs_panel_reg_ctrl_desc {
	struct panel_reg_ctrl reg_ctrl_enable[PANEL_REG_COUNT];
	struct panel_reg_ctrl reg_ctrl_post_enable[PANEL_REG_COUNT];
	struct panel_reg_ctrl reg_ctrl_pre_disable[PANEL_REG_COUNT];
	struct panel_reg_ctrl reg_ctrl_disable[PANEL_REG_COUNT];
};

/* ---- modes ---- */
struct gs_mode_info { bool is_lp_mode; };
struct gs_panel_mode {
	struct drm_display_mode mode;
	struct gs_mode_info gs_mode;
};
struct gs_panel_mode_array {
	const u32 num_modes;
	const struct gs_panel_mode modes[];
};
/* same math as stock DRM_MODE_TIMING (and the port's STALLION_MODE) */
#define DRM_MODE_TIMING(hz, hd, hfp, hsw, hbp, vd, vfp, vsw, vbp) \
	{ .clock = ((hd) + (hfp) + (hsw) + (hbp)) * ((vd) + (vfp) + (vsw) + (vbp)) * (hz) / 1000, \
	  .hdisplay = (hd), .hsync_start = (hd) + (hfp), .hsync_end = (hd) + (hfp) + (hsw), \
	  .htotal = (hd) + (hfp) + (hsw) + (hbp), \
	  .vdisplay = (vd), .vsync_start = (vd) + (vfp), .vsync_end = (vd) + (vfp) + (vsw), \
	  .vtotal = (vd) + (vfp) + (vsw) + (vbp), .width_mm = 64, .height_mm = 145 }

/* ---- panel structs ---- */
struct gs_panel;
struct gs_panel_funcs {
	int (*read_extinfo)(struct gs_panel *ctx);
	void (*get_panel_rev)(struct gs_panel *ctx, u32 id);
	int (*read_id)(struct gs_panel *ctx);
	void (*panel_init)(struct gs_panel *ctx);
	void (*run_normal_mode_work)(struct gs_panel *ctx);
	void (*set_local_hbm_mode)(struct gs_panel *ctx, bool en);
	void (*set_hbm_mode)(struct gs_panel *ctx, enum gs_hbm_mode m);
	void (*set_binned_lp)(struct gs_panel *ctx, u16 br);
	void (*mode_set)(struct gs_panel *ctx, const struct gs_panel_mode *pmode);
};
struct gs_panel_desc {
	const int reset_timing_ms[PANEL_RESET_TIMING_COUNT];
	const struct gs_dsi_cmdset *off_cmdset;
	const struct gs_panel_mode_array *modes;
	const struct gs_panel_reg_ctrl_desc *reg_ctrl_desc;
	const struct gs_panel_funcs *gs_panel_func;
};

struct gs_panel {
	struct device *dev;
	struct drm_panel base;
	const struct gs_panel_desc *desc;
	bool initialized;
	int trace_pid;
	char panel_extinfo[16];
	char panel_id[32];
	u32 panel_rev;
	bool enabled;
	const struct gs_panel_mode *current_mode;
	struct {
		struct regulator *vci, *vddd, *vddi, *vddr_en, *vddr, *avdd, *avee;
		u32 avdd_uV, avee_uV;
	} regulator;
	struct {
		struct gpio_desc *reset_gpio;
		struct gpio_desc *enable_gpio;
		bool keep_reset_high;
	} gpio;
	struct {
		enum glocal_hbm_state effective_state;
		enum glocal_hbm_state requested_state;
	} lhbm;
	enum gs_hbm_mode hbm_mode;
	bool dimming_on;
	struct {
		bool self_refresh_active;
		int panel_idle_vrefresh;
	} idle_data;
	enum gcabc_mode cabc_mode;
	bool ssc_en;
	struct {
		void *touch_dev;
		bool attached;
		unsigned int retry_count;
	} touch_bridge_data;
	struct mutex mode_lock;
	struct backlight_device *bl;
	struct {
		ktime_t idle_exit_dimming_delay_ts;
	} timestamps;
	int dsi_hs_clk_mbps;
	struct delayed_work normal_mode_work;
	unsigned int normal_mode_work_delay_ms;
};

/* staea private: LHBM gamma tables only (the rest is unused by the model) */
#define LHBM_BRT_REG_LEN 2
enum staea_lhbm_brt { LHBM_R = 0, LHBM_G, LHBM_B, LHBM_BRT_MAX };
enum staea_lhbm_brt_group {
	LHBM_BRT_GRP_0 = 0, LHBM_BRT_GRP_1, LHBM_BRT_GRP_2,
	LHBM_BRT_GRP_3, LHBM_BRT_GRP_4, LHBM_BRT_GRP_5, LHBM_BRT_GRP_MAX
};
#define LHBM_BRT_LEN (LHBM_BRT_MAX * LHBM_BRT_REG_LEN)
enum staea_lhbm_brt_overdrive_group {
	LHBM_OVERDRIVE_GRP_0_NIT = 0, LHBM_OVERDRIVE_GRP_1_NIT,
	LHBM_OVERDRIVE_GRP_5_NIT, LHBM_OVERDRIVE_GRP_25_NIT,
	LHBM_OVERDRIVE_GRP_150_NIT, LHBM_OVERDRIVE_GRP_300_NIT,
	LHBM_OVERDRIVE_GRP_IRC_OFF, LHBM_OVERDRIVE_GRP_MAX
};
struct staea_lhbm_ctl {
	u8 brt_normal[LHBM_BRT_GRP_MAX][LHBM_BRT_LEN];
	u8 brt_overdrive[LHBM_OVERDRIVE_GRP_MAX][LHBM_BRT_GRP_MAX][LHBM_BRT_LEN];
	bool hist_roi_configured;
};
struct staea_panel {
	struct gs_panel base;
	struct staea_lhbm_ctl lhbm_ctl;
	int cal_read_type;
};
#define to_spanel(ctx) container_of(ctx, struct staea_panel, base)

/* ---- inline helpers (verbatim or near-verbatim from gs_panel.h) ---- */
#define gs_panel_has_func(ctx, func) \
		((ctx) && ((ctx)->desc) && ((ctx)->desc->gs_panel_func) \
		 && ((ctx)->desc->gs_panel_func->func))

static inline bool gs_is_local_hbm_disabled(struct gs_panel *ctx)
{
	return (ctx->lhbm.effective_state == GLOCAL_HBM_DISABLED);
}
static inline bool gs_is_panel_active(struct gs_panel *ctx) { return ctx->enabled; }
static inline bool gs_is_panel_enabled(struct gs_panel *ctx) { return ctx->enabled; }

static inline void gs_panel_send_cmdset(struct gs_panel *ctx, const struct gs_dsi_cmdset *cmdset)
{
	struct mipi_dsi_device *dsi = to_mipi_dsi_device(ctx->dev);
	gs_dsi_send_cmdset(dsi, cmdset, ctx->panel_rev);
}
static inline int gs_dcs_set_brightness(struct gs_panel *ctx, u16 br)
{
	struct mipi_dsi_device *dsi = to_mipi_dsi_device(ctx->dev);
	return mipi_dsi_dcs_set_display_brightness(dsi, br);
}

void panel_update_lhbm(struct gs_panel *ctx); /* harness stub */
void gs_panel_get_panel_rev(struct gs_panel *ctx, u32 rev); /* harness stub (rev preset in tests) */
int gs_panel_first_enable_helper(struct gs_panel *ctx);
void gs_panel_reset_helper(struct gs_panel *ctx);
void gs_panel_set_lp_mode_helper(struct gs_panel *ctx, const struct gs_panel_mode *pmode); /* stub */
#define gs_drm_mode_te_freq(m) (0)

/* extinfo registers: verbatim from gs_panel.c */
static const char ext_info_regs[] = { 0xDA, 0xDB, 0xDC, 0xA1 };
#define EXT_INFO_SIZE ARRAY_SIZE(ext_info_regs)

#define PROJECT "staea"
#define WIDTH_MM 64
#define HEIGHT_MM 145

#endif
