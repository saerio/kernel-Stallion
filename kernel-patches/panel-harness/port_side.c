/* port_side.c: port driver + harness wrappers in one TU (statics visible) */
#include "kapi.h"

/* extra stubs the driver needs */
struct work_struct { int dummy; };
#define to_delayed_work(w) ((struct delayed_work *)(w))
struct workqueue_struct_ { int x; };
struct workqueue_struct_ *system_wq;
static inline int mod_delayed_work(void *wq, struct delayed_work *w, unsigned long j)
{ (void)wq; (void)w; (void)j; return 0; }
static inline void *bl_get_data(struct backlight_device *bl) { return bl->dev.drvdata; }

char *saved_command_line = "exynos_drm.panel_name=google-staea.3500a040";

#include "port_driver.c"

/* ---- wrappers for the harness ---- */
static struct mipi_dsi_device pw_dsi;
static struct device pw_dev;
static struct gpio_desc pw_reset = { .name = "reset", .value = 1 };
static struct regulator pw_vci = { .name = "vci" };
static struct regulator pw_vddi = { .name = "vddi" };
static struct regulator pw_vddd = { .name = "vddd" };
static struct stallion_panel pw_ctx_store;

struct stallion_panel *pw_setup_staea(void)
{
	struct stallion_panel *ctx = &pw_ctx_store;
	memset(ctx, 0, sizeof(*ctx));
	memset(&pw_dsi, 0, sizeof(pw_dsi));
	pw_dev.name = "port-staea";
	pw_dsi.dev = pw_dev;
	ctx->dsi = &pw_dsi;
	ctx->desc = &stallion_variants[0]; /* google-staea */
	ctx->hz = 60;
	ctx->brightness = ctx->desc->default_brightness;
	ctx->panel_rev = 1U << 12; /* PANEL_REV_MP, san's unit */
	ctx->reset_gpio = &pw_reset;
	ctx->vci = &pw_vci;
	ctx->vddi = &pw_vddi;
	ctx->vddd = &pw_vddd;
	ctx->panel.dev = &pw_dev;
	mutex_lock(&ctx->lock); mutex_unlock(&ctx->lock);
	return ctx;
}

int pw_prepare(struct stallion_panel *c) { return stallion_prepare(&c->panel); }
int pw_enable(struct stallion_panel *c) { return stallion_enable(&c->panel); }
int pw_disable(struct stallion_panel *c) { return stallion_disable(&c->panel); }
int pw_unprepare(struct stallion_panel *c) { return stallion_unprepare(&c->panel); }
int pw_set_rate(struct stallion_panel *c, unsigned int hz) { return stallion_set_refresh_rate(&c->panel, hz); }
int pw_brightness(struct stallion_panel *c, u16 br)
{
	static struct backlight_device bl;
	bl.props.brightness = br;
	bl.dev.drvdata = c;
	return stallion_bl_update_status(&bl);
}
