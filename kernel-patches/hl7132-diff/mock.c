/* Mock HL7132 hardware: register file, POR/soft-reset behaviour, op trace. */
#include "kapi.h"

char g_log_tag[8] = "?";

#define NREG 0x2b
static u8 regs[NREG];
static char trace[65536];
static size_t trace_len;
static int fail_reads;

/* POR defaults (post soft-reset, per the stock register header) */
#define REG_DEVICE_ID 0x00
#define REG_CTRL_2    0x14
#define CTRL_2_DFT    0x05
#define REG_REG_CTRL_0 0x10
#define REG_CTRL_0_DFT 0x0c /* IIN_OCP_TH_DFT 0b11 in bits 3:2 */
#define REG_REG_CTRL_1 0x11
#define REG_CTRL_1_DFT 0x10 /* VBAT_OVP_TH_DFT 0b01 in bits 5:4 */
#define REG_TRACK_OV_UV 0x16
#define TRACK_OV_UV_DFT 0x24 /* OV 0b100 bits 5:3, UV 0b100 bits 2:0 */
#define REG_CTRL_0    0x12
#define CTRL_0_DFT    0x01 /* IIN_UCP_TH_DFT 0b01 in bits 1:0 */
#define REG_INT_MSK   0x02
#define INT_MSK_DFT   0xff

static u8 ovr_reg[8], ovr_val[8];
static int ovr_n;

void mock_por_override(u8 r, u8 v)
{
	ovr_reg[ovr_n] = r; ovr_val[ovr_n] = v; ovr_n++;
}

static void por(void)
{
	int i;
	memset(regs, 0, sizeof(regs));
	regs[REG_DEVICE_ID] = 0x5;
	regs[REG_CTRL_2] = CTRL_2_DFT;
	regs[REG_REG_CTRL_0] = REG_CTRL_0_DFT;
	regs[REG_REG_CTRL_1] = REG_CTRL_1_DFT;
	regs[REG_TRACK_OV_UV] = TRACK_OV_UV_DFT;
	regs[REG_CTRL_0] = CTRL_0_DFT;
	regs[REG_INT_MSK] = INT_MSK_DFT;
	for (i = 0; i < ovr_n; i++)
		regs[ovr_reg[i]] = ovr_val[i];
}

unsigned long mock_ms_total;
void mock_reset(void) { ovr_n = 0; mock_ms_total = 0; por(); mock_trace_reset(); }
struct power_supply *mock_psy(void);

void mock_set_reg(u8 r, u8 v) { if (r < NREG) regs[r] = v; }
u8 mock_get_reg(u8 r) { return r < NREG ? regs[r] : 0; }
const u8 *mock_regfile(void) { return regs; }
void mock_trace_reset(void) { trace_len = 0; trace[0] = 0; }
const char *mock_trace(void) { return trace; }
void mock_fail_reads(int yes) { fail_reads = yes; }

static void tr(const char *fmt, unsigned int a, unsigned int b, unsigned int c)
{
	trace_len += snprintf(trace + trace_len, sizeof(trace) - trace_len, fmt, a, b, c);
}

static struct regmap the_map = { .id = 1 };
struct regmap *devm_regmap_init_i2c(struct i2c_client *c, const struct regmap_config *cfg)
{
	return &the_map;
}

int regmap_read(struct regmap *m, unsigned int r, unsigned int *v)
{
	if (fail_reads) { tr("R%02x! ", r, 0, 0); return -EIO; }
	*v = regs[r & 0xff];
	tr("R%02x ", r, 0, 0);
	return 0;
}

int regmap_write(struct regmap *m, unsigned int r, unsigned int v)
{
	tr("W%02x=%02x ", r, v & 0xff, 0);
	regs[r & 0xff] = v & 0xff;
	return 0;
}

int regmap_update_bits(struct regmap *m, unsigned int r, unsigned int mask, unsigned int v)
{
	tr("U%02x&%02x=%02x ", r, mask & 0xff, v & 0xff);
	regs[r & 0xff] = (regs[r & 0xff] & ~(mask & 0xff)) | (v & mask & 0xff);
	/* soft reset: SFT_RST bits of CTRL_2 written with the 0b1100 key */
	if ((r & 0xff) == REG_CTRL_2 && (mask & 0xf0) == 0xf0 && (v & 0xf0) == 0xc0)
		por();
	return 0;
}

int regmap_bulk_read(struct regmap *m, unsigned int r, void *buf, size_t n)
{
	u8 *b = buf;
	size_t i;
	if (fail_reads) { tr("B%02x+%d! ", r, (unsigned)n, 0); return -EIO; }
	tr("B%02x+%d ", r, (unsigned)n, 0);
	for (i = 0; i < n; i++)
		b[i] = regs[(r + i) & 0xff];
	return 0;
}

/* ---- fake DT ---- */
struct dt_prop { char name[48]; u32 v; };
static struct dt_prop dt_props[16];
static int dt_n;

void mock_dt_clear(void) { dt_n = 0; }
void mock_dt_set_u32(const char *name, u32 v)
{
	strncpy(dt_props[dt_n].name, name, sizeof(dt_props[dt_n].name) - 1);
	dt_props[dt_n].v = v;
	dt_n++;
}
int device_property_read_u32(struct device *d, const char *name, u32 *out)
{
	int i;
	for (i = 0; i < dt_n; i++)
		if (!strcmp(dt_props[i].name, name)) { *out = dt_props[i].v; return 0; }
	return -ENOENT;
}

/* ---- framework ---- */
int devm_mutex_init(struct device *d, struct mutex *m) { mutex_init(m); return 0; }
void msleep(unsigned long ms) { mock_ms_total += ms; tr("Z%u ", (unsigned)ms, 0, 0); }

static struct power_supply the_psy;
struct power_supply *devm_power_supply_register(struct device *d, const struct power_supply_desc *desc, struct power_supply_config *cfg)
{
	the_psy.drvdata = cfg->drv_data;
	the_psy.name = desc->name;
	the_psy.changed = 0;
	trace_len += snprintf(trace + trace_len, sizeof(trace) - trace_len, "PSYREG ");
	return &the_psy;
}
void power_supply_changed(struct power_supply *p) { p->changed++; }
struct power_supply *mock_psy(void) { return &the_psy; }

struct gpio_desc *devm_fwnode_gpiod_get_index(struct device *d, struct fwnode_handle *f, const char *con, int i, int flags, const char *label)
{
	return ERR_PTR(-ENOENT); /* scenario drives the irq handler directly */
}
int gpiod_to_irq(struct gpio_desc *g) { return -EINVAL; }
int devm_request_threaded_irq(struct device *d, int irq, void *h, void *t, unsigned long f, const char *n, void *data)
{
	return -EINVAL;
}
