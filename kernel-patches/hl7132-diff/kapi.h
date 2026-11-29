/* Kernel API stubs for the HL7132 differential harness (host build). */
#ifndef KAPI_H
#define KAPI_H
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <stdbool.h>
#include <errno.h>

typedef uint8_t u8; typedef uint16_t u16; typedef uint32_t u32; typedef uint64_t u64;
typedef int8_t s8; typedef int16_t s16; typedef int32_t s32;
typedef int irqreturn_t;
#define IRQ_HANDLED 1
#define IRQF_TRIGGER_LOW 0x8
#define IRQF_ONESHOT 0x2000
#define GPIOD_IN 0
#define GFP_KERNEL 0

#define BIT(x) (1u<<(x))
#define BITS(_end, _start) ((BIT(_end) - BIT(_start)) + BIT(_end))
#define GENMASK(h,l) (((~(u32)0) >> (31-(h))) & (~(u32)0 << (l)))
#define MASK2SHIFT(_mask) __ffs(_mask)
#define __ffs(v) __builtin_ctz(v)
#define ARRAY_SIZE(a) (sizeof(a)/sizeof((a)[0]))
#define min(a,b) ((a)<(b)?(a):(b))
#define max(a,b) ((a)>(b)?(a):(b))

#define IS_ERR(p) ((uintptr_t)(p) >= (uintptr_t)-4095UL)
#define PTR_ERR(p) ((long)(p))
#define ERR_PTR(e) ((void*)(long)(e))

struct device { const char *name; struct device_node *of_node; };
struct device_node { int dummy; };
struct fwnode_handle { int dummy; };
#define dev_fwnode(d) ((struct fwnode_handle*)0)

extern char g_log_tag[8];
#define dev_err(d,...) fprintf(stderr,"[%s-err] ", g_log_tag), fprintf(stderr,__VA_ARGS__)
#define dev_info(d,...) fprintf(stderr,"[%s-info] ", g_log_tag), fprintf(stderr,__VA_ARGS__)
#define dev_warn(d,...) fprintf(stderr,"[%s-warn] ", g_log_tag), fprintf(stderr,__VA_ARGS__)
#define dev_dbg(d,...) ((void)0)
#define dev_err_ratelimited dev_err
#define dev_warn_ratelimited dev_warn
#define dev_err_probe(d,e,...) (fprintf(stderr,"[%s-err] ", g_log_tag), fprintf(stderr,__VA_ARGS__), (e))

/* ---- mock regmap with operation trace (mock.c) ---- */
struct regmap { int id; };
struct regmap_config {
	const char *name;
	int reg_bits, val_bits, max_register;
	int (*readable_reg)(struct device*, unsigned int);
	int (*volatile_reg)(struct device*, unsigned int);
};
struct i2c_client { struct device dev; void *drvdata; };
#define i2c_set_clientdata(c,v) ((c)->drvdata=(v))
#define i2c_get_clientdata(c) ((c)->drvdata)
struct regmap *devm_regmap_init_i2c(struct i2c_client*, const struct regmap_config*);
int regmap_read(struct regmap*, unsigned int, unsigned int*);
int regmap_write(struct regmap*, unsigned int, unsigned int);
int regmap_update_bits(struct regmap*, unsigned int, unsigned int, unsigned int);
int regmap_bulk_read(struct regmap*, unsigned int, void*, size_t);

/* mock control (mock.c) */
void mock_reset(void);           /* POR defaults, empty trace */
void mock_set_reg(u8 reg, u8 v); /* poke hardware state */
u8   mock_get_reg(u8 reg);
void mock_trace_reset(void);
const char *mock_trace(void);    /* accumulated op trace */
const u8 *mock_regfile(void);
void mock_fail_reads(int yes);   /* simulate i2c failure */
void mock_por_override(u8 reg, u8 v); /* hardware ships different POR value */
struct power_supply *mock_psy(void);
extern unsigned long mock_ms_total;

/* ---- fake DT properties (mock.c) ---- */
void mock_dt_clear(void);
void mock_dt_set_u32(const char *name, u32 v);
int device_property_read_u32(struct device*, const char*, u32*);

/* ---- misc framework stubs (mock.c) ---- */
struct mutex { int locked; };
#define mutex_init(m) ((m)->locked=0)
#define mutex_lock(m) ((m)->locked=1)
#define mutex_unlock(m) ((m)->locked=0)
int devm_mutex_init(struct device*, struct mutex*);
void msleep(unsigned long ms);
#define fsleep(x) ((void)0)

struct power_supply { void *drvdata; const char *name; int changed; };
struct power_supply_config { void *drv_data; struct fwnode_handle *fwnode; };
union power_supply_propval { int intval; const char *strval; };
enum power_supply_property {
	POWER_SUPPLY_PROP_STATUS = 0, POWER_SUPPLY_PROP_ONLINE,
	POWER_SUPPLY_PROP_VOLTAGE_NOW, POWER_SUPPLY_PROP_CURRENT_NOW,
	POWER_SUPPLY_PROP_CHARGE_BEHAVIOUR,
};
enum {
	POWER_SUPPLY_STATUS_UNKNOWN = 0, POWER_SUPPLY_STATUS_CHARGING,
	POWER_SUPPLY_STATUS_DISCHARGING, POWER_SUPPLY_STATUS_NOT_CHARGING,
	POWER_SUPPLY_STATUS_FULL,
};
enum {
	POWER_SUPPLY_CHARGE_BEHAVIOUR_AUTO = 0,
	POWER_SUPPLY_CHARGE_BEHAVIOUR_INHIBIT_CHARGE,
};
#define POWER_SUPPLY_TYPE_MAINS 1
struct power_supply_desc {
	const char *name; int type;
	int charge_behaviours;
	const enum power_supply_property *properties;
	size_t num_properties;
	int (*get_property)(struct power_supply*, enum power_supply_property, union power_supply_propval*);
	int (*set_property)(struct power_supply*, enum power_supply_property, const union power_supply_propval*);
	int (*property_is_writeable)(struct power_supply*, enum power_supply_property);
};
struct power_supply *devm_power_supply_register(struct device*, const struct power_supply_desc*, struct power_supply_config*);
#define power_supply_get_drvdata(psy) ((psy)->drvdata)
void power_supply_changed(struct power_supply*);

struct gpio_desc { int dummy; };
struct gpio_desc *devm_fwnode_gpiod_get_index(struct device*, struct fwnode_handle*, const char*, int, int, const char*);
int gpiod_to_irq(struct gpio_desc*);
int devm_request_threaded_irq(struct device*, int, void*, void*, unsigned long, const char*, void*);

void *devm_kzalloc(struct device*, size_t, int);
#define devm_kzalloc(d,s,f) calloc(1,(s))

struct of_device_id { char compatible[32]; };
struct i2c_device_id { char name[32]; };
struct i2c_driver {
	struct { const char *name; const struct of_device_id *of_match_table; } driver;
	int (*probe)(struct i2c_client*);
	void (*shutdown)(struct i2c_client*);
};
#define module_i2c_driver(x)
#define MODULE_DEVICE_TABLE(t,x)
#define MODULE_DESCRIPTION(x)
#define MODULE_AUTHOR(x)
#define MODULE_LICENSE(x)

#define LOGLEVEL_WARNING 1
#define LOGLEVEL_ERR 2
#define logbuffer_prlog(h, lvl, ...) fprintf(stderr, "[stock-log] "), fprintf(stderr, __VA_ARGS__)

#endif
