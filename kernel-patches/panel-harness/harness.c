/* harness.c: trace sinks, mock DSI, stock world setup, scenario runner */
#include "kapi.h"
#include "dcs_helper_stock.h"
#include "stock_env.h"

/* ---------- trace ---------- */
static FILE *trace_out;
static unsigned long write_idx;

void trace_open(const char *path) { trace_out = fopen(path, "w"); write_idx = 0; }
void trace_close(void) { if (trace_out) fclose(trace_out); trace_out = NULL; }
static void tracef(const char *fmt, ...)
{
	va_list ap;
	if (!trace_out) return;
	va_start(ap, fmt);
	vfprintf(trace_out, fmt, ap);
	va_end(ap);
	fputc('\n', trace_out);
}

int mock_fail_write_at;
int mock_refuse_reads;
const char *mock_reg_fail;

void trace_dsi_write(const u8 *buf, size_t len)
{
	size_t i;
	write_idx++;
	if ((long)len <= 0) { tracef("W%lu EMPTY", write_idx); return; }
	if (mock_fail_write_at == (int)write_idx) {
		tracef("W%lu FAIL len=%zu", write_idx, len);
		return;
	}
	char line[512]; int n = snprintf(line, sizeof(line), "W%lu ", write_idx);
	for (i = 0; i < len && n < (int)sizeof(line) - 8; i++)
		n += snprintf(line + n, sizeof(line) - n, "%02x", buf[i]);
	tracef("%s", line);
}
void trace_dsi_read(u8 reg, size_t len) { write_idx++; tracef("R%lu %02x:%zu", write_idx, reg, len); }
void trace_delay_us(unsigned long us) { tracef("D %lu", us); }
void trace_gpio(const char *name, int value) { tracef("G %s=%d", name, value); }
void trace_rail(const char *name, int on, u32 d) { tracef("PWR %s=%d dly=%u", name, on, d); }

/* ---------- mock DSI wire ---------- */
ssize_t mock_mipi_dsi_write(struct mipi_dsi_device *dsi, const void *data, size_t len)
{
	(void)dsi;
	trace_dsi_write(data, len);
	if (mock_fail_write_at == (int)write_idx)
		return -EIO;
	return len;
}
ssize_t mock_mipi_dsi_read(struct mipi_dsi_device *dsi, u8 reg, void *buf, size_t len)
{
	u8 *b = buf;
	size_t i;
	(void)dsi;
	trace_dsi_read(reg, len);
	if (mock_refuse_reads)
		return -EPERM;
	/* deterministic fill: extinfo bytes spell san's unit id 3500a040 */
	for (i = 0; i < len; i++) {
		switch (reg) {
		case 0xDA: b[i] = 0x35; break;
		case 0xDB: b[i] = 0x00; break;
		case 0xDC: b[i] = 0xa0; break;
		case 0xA1: b[i] = 0x40; break;
		case 0xF2: b[i] = 0x11 + i; break;
		default: b[i] = 0x10 + (u8)i; break;
		}
	}
	return len;
}
/* stock mock point (verbatim prototype from dcs_helper.h) */
ssize_t gs_dsi_dcs_write_buffer(struct mipi_dsi_device *dsi, const void *data,
				size_t len, u16 flags)
{
	(void)flags;
	return mock_mipi_dsi_write(dsi, data, len);
}

/* ---------- stubs referenced by extracted stock code ---------- */
struct task_struct_ current_task = { .tgid = 4242 };
struct task_struct_ *current_ptr = &current_task;
void panel_update_lhbm(struct gs_panel *ctx) { (void)ctx; tracef("LHBM-UPDATE"); }
void gs_panel_set_lp_mode_helper(struct gs_panel *ctx, const struct gs_panel_mode *pmode)
{ (void)ctx; (void)pmode; }
void gs_panel_get_panel_rev(struct gs_panel *ctx, u32 rev)
{
	/* stock table, gs_panel.c panel_rev_map; rev is preset in these tests */
	ctx->panel_rev = PANEL_REV_LATEST;
	(void)rev;
}
int hex2bin(u8 *dst, const char *src, size_t count)
{
	size_t i;
	for (i = 0; i < count; i++) {
		unsigned int v;
		if (sscanf(src + 2 * i, "%2x", &v) != 1) return -EINVAL;
		dst[i] = v;
	}
	return 0;
}
void bin2hex(char *dst, const u8 *src, size_t count)
{
	size_t i;
	for (i = 0; i < count; i++) sprintf(dst + 2 * i, "%02x", src[i]);
	dst[2 * count] = 0;
}
int kstrtou32(const char *s, unsigned int base, u32 *res)
{
	char *e;
	*res = strtoul(s, &e, base);
	return e == s ? -EINVAL : 0;
}
int kstrtobool(const char *s, bool *res)
{
	if (!strcmp(s, "1") || !strcmp(s, "y")) { *res = true; return 0; }
	if (!strcmp(s, "0") || !strcmp(s, "n")) { *res = false; return 0; }
	return -EINVAL;
}
struct gpio_desc *devm_gpiod_get_optional(struct device *dev, const char *id, int flags)
{ (void)dev; (void)id; (void)flags; return NULL; }
struct regulator *devm_regulator_get(struct device *dev, const char *id)
{ (void)dev; (void)id; return NULL; }
struct backlight_device *devm_backlight_device_register(struct device *dev, const char *name,
	struct device *parent, void *devdata, const struct backlight_ops *ops,
	struct backlight_properties *props)
{ (void)dev; (void)name; (void)parent; (void)devdata; (void)ops; (void)props; return NULL; }
void *mock_devm_kzalloc(struct device *dev, size_t size) { (void)dev; return calloc(1, size); }

/* ---------- stock world ---------- */
static struct mipi_dsi_device sw_dsi;
static struct device sw_dev;
static struct gpio_desc sw_reset = { .name = "reset", .value = 1 };
static struct regulator sw_vddi = { .name = "vddi" };
static struct regulator sw_vci = { .name = "vci" };
static struct regulator sw_vddd = { .name = "vddd" };
static struct staea_panel sw_panel;
static struct backlight_device sw_bl;
static struct backlight_properties sw_props;

static const struct gs_panel_mode_array sw_modes = {
	.num_modes = 2,
	.modes = {
		{ .mode = DRM_MODE_TIMING(60, 1080, 32, 12, 16, 2424, 12, 4, 15) },
		{ .mode = DRM_MODE_TIMING(120, 1080, 32, 12, 16, 2424, 12, 4, 15) },
	},
};

/* accessors into stock_model.c (its symbols stay static) */
void stock_make_desc(struct gs_panel_desc **d, struct gs_panel_funcs **f,
		     const struct gs_panel_mode_array *modes);
int stock_enable(struct drm_panel *p);
int stock_disable(struct drm_panel *p);
int stock_prepare(struct drm_panel *p);
int stock_unprepare(struct drm_panel *p);
void stock_change_frequency(struct gs_panel *ctx, const struct gs_panel_mode *pmode);
int stock_set_brightness(struct gs_panel *ctx, u16 br);

static struct gs_panel_desc *sw_desc;
static struct gs_panel_funcs *sw_funcs;

static struct gs_panel *stock_setup(void)
{
	struct gs_panel *ctx = &sw_panel.base;
	memset(&sw_panel, 0, sizeof(sw_panel));
	memset(&sw_dsi, 0, sizeof(sw_dsi));
	sw_dev.name = "stock-staea";
	sw_dsi.dev = sw_dev;
	ctx->dev = &sw_dev;
	stock_make_desc(&sw_desc, &sw_funcs, &sw_modes);
	ctx->desc = sw_desc;
	ctx->current_mode = &sw_modes.modes[0];
	ctx->panel_rev = PANEL_REV_MP; /* san's unit */
	ctx->gpio.reset_gpio = &sw_reset;
	ctx->regulator.vddi = &sw_vddi;
	ctx->regulator.vci = &sw_vci;
	ctx->regulator.vddd = &sw_vddd;
	ctx->base.dev = &sw_dev;
	sw_props.brightness = 1870;
	sw_props.power = FB_BLANK_UNBLANK;
	sw_bl.props = sw_props;
	ctx->bl = &sw_bl;
	return ctx;
}

/* ---------- port side ---------- */
struct stallion_panel;
struct stallion_panel *pw_setup_staea(void);
int pw_prepare(struct stallion_panel *c);
int pw_enable(struct stallion_panel *c);
int pw_disable(struct stallion_panel *c);
int pw_unprepare(struct stallion_panel *c);
int pw_set_rate(struct stallion_panel *c, unsigned int hz);
int pw_brightness(struct stallion_panel *c, u16 br);

/* ---------- scenarios ---------- */
static void run_stock(const char *tag)
{
	char path[128];
	struct gs_panel *ctx = stock_setup();
	snprintf(path, sizeof(path), "out/%s.stock.trace", tag);
	trace_open(path);
	stock_prepare(&ctx->base);
	stock_enable(&ctx->base);
	stock_set_brightness(ctx, 1870);
	stock_set_brightness(ctx, 100);
	stock_set_brightness(ctx, 3826);
	stock_change_frequency(ctx, &sw_modes.modes[1]); /* 60 -> 120 */
	stock_disable(&ctx->base);
	stock_unprepare(&ctx->base);
	/* wake again: re-enable */
	stock_prepare(&ctx->base);
	stock_enable(&ctx->base);
	stock_disable(&ctx->base);
	stock_unprepare(&ctx->base);
	trace_close();
}
static void run_port(const char *tag)
{
	char path[128];
	struct stallion_panel *ctx = pw_setup_staea();
	snprintf(path, sizeof(path), "out/%s.port.trace", tag);
	trace_open(path);
	pw_prepare(ctx);
	pw_enable(ctx);
	pw_brightness(ctx, 1870);
	pw_brightness(ctx, 100);
	pw_brightness(ctx, 3826);
	pw_set_rate(ctx, 120);
	pw_disable(ctx);
	pw_unprepare(ctx);
	pw_prepare(ctx);
	pw_enable(ctx);
	pw_disable(ctx);
	pw_unprepare(ctx);
	trace_close();
}

int main(int argc, char **argv)
{
	const char *tag = argc > 1 ? argv[1] : "s1-normal";
	if (!strncmp(tag, "s4-prepare-fail", 15))
		return main_s4(tag, argc > 2 ? argv[2] : "vci");
	if (argc > 2) mock_fail_write_at = atoi(argv[2]);
	if (argc > 3) mock_refuse_reads = atoi(argv[3]);
	system("mkdir -p out");
	run_stock(tag);
	mock_fail_write_at = argc > 2 ? atoi(argv[2]) : 0;
	run_port(tag);
	printf("wrote out/%s.{stock,port}.trace\n", tag);
	return 0;
}

/* s4: port-only prepare-failure unwinding checks */
int main_s4(const char *tag, const char *fail_rail)
{
	char path[128];
	struct stallion_panel *ctx = pw_setup_staea();
	snprintf(path, sizeof(path), "out/%s.port.trace", tag);
	trace_open(path);
	mock_reg_fail = fail_rail;
	int ret = pw_prepare(ctx);
	trace_close();
	mock_reg_fail = NULL;
	if (ret == 0) { printf("s4 FAIL: prepare succeeded with %s failing\n", fail_rail); return 1; }
	/* re-open and verify the trace: enables and unwinds balanced */
	FILE *f = fopen(path, "r");
	char line[256]; int en[3] = {0}, dis[3] = {0};
	const char *rails[3] = {"vddi", "vci", "vddd"};
	while (fgets(line, sizeof(line), f))
		for (int i = 0; i < 3; i++) {
			char pat[32];
			snprintf(pat, sizeof(pat), "PWR %s=1", rails[i]);
			if (strstr(line, pat)) en[i]++;
			snprintf(pat, sizeof(pat), "PWR %s=0", rails[i]);
			if (strstr(line, pat)) dis[i]++;
		}
	fclose(f);
	for (int i = 0; i < 3; i++)
		if (en[i] != dis[i]) {
			printf("s4 FAIL (%s fails): %s enable=%d disable=%d\n",
			       fail_rail, rails[i], en[i], dis[i]);
			return 1;
		}
	printf("s4 (%s fails): unwinding balanced, prepare returned %d\n", fail_rail, ret);
	return 0;
}
