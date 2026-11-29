#ifndef KAPI_H
#define KAPI_H
/* Userspace kernel-API stubs for the stallion panel differential harness.
 * Serves the ported driver (compiled with -Dstatic=) and the verbatim
 * extracted stock model. All panel-visible effects funnel into the trace
 * (harness.c): DSI writes/reads, delays, gpio and regulator actions.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <stdbool.h>
#include <errno.h>
#include <stddef.h>
#include <ctype.h>
#include <stdarg.h>
#include <sys/types.h>

typedef uint8_t u8; typedef uint16_t u16; typedef uint32_t u32; typedef uint64_t u64;
typedef int8_t s8; typedef int16_t s16; typedef int32_t s32;
typedef long long s64;

#define BIT(x) (1u << (x))
#define ARRAY_SIZE(a) (sizeof(a) / sizeof((a)[0]))
#ifndef offsetof
#define offsetof(t, m) __builtin_offsetof(t, m)
#endif
#define container_of(ptr, type, member) ((type *)((char *)(ptr) - offsetof(type, member)))
#define min(a, b) ((a) < (b) ? (a) : (b))
#define min_t(t, a, b) ((t)((a) < (b) ? (a) : (b)))
#define unlikely(x) (x)
#define likely(x) (x)
#define __init
#define __exit
#define __iomem
#define __maybe_unused __attribute__((unused))
#define GFP_KERNEL 0
#define ENOTSUPP 524
#define IS_ERR(p) ((uintptr_t)(p) >= (uintptr_t)-4095UL)
#define PTR_ERR(p) ((long)(p))
#define ERR_PTR(e) ((void *)(long)(e))
#define IS_ERR_OR_NULL(p) (!(p) || IS_ERR(p))
#define __swab32(x) __builtin_bswap32(x)

/* ---- trace hooks (harness.c) ---- */
void trace_dsi_write(const u8 *buf, size_t len);
void trace_dsi_read(u8 reg, size_t len);
void trace_delay_us(unsigned long us);
void trace_gpio(const char *name, int value);
void trace_rail(const char *name, int on, u32 post_delay_ms);
extern int mock_fail_write_at;   /* 1-based write index to fail, 0 = never */
extern int mock_refuse_reads;    /* stock EPERM-style read refusal */

/* ---- device ---- */
struct device { const char *name; void *drvdata; struct kobject { int x; } kobj; };
#define dev_err(d, ...)   fprintf(stderr, "  [err] " __VA_ARGS__)
#define dev_warn(d, ...)  fprintf(stderr, "  [warn] " __VA_ARGS__)
#define dev_info(d, ...)  fprintf(stderr, "  [info] " __VA_ARGS__)
#define dev_dbg(d, ...)   ((void)0)
#define dev_err_probe(d, e, ...) (fprintf(stderr, "  [err] " __VA_ARGS__), (e))
#define dev_err_ratelimited dev_err
#define dev_warn_ratelimited dev_warn
#define pr_err(...) fprintf(stderr, "  [err] " __VA_ARGS__)

/* ---- timing ---- */
static inline void usleep_range(unsigned long a, unsigned long b) { (void)b; trace_delay_us(a); }
static inline void msleep(unsigned long ms) { trace_delay_us(ms * 1000); }
static inline void fsleep(unsigned long us) { trace_delay_us(us); }
#define msecs_to_jiffies(ms) (ms)

/* ---- gpio ---- */
struct gpio_desc { const char *name; int value; };
#define GPIOD_OUT_HIGH 1
#define GPIOD_OUT_LOW 0
#define GPIO_ACTIVE_HIGH 0
#define GPIO_ACTIVE_LOW 1
static inline void gpiod_set_value(struct gpio_desc *g, int v) { g->value = v; trace_gpio(g->name, v); }
static inline void gpiod_set_value_cansleep(struct gpio_desc *g, int v) { gpiod_set_value(g, v); }
struct gpio_desc *devm_gpiod_get_optional(struct device *dev, const char *id, int flags);
#define devm_gpiod_get devm_gpiod_get_optional

/* ---- regulator ---- */
struct regulator { const char *name; int on; };
extern const char *mock_reg_fail;    /* rail name whose enable fails, NULL = never */
static inline int regulator_enable(struct regulator *r)
{
	if (mock_reg_fail && !strcmp(mock_reg_fail, r->name))
		return -EIO;   /* rail never comes up: nothing traced */
	r->on = 1; trace_rail(r->name, 1, 0); return 0;
}
static inline int regulator_disable(struct regulator *r) { r->on = 0; trace_rail(r->name, 0, 0); return 0; }
static inline int regulator_set_voltage(struct regulator *r, u32 a, u32 b) { (void)r; (void)a; (void)b; return 0; }
static inline int regulator_sync_voltage(struct regulator *r) { (void)r; return 0; }
struct regulator *devm_regulator_get(struct device *dev, const char *id);

/* ---- mutex / cleanup guards ---- */
struct mutex { int dummy; };
static inline void mutex_lock(struct mutex *m) { (void)m; }
static inline void mutex_unlock(struct mutex *m) { (void)m; }
static inline int devm_mutex_init(struct device *d, struct mutex *m) { (void)d; (void)m; return 0; }
#define guard(t)
#define scoped_guard(t, ...)

/* ---- workqueue ---- */
struct delayed_work { int dummy; };
#define INIT_DELAYED_WORK(w, f) ((void)0)
#define cancel_delayed_work_sync(w) (0)
#define cancel_delayed_work(w) (0)
#define schedule_delayed_work(w, j) (0)

/* ---- string/mem helpers ---- */
int hex2bin(u8 *dst, const char *src, size_t count);
void bin2hex(char *dst, const u8 *src, size_t count);
int kstrtou32(const char *s, unsigned int base, u32 *res);
int kstrtobool(const char *s, bool *res);
static inline u32 get_unaligned_be32(const void *p) { const u8 *b = p; return ((u32)b[0] << 24) | ((u32)b[1] << 16) | ((u32)b[2] << 8) | b[3]; }

/* ---- backlight ---- */
#define BACKLIGHT_RAW 1
#define BACKLIGHT_SCALE_NON_LINEAR 1
#define FB_BLANK_UNBLANK 0
#define FB_BLANK_POWERDOWN 4
struct backlight_properties {
	int type, scale;
	u32 brightness, max_brightness, power;
};
struct backlight_device {
	struct backlight_properties props;
	const struct backlight_ops *ops;
	struct device dev;
};
struct backlight_ops {
	int options;
	int (*update_status)(struct backlight_device *);
	int (*get_brightness)(struct backlight_device *);
};
static inline u32 backlight_get_brightness(struct backlight_device *bl) { return bl->props.brightness; }
#define to_backlight_device(d) container_of(d, struct backlight_device, dev)
struct backlight_device *devm_backlight_device_register(struct device *dev, const char *name,
	struct device *parent, void *devdata, const struct backlight_ops *ops,
	struct backlight_properties *props);

/* ---- sysfs ---- */
struct attribute { const char *name; int mode; };
struct device_attribute {
	struct attribute attr;
	ssize_t (*show)(struct device *, struct device_attribute *, char *);
	ssize_t (*store)(struct device *, struct device_attribute *, const char *, size_t);
};
#define DEVICE_ATTR(_name, _mode, _show, _store) \
	struct device_attribute dev_attr_##_name = { \
		.attr = { .name = #_name, .mode = _mode }, \
		.show = _show, .store = _store }
#define DEVICE_ATTR_RW(_name) DEVICE_ATTR(_name, 0644, _name##_show, _name##_store)
#define DEVICE_ATTR_RO(_name) DEVICE_ATTR(_name, 0444, _name##_show, NULL)
struct attribute_group { const char *name; struct attribute **attrs; };
#define ATTRIBUTE_GROUPS(_name) \
	static const struct attribute_group _name##_group = { .attrs = _name##_attrs }; \
	static const struct attribute_group *_name##_groups[] = { &_name##_group, NULL }
#define READ_ONCE(x) (x)
#define WRITE_ONCE(a, b) ((a) = (b))
static inline int sysfs_create_groups(void *kobj, const struct attribute_group **g) { (void)kobj; (void)g; return 0; }
static inline void sysfs_remove_groups(void *kobj, const struct attribute_group **g) { (void)kobj; (void)g; }
#define sysfs_emit(buf, ...) sprintf(buf, __VA_ARGS__)
#define sysfs_emit_at(buf, off, ...) sprintf((buf) + (off), __VA_ARGS__)

/* ---- mipi dsi ---- */
#define MIPI_DSI_FMT_RGB888 0
#define MIPI_DSI_CLOCK_NON_CONTINUOUS 1
struct mipi_dsi_device {
	struct device dev;
	int lanes, format, mode_flags;
	void *drvdata;
};
#define to_mipi_dsi_device(d) container_of(d, struct mipi_dsi_device, dev)
static inline void mipi_dsi_set_drvdata(struct mipi_dsi_device *d, void *v) { d->drvdata = v; }
static inline void *mipi_dsi_get_drvdata(struct mipi_dsi_device *d) { return d->drvdata; }
static inline int mipi_dsi_attach(struct mipi_dsi_device *d) { (void)d; return 0; }
static inline int mipi_dsi_detach(struct mipi_dsi_device *d) { (void)d; return 0; }

/* mock DSI transfer points: the only two functions that touch the "wire" */
ssize_t mock_mipi_dsi_write(struct mipi_dsi_device *dsi, const void *data, size_t len);
ssize_t mock_mipi_dsi_read(struct mipi_dsi_device *dsi, u8 reg, void *buf, size_t len);

static inline ssize_t mipi_dsi_dcs_write_buffer(struct mipi_dsi_device *dsi, const void *data, size_t len)
{ return mock_mipi_dsi_write(dsi, data, len); }
static inline ssize_t mipi_dsi_dcs_read(struct mipi_dsi_device *dsi, u8 cmd, void *rx, size_t len)
{ return mock_mipi_dsi_read(dsi, cmd, rx, len); }

/* multi-context helpers, kernel semantics: skip everything once accum_err set */
struct mipi_dsi_multi_context { struct mipi_dsi_device *dsi; int accum_err; };
static inline void mipi_dsi_dcs_write_buffer_multi(struct mipi_dsi_multi_context *ctx, const void *data, size_t len)
{
	if (ctx->accum_err)
		return;
	if (mock_mipi_dsi_write(ctx->dsi, data, len) < 0)
		ctx->accum_err = -EIO;
}
#define mipi_dsi_dcs_write_seq_multi(ctx, seq...) do { \
	static const u8 _d[] = { seq }; \
	mipi_dsi_dcs_write_buffer_multi(ctx, _d, ARRAY_SIZE(_d)); \
} while (0)
static inline void mipi_dsi_msleep(struct mipi_dsi_multi_context *ctx, u32 ms)
{ if (!ctx->accum_err) trace_delay_us(ms * 1000); }
static inline void mipi_dsi_dcs_set_display_on_multi(struct mipi_dsi_multi_context *ctx)
{ mipi_dsi_dcs_write_seq_multi(ctx, 0x29); }
static inline void mipi_dsi_dcs_set_display_off_multi(struct mipi_dsi_multi_context *ctx)
{ mipi_dsi_dcs_write_seq_multi(ctx, 0x28); }
static inline void mipi_dsi_dcs_enter_sleep_mode_multi(struct mipi_dsi_multi_context *ctx)
{ mipi_dsi_dcs_write_seq_multi(ctx, 0x10); }
static inline void mipi_dsi_dcs_exit_sleep_mode_multi(struct mipi_dsi_multi_context *ctx)
{ mipi_dsi_dcs_write_seq_multi(ctx, 0x11); }
/* kernel mipi_dsi_dcs_set_display_brightness: always 0x51 + 2 bytes BE */
static inline ssize_t mipi_dsi_dcs_set_display_brightness(struct mipi_dsi_device *dsi, u16 br)
{
	u8 d[3] = { 0x51, br >> 8, br & 0xff };
	return mock_mipi_dsi_write(dsi, d, sizeof(d));
}
/* kernel _large variant: 1-byte payload when <= 0xff, else 2 bytes BE */
static inline ssize_t mipi_dsi_dcs_set_display_brightness_large(struct mipi_dsi_device *dsi, u16 br)
{
	if (br <= 0xff) {
		u8 d[2] = { 0x51, br & 0xff };
		return mock_mipi_dsi_write(dsi, d, sizeof(d));
	}
	return mipi_dsi_dcs_set_display_brightness(dsi, br);
}

/* MIPI DCS opcodes */
#define MIPI_DCS_EXIT_SLEEP_MODE 0x11
#define MIPI_DCS_ENTER_SLEEP_MODE 0x10
#define MIPI_DCS_SET_DISPLAY_OFF 0x28
#define MIPI_DCS_SET_DISPLAY_ON 0x29
#define MIPI_DCS_SET_DISPLAY_BRIGHTNESS 0x51
#define MIPI_DCS_SET_GAMMA_CURVE 0x26
#define MIPI_DCS_WRITE_CONTROL_DISPLAY 0x53
#define MIPI_DCS_ENTER_IDLE_MODE 0x39
#define MIPI_DCS_READ_DDB_START 0xA1
#define MIPI_DSI_FREQ_MBPS_DEFAULT 1368

/* ---- drm ---- */
#define DRM_MODE_CONNECTOR_DSI 1
#define DRM_MODE_TYPE_DRIVER 0x40
#define DRM_MODE_TYPE_PREFERRED 0x8
#define DRM_MODE_FLAG_NS 0
struct drm_display_mode {
	int clock;
	u16 hdisplay, hsync_start, hsync_end, htotal;
	u16 vdisplay, vsync_start, vsync_end, vtotal;
	u16 vscan;
	u32 flags;
	int type;
	int width_mm, height_mm;
	char name[32];
};
struct drm_connector { struct device *dev; };
static inline int drm_mode_vrefresh(const struct drm_display_mode *m)
{
	int total = m->htotal * m->vtotal;
	return total ? (m->clock * 1000 + total / 2) / total : 0;
}
static inline struct drm_display_mode *drm_mode_duplicate(void *dev, const struct drm_display_mode *m)
{ struct drm_display_mode *c = malloc(sizeof(*c)); *c = *m; return c; }
static inline void drm_mode_probed_add(struct drm_connector *c, struct drm_display_mode *m) { (void)c; (void)m; }
static inline void drm_mode_set_name(struct drm_display_mode *m) { (void)m; }

struct drm_panel;
struct drm_panel_funcs {
	int (*prepare)(struct drm_panel *panel);
	int (*enable)(struct drm_panel *panel);
	int (*disable)(struct drm_panel *panel);
	int (*unprepare)(struct drm_panel *panel);
	int (*get_modes)(struct drm_panel *panel, struct drm_connector *connector);
	int (*set_refresh_rate)(struct drm_panel *panel, unsigned int hz);
};
struct drm_panel {
	struct device *dev;
	const struct drm_panel_funcs *funcs;
	struct backlight_device *backlight;
	bool prepared, enabled, prepare_prev_first;
};
static inline int drm_panel_add(struct drm_panel *p) { (void)p; return 0; }
static inline void drm_panel_remove(struct drm_panel *p) { (void)p; }
/* kernel devm_drm_panel_alloc is a macro over devm_kzalloc */
void *mock_devm_kzalloc(struct device *dev, size_t size);
#define devm_drm_panel_alloc(_dev, _type, _member, _funcs, _conn_type) \
	({ _type *_p = mock_devm_kzalloc(_dev, sizeof(_type)); \
	   if (_p) { _p->_member.dev = _dev; _p->_member.funcs = (_funcs); } _p; })
static inline const char *dev_name(struct device *d) { return d->name; }

struct mipi_dsi_driver {
	struct { const char *name; const void *of_match_table; } driver;
	int (*probe)(struct mipi_dsi_device *dsi);
	void (*remove)(struct mipi_dsi_device *dsi);
};
#define module_mipi_dsi_driver(x)
#define module_param_named(n, v, t, p)
#define module_param_string(n, v, l, p)
#define module_param(v, t, p)
#define MODULE_PARM_DESC(a, b)
#define MODULE_DESCRIPTION(x)
#define MODULE_LICENSE(x)
#define MODULE_AUTHOR(x)
#define MODULE_DEVICE_TABLE(t, x)
struct of_device_id { char compatible[48]; };
#define of_match_ptr(x) (x)

/* ---- current task ---- */
struct task_struct_ { int tgid; };
extern struct task_struct_ *current_ptr;
#define current (current_ptr)

/* ---- misc kernel ---- */
#define static_assert(cond, msg) _Static_assert(cond, msg)
#define IS_ENABLED(x) 0
#define EXPORT_SYMBOL_GPL(x)
#define PANEL_ATRACE_BEGIN(x)
#define PANEL_ATRACE_END(x)

#endif
