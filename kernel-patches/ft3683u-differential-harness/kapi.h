#ifndef KAPI_H
#define KAPI_H
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <stdbool.h>
#include <errno.h>
typedef uint8_t u8; typedef uint16_t u16; typedef uint32_t u32; typedef uint64_t u64;
typedef int8_t s8;
typedef int irqreturn_t;
#define IRQ_HANDLED 1
#define IRQF_ONESHOT 0x2000
#define GFP_KERNEL 0
#define ARCH_DMA_MINALIGN 64
#define __aligned(x) __attribute__((aligned(x)))
#define ALIGN(x,a) (((x)+((a)-1))/(a)*(a))
#define DIV_ROUND_CLOSEST(x,d) (((x)+((d)/2))/(d))
#define BIT(x) (1u<<(x))
struct device { const char *name; };
struct input_dev { const char *name; struct { int bustype; } id; int id_tag; };
enum { EV_ABS=3, ABS_MT_TOUCH_MAJOR=0x30, ABS_MT_TOUCH_MINOR=0x31,
       ABS_MT_POSITION_X=0x35, ABS_MT_POSITION_Y=0x36, ABS_MT_PRESSURE=0x3a,
       ABS_MT_TRACKING_ID=0x39, BTN_TOUCH=0x14a, MT_TOOL_FINGER=0, BUS_SPI=4,
       INPUT_MT_DIRECT=1, INPUT_MT_DROP_UNUSED=2 };
void input_mt_slot(struct input_dev*, int);
void input_mt_report_slot_state(struct input_dev*, int, bool);
void input_mt_report_slot_inactive(struct input_dev*);
void input_mt_sync_frame(struct input_dev*);
void input_sync(struct input_dev*);
void input_report_abs(struct input_dev*, int, int);
void input_report_key(struct input_dev*, int, int);
void input_set_capability(struct input_dev*, int, int);
void input_set_abs_params(struct input_dev*, int, int, int, int, int);
int input_mt_init_slots(struct input_dev*, int, int);
int input_register_device(struct input_dev*);
#define input_set_timestamp(d,t) ((void)0)
struct touchscreen_properties { unsigned int max_x, max_y; bool invert_x, invert_y, swap_x_y; };
void touchscreen_parse_properties(struct input_dev*, bool, struct touchscreen_properties*);
void touchscreen_report_pos(struct input_dev*, struct touchscreen_properties*, int, int, bool);
struct spi_transfer { const void *tx_buf; void *rx_buf; size_t len; unsigned bits_per_word; };
struct spi_device { struct device dev; int irq; u32 mode; u8 bits_per_word; void *drvdata; };
#define SPI_MODE_0 0
int spi_setup(struct spi_device*);
int spi_sync_transfer(struct spi_device*, struct spi_transfer*, int);
#define spi_set_drvdata(d,v) ((d)->drvdata=(v))
struct of_device_id { char compatible[32]; };
struct spi_device_id { char name[32]; };
struct spi_driver { struct { const char *name; const struct of_device_id *of_match_table; const void *pm; } driver; const struct spi_device_id *id_table; int (*probe)(struct spi_device*); };
#define module_spi_driver(x)
#define MODULE_DEVICE_TABLE(t,x)
#define MODULE_DESCRIPTION(x)
#define MODULE_LICENSE(x)
struct gpio_desc { const char *name; int value; };
#define GPIOD_OUT_HIGH 1
struct gpio_desc *devm_gpiod_get(struct device*, const char*, int);
void gpiod_set_value_cansleep(struct gpio_desc*, int);
struct regulator { char name[16]; int on; };
struct regulator *devm_regulator_get(struct device*, const char*);
int regulator_enable(struct regulator*);
int regulator_disable(struct regulator*);
#define IS_ERR(p) ((uintptr_t)(p) >= (uintptr_t)-4095UL)
#define PTR_ERR(p) ((long)(p))
void *devm_kzalloc(struct device*, size_t, int);
#define devm_add_action_or_reset(d,f,a) (0)
struct input_dev *devm_input_allocate_device(struct device*);
int devm_request_threaded_irq(struct device*, int, void*, void*, unsigned long, const char*, void*);
#define dev_err(d,...) fprintf(stderr,"[mine-err] " __VA_ARGS__)
#define dev_info(d,...) fprintf(stderr,"[mine-info] " __VA_ARGS__)
#define dev_dbg(d,...) ((void)0)
#define dev_err_ratelimited dev_err
#define dev_info_ratelimited dev_info
#define dev_dbg_ratelimited dev_dbg
#define dev_err_probe(d,e,...) (fprintf(stderr,"[mine-err] " __VA_ARGS__), (e))
void fsleep(unsigned long);
void msleep(unsigned long);
void usleep_range(unsigned long, unsigned long);
u16 crc_ccitt(u16, const u8*, size_t);
static inline u16 get_unaligned_le16(const void*p){ const u8*b=p; return b[0]|(b[1]<<8); }
static inline u32 get_unaligned_be32(const void*p){ const u8*b=p; return ((u32)b[0]<<24)|((u32)b[1]<<16)|((u32)b[2]<<8)|b[3]; }
#endif
#define unlikely(x) (x)
#define fts_spi_buf_show(a, b) ((void)0)
#define FTS_PRESSURE_SCALE 85
#define va_start(a, b) __builtin_va_start(a, b)
#define va_end(a) __builtin_va_end(a)
#ifndef EV_KEY
#define EV_KEY 0x01
#endif
void disable_irq(int);
void enable_irq(int);
#define to_spi_device(d) ((struct spi_device *)(d))
static inline void *spi_get_drvdata(struct spi_device *s) { return s->drvdata; }
struct dev_pm_ops { int (*suspend)(struct device *); int (*resume)(struct device *); };
#define SYSTEM_SLEEP_PM_OPS(s, r) .suspend = s, .resume = r
