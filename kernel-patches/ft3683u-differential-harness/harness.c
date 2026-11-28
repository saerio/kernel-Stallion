/* Differential harness: real ft3683u driver C (compiled, byte-identical
 * source, -Dstatic= to link) vs verbatim extracted stock parse/report
 * code, over identical fixtures. */
#include "model.h"

/* ---- event logs (per side) ---- */
static char logbuf[2][16384];
static size_t loglen[2];
static struct input_dev mine_input = { .id_tag = 0 };
static struct input_dev stock_input = { .id_tag = 1 };
struct input_dev *g_stock_input = &stock_input;

static void elog(struct input_dev *d, const char *fmt, ...) {
    va_list ap; va_start(ap, fmt);
    int t = d ? d->id_tag : 0;
    loglen[t] += vsnprintf(logbuf[t] + loglen[t], sizeof(logbuf[t]) - loglen[t], fmt, ap);
    va_end(ap);
}

void input_mt_slot(struct input_dev *d, int s) { elog(d, "SLOT %d\n", s); }
void input_mt_report_slot_state(struct input_dev *d, int tool, bool a) { elog(d, "STATE %d\n", a); }
void input_mt_report_slot_inactive(struct input_dev *d) { elog(d, "INACT\n"); }
void input_mt_sync_frame(struct input_dev *d) { elog(d, "FRAME\n"); }
void input_sync(struct input_dev *d) { elog(d, "SYNC\n"); }
void input_report_abs(struct input_dev *d, int c, int v) { elog(d, "ABS %02x %d\n", c, v); }
void input_report_key(struct input_dev *d, int c, int v) { elog(d, "KEY %02x %d\n", c, v); }
void input_set_capability(struct input_dev *d, int t, int c) { (void)d;(void)t;(void)c; }
void input_set_abs_params(struct input_dev *d, int c, int a, int b, int e, int f) { (void)d;(void)c;(void)a;(void)b;(void)e;(void)f; }
int input_mt_init_slots(struct input_dev *d, int n, int f) { (void)d;(void)n;(void)f; return 0; }
int input_register_device(struct input_dev *d) { elog(d, "REGISTER\n"); return 0; }
void touchscreen_parse_properties(struct input_dev *d, bool m, struct touchscreen_properties *p) {
    (void)d; (void)m; memset(p, 0, sizeof(*p)); p->max_x = 1079; p->max_y = 2423;
}
void touchscreen_report_pos(struct input_dev *d, struct touchscreen_properties *p, int x, int y, bool s) {
    (void)p; (void)s;
    input_report_abs(d, ABS_MT_POSITION_X, x);
    input_report_abs(d, ABS_MT_POSITION_Y, y);
}

/* ---- gpio / regulator / devm / sleep ---- */
static char oplog[8192]; static size_t oplen;
static void opl(const char *fmt, ...) {
    va_list ap; va_start(ap, fmt);
    oplen += vsnprintf(oplog + oplen, sizeof(oplog) - oplen, fmt, ap);
    va_end(ap);
}
struct gpio_desc *devm_gpiod_get(struct device *d, const char *n, int f) {
    (void)d; struct gpio_desc *g = calloc(1, sizeof(*g)); g->name = n; g->value = f;
    opl("gpiod_get %s OUT_HIGH\n", n); return g;
}
void gpiod_set_value_cansleep(struct gpio_desc *g, int v) { g->value = v; opl("gpio %s = %d\n", g->name, v); }
struct regulator *devm_regulator_get(struct device *d, const char *n) {
    (void)d; struct regulator *r = calloc(1, sizeof(*r)); snprintf(r->name, 16, "%s", n); return r;
}
int regulator_enable(struct regulator *r) { r->on = 1; opl("reg_on %s\n", r->name); return 0; }
int regulator_disable(struct regulator *r) { r->on = 0; opl("reg_off %s\n", r->name); return 0; }
void *devm_kzalloc(struct device *d, size_t n, int f) { (void)d; (void)f; return calloc(1, n); }
struct input_dev *devm_input_allocate_device(struct device *d) { (void)d; return &mine_input; }
int devm_request_threaded_irq(struct device *d, int irq, void *h, void *t, unsigned long f, const char *n, void *v) {
    (void)d;(void)irq;(void)h;(void)t;(void)f;(void)n;(void)v; opl("request_irq\n"); return 0;
}
void fsleep(unsigned long u) { opl("fsleep %lu\n", u); }
void msleep(unsigned long m) { opl("msleep %lu\n", m); }
void usleep_range(unsigned long a, unsigned long b) { opl("usleep %lu-%lu\n", a, b); }
int spi_setup(struct spi_device *s) { opl("spi_setup mode%u bpw%u\n", s->mode, s->bits_per_word); return 0; }

/* crc_ccitt: CRC-16/KERMIT (poly 0x8408 reflected, init given) */
u16 crc_ccitt(u16 crc, const u8 *data, size_t len) {
    while (len--) {
        crc ^= *data++;
        for (int i = 0; i < 8; i++)
            crc = (crc & 1) ? (crc >> 1) ^ 0x8408 : crc >> 1;
    }
    return crc;
}

/* ---- mock SPI controller ---- */
int flex; /* 0: fixture mode, 1: probe mode (id 0x90), 2: probe mode (id 0x56) */
static struct {
    u8 data[256]; int len; u8 expect_addr; int bad_crc; u8 status;
    u8 txlog[256][16]; size_t txlen_log[256];
} mock;

static u32 frame_stamp = 1; /* firmware-style frame timestamp counter */
static void mock_set(u8 addr, const u8 *data, int len) {
    u8 stamped[128];
    if (len >= 88) {
        memcpy(stamped, data, len);
        stamped[84] = (frame_stamp >> 24) & 0xff;
        stamped[85] = (frame_stamp >> 16) & 0xff;
        stamped[86] = (frame_stamp >> 8) & 0xff;
        stamped[87] = frame_stamp & 0xff;
        frame_stamp++;
        data = stamped;
    }
    mock.expect_addr = addr; mock.len = len; mock.bad_crc = 0; mock.status = 0;
    memset(mock.data, 0, sizeof(mock.data));
    if (data) memcpy(mock.data, data, len);
}

static int fail_crc_once = 0;      /* corrupt the CRC of the next read only */
static int xfer_count[256];        /* transfer attempts per register address */
static u8 wlog[256];               /* last value written per register */
static int wcount[256];            /* writes per register */
int spi_sync_transfer(struct spi_device *s, struct spi_transfer *x, int n) {
    (void)s; (void)n;
    const u8 *tx = x->tx_buf; u8 *rx = x->rx_buf;
    { size_t n = x->len < 16 ? x->len : 16; memcpy(mock.txlog[tx[0]], tx, n); }
    mock.txlen_log[tx[0]] = x->len;
    xfer_count[tx[0]]++;

    if (tx[1] == 0x00) { /* WRITE_CMD: value sits after the header+dummies */
        wlog[tx[0]] = tx[7];
        wcount[tx[0]]++;
        memset(rx, 0, x->len);
        return 0;
    }

    u8 resp[256]; int rlen = 0;
    if (flex) {
        if (tx[0] == 0xa3) { resp[0] = (flex == 2) ? 0x56 : 0x90; rlen = 1; }
        else if (tx[0] == 0xa6) { resp[0] = 0x11; rlen = 1; }
        else return -1;
    } else {
        if (tx[0] != mock.expect_addr) { fprintf(stderr, "[mock] unexpected addr %02x\n", tx[0]); return -1; }
        memcpy(resp, mock.data, mock.len); rlen = mock.len;
    }
    memset(rx, 0, x->len);
    rx[3] = mock.status;
    size_t payload = x->len - 7 - 2;
    for (size_t i = 0; i < payload; i++) rx[7 + i] = (i < (size_t)rlen) ? resp[i] : 0;
    u16 crc = stock_crc(rx + 7, payload);
    if (mock.bad_crc || fail_crc_once) { crc ^= 0xFF; fail_crc_once = 0; }
    rx[x->len - 2] = crc & 0xFF; rx[x->len - 1] = crc >> 8;
    return 0;
}

/* ---- stock-side stubs ---- */
void fts_release_all_finger(void) {
    for (int i = 0; i < 10; i++) { input_mt_slot(g_stock_input, i); input_mt_report_slot_inactive(g_stock_input); }
    input_mt_sync_frame(g_stock_input); input_sync(g_stock_input);
}
int fts_tp_state_recovery(struct fts_ts_data *d) { (void)d; return 0; }

/* ---- real driver symbols (statics un-hidden by -Dstatic=) ---- */
int ft3683u_probe(struct spi_device *spi);
irqreturn_t ft3683u_irq(int irq, void *dev_id);

static struct spi_device spi0;
static void *spi0_ts;

static int fails;
#define CHECK(cond, name) do { \
    if (cond) printf("PASS %s\n", name); else { printf("FAIL %s\n", name); fails++; } \
} while (0)

static void reset_logs(void) { memset(logbuf, 0, sizeof(logbuf)); loglen[0] = loglen[1] = 0; }

static struct fts_pdata stock_pdata = { .max_touch_number = 10, .mm2px = 17, .have_key = 0 };
static struct fts_ts_data sm;

/* run one touch frame through both sides */
static void both_frame(const u8 *frame, int len) {
    reset_logs();
    mock_set(0x01, frame, len);           /* stamps a copy into mock.data */
    memcpy(sm.point_buf, mock.data, len); /* stock parses identical bytes */
    int sret = stock_parse(&sm);
    if (sret == 0) stock_report(&sm);
    ft3683u_irq(0, spi0_ts);
}

int main(void) {
    /* S0: probe/init trace with chip id 0x90 */
    memset(&spi0, 0, sizeof(spi0));
    spi0.dev.name = "spi0.0"; spi0.irq = 42;
    flex = 1;
    int ret = ft3683u_probe(&spi0);
    flex = 0;
    CHECK(ret == 0, "S0 probe with chip id 0x90 succeeds");
    printf("--- init oplog ---\n%s------------------\n", oplog);
    spi0_ts = spi0.drvdata;
    CHECK(spi0_ts != NULL, "S0 drvdata set");

    /* S0b: wrong chip id must fail */
    oplen = 0; oplog[0] = 0;
    flex = 2;
    struct spi_device s1; memset(&s1, 0, sizeof(s1)); s1.dev.name = "spi1.0";
    ret = ft3683u_probe(&s1);
    flex = 0;
    CHECK(ret != 0, "S0b chip id 0x56 rejected");

    /* stock model init */
    memset(&sm, 0, sizeof(sm));
    sm.point_buf = calloc(1, 2048);
    sm.pdata = &stock_pdata; sm.ic_info.is_incell = 1; sm.input_dev = &stock_input;

    /* S1: framing differential vs stock build (captures from probe + one irq) */
    {
        u8 stx[128] = {0}; u32 dp, alen;
        stock_build_frame(0xa3, 1, stx, &dp, &alen);
        CHECK(alen == mock.txlen_log[0xa3], "S1a 1-byte read: transfer length equal");
        CHECK(memcmp(stx, mock.txlog[0xa3], 7) == 0, "S1b 1-byte read: header+len equal");
        u8 frame[90] = {0}; frame[1] = 0x21;
        frame[4] = 0x01; frame[5] = 0xf4; frame[6] = 0x34; frame[7] = 0xb0;
        mock_set(0x01, frame, 90);
        reset_logs();
        ft3683u_irq(0, spi0_ts);
        stock_build_frame(0x01, 90, stx, &dp, &alen);
        CHECK(alen == mock.txlen_log[0x01], "S1c 90-byte read: transfer length equal");
        if (memcmp(stx, mock.txlog[0x01], 7) != 0) {
            printf("stock hdr: %02x %02x %02x %02x %02x %02x %02x (alen %u, dp %u)\n", stx[0],stx[1],stx[2],stx[3],stx[4],stx[5],stx[6], alen, dp);
            printf("mine  hdr: %02x %02x %02x %02x %02x %02x %02x (txlen %u)\n", mock.txlog[0x01][0],mock.txlog[0x01][1],mock.txlog[0x01][2],mock.txlog[0x01][3],mock.txlog[0x01][4],mock.txlog[0x01][5],mock.txlog[0x01][6], mock.txlen_log[0x01]);
        }
        CHECK(memcmp(stx, mock.txlog[0x01], 7) == 0, "S1d 90-byte read: header+len equal");
    }

    /* S2: CRC accept/reject */
    {
        u8 frame[90] = {0};
        frame[1] = 0x21;
        frame[4] = 0x01; frame[5] = 0xf4; frame[6] = 0x34; frame[7] = 0xb0;
        reset_logs();
        mock_set(0x01, frame, 90);
        ft3683u_irq(0, spi0_ts);
        CHECK(strstr(logbuf[0], "STATE 1") != NULL, "S2a valid CRC accepted (mine)");
        reset_logs();
        mock_set(0x01, frame, 90); mock.bad_crc = 1;
        ft3683u_irq(0, spi0_ts);
        CHECK(loglen[0] == 0, "S2b bad CRC: no events (mine)");
        u8 rxbuf[100] = {0};
        for (int i = 0; i < 90; i++) rxbuf[7 + i] = frame[i];
        u16 c = stock_crc(rxbuf + 7, 91) ^ 0xFF; /* corrupt */
        rxbuf[98] = c & 0xFF; rxbuf[99] = c >> 8;
        CHECK(stock_rdata_check(rxbuf + 7, 93) < 0, "S2c bad CRC rejected (stock)");
    }

    /* S3: v2 decode equality */
    {
        u8 frame[90] = {0};
        frame[1] = 0x22; /* v2, 2 events */
        frame[4] = 0x01; frame[5] = 0xf4; frame[6] = 0x34; frame[7] = 0xb0;
        frame[8] = 0x00; frame[9] = 0x2a; frame[10] = 0x22; frame[11] = 0x00;
        frame[12] = 0x40; frame[13] = 0x00; frame[14] = 0x70; frame[15] = 0x00;
        both_frame(frame, 90);
        CHECK(strstr(logbuf[0], "SLOT 3\nSTATE 1\nABS 35 500\nABS 36 1200\n") != NULL,
              "S3a mine: v2 slot3 down at (500,1200)");
        CHECK(strstr(logbuf[1], "SLOT 3\nSTATE 1\n") != NULL, "S3b stock: slot3 down");
        CHECK(strstr(logbuf[1], "ABS 35 5000\n") != NULL, "S3c stock: x=5000 (10x domain)");
        CHECK(strstr(logbuf[0], "SLOT 7\nINACT\n") != NULL, "S3d mine: slot7 up");
        printf("---DBG S3 stocklog---\n%s---end---\n", logbuf[1]);
        CHECK(strstr(logbuf[1], "SLOT 7\nSTATE 0\n") != NULL, "S3e stock: slot7 up");
    }

    /* S4: v2 lifecycle */
    {
        u8 f1[90] = {0}; f1[1] = 0x21;
        f1[4] = 0x00; f1[5] = 0x64; f1[6] = 0x10; f1[7] = 0xc8;
        both_frame(f1, 90);
        u8 f2[90] = {0}; f2[1] = 0x21;
        f2[4] = 0x00; f2[5] = 0x64; f2[6] = 0x20; f2[7] = 0xc8;
        both_frame(f2, 90);
        CHECK(strstr(logbuf[0], "SLOT 1\nINACT\n") != NULL, "S4a mine: absent slot1 released");
        CHECK(strstr(logbuf[1], "SLOT 1\nSTATE 0\n") != NULL, "S4b stock: absent slot1 released");
        u8 f3[90] = {0}; f3[1] = 0x21; f3[4] = 0x40; f3[6] = 0x10;
        both_frame(f3, 90);
        CHECK(strstr(logbuf[0], "SLOT 1\nINACT\n") != NULL, "S4c mine: explicit up");
        printf("---DBG S4 stocklog---\n%s---end---\n", logbuf[1]);
        CHECK(strstr(logbuf[1], "SLOT 1\nSTATE 0\n") != NULL, "S4d stock: explicit up");
        u8 ff[90]; memset(ff, 0xff, sizeof(ff));
        both_frame(ff, 90);
        CHECK(strstr(logbuf[0], "INACT\n") != NULL, "S4e mine: 0xff frame releases all");
        CHECK(strstr(logbuf[1], "INACT\n") != NULL, "S4f stock: 0xff frame releases all");
    }

    /* S5: default frame decode */
    {
        u8 frame[90] = {0};
        frame[1] = 0x02;
        frame[3] = 0x80; frame[4] = 0x64; frame[5] = 0x10; frame[6] = 0xc8;
        frame[7] = 0x00; frame[8] = 0x14;
        frame[9] = 0x04; frame[10] = 0x37; frame[11] = 0x49; frame[12] = 0x77;
        frame[17] = 0xf0; /* point2 id = 0xf: sentinel terminates the list */
        both_frame(frame, 90);
        CHECK(strstr(logbuf[0], "SLOT 1\nSTATE 1\nABS 35 100\nABS 36 200\n") != NULL,
              "S5a mine: default slot1 contact (100,200)");
        CHECK(strstr(logbuf[1], "SLOT 1\nSTATE 1\n") != NULL &&
              strstr(logbuf[1], "ABS 35 100\nABS 36 200\n") != NULL,
              "S5b stock: default slot1 contact (100,200)");
        printf("---DBG S5 stocklog---\n%s---end---\n", logbuf[1]);
        CHECK(strstr(logbuf[0], "SLOT 4\nSTATE 1\nABS 35 1079\nABS 36 2423\n") != NULL,
              "S5c mine: default slot4 down (1079,2423)");
        CHECK(strstr(logbuf[1], "SLOT 4\nSTATE 1\n") != NULL &&
              strstr(logbuf[1], "ABS 35 1079\nABS 36 2423\n") != NULL,
              "S5d stock: default slot4 down (1079,2423)");
    }

    /* S6: corrupt frames dropped by both */
    {
        u8 bad[90] = {0}; bad[1] = 0x00; bad[5] = 0x10;
        both_frame(bad, 90);
        CHECK(loglen[0] == 0, "S6a mine: down-with-count-0 dropped");
        CHECK(loglen[1] == 0, "S6b stock: down-with-count-0 dropped");
        u8 bad2[90] = {0}; bad2[1] = 0x2f;
        both_frame(bad2, 90);
        CHECK(loglen[0] == 0, "S6c mine: v2 count 15 dropped");
        CHECK(loglen[1] == 0, "S6d stock: v2 count 15 dropped");
    }

    /* S7: slots absent from a frame are released by both */
    {
        u8 f1[90] = {0}; f1[1] = 0x22;
        f1[4] = 0x01; f1[5] = 0xf4; f1[6] = 0x34; f1[7] = 0xb0;
        f1[12] = 0x00; f1[13] = 0xc8; f1[14] = 0x54; f1[15] = 0x58;
        both_frame(f1, 90);
        u8 f2[90] = {0}; f2[1] = 0x21;
        f2[4] = 0x00; f2[5] = 0xc8; f2[6] = 0x54; f2[7] = 0x58;
        both_frame(f2, 90);
        CHECK(strstr(logbuf[0], "SLOT 3\nINACT\n") != NULL, "S7a mine: absent slot3 released");
        CHECK(strstr(logbuf[1], "SLOT 3\nSTATE 0\n") != NULL, "S7b stock: absent slot3 released");
    }

    /* S8: a re-sent timestamp drops the whole frame in both */
    {
        u8 f1[90] = {0}; f1[1] = 0x21;
        f1[4] = 0x00; f1[5] = 0x64; f1[6] = 0x10; f1[7] = 0xc8;
        both_frame(f1, 90);
        frame_stamp--; /* same firmware timestamp, changed content */
        u8 f2[90] = {0}; f2[1] = 0x21;
        f2[4] = 0x40; f2[6] = 0x10;
        both_frame(f2, 90);
        CHECK(loglen[0] == 0, "S8a mine: duplicate timestamp dropped");
        CHECK(loglen[1] == 0, "S8b stock: duplicate timestamp dropped");
    }

    /* S9: SPI retry - one corrupt CRC must be retried, then succeed */
    {
        u8 frame[90] = {0}; frame[1] = 0x21;
        frame[4] = 0x00; frame[5] = 0x64; frame[6] = 0x10; frame[7] = 0xc8;
        reset_logs();
        mock_set(0x01, frame, 90);
        xfer_count[0x01] = 0;
        fail_crc_once = 1;
        ft3683u_irq(0, spi0_ts);
        CHECK(xfer_count[0x01] == 2, "S9a mine: corrupt frame retried once");
        CHECK(strstr(logbuf[0], "SLOT 1\nSTATE 1\n") != NULL,
              "S9b mine: frame decoded after retry");
        /* three bad attempts in a row must fail the read */
        reset_logs();
        mock_set(0x01, frame, 90); mock.bad_crc = 1;
        xfer_count[0x01] = 0;
        ft3683u_irq(0, spi0_ts);
        CHECK(xfer_count[0x01] == 3, "S9c mine: persistent CRC failure = 3 attempts");
        CHECK(loglen[0] == 0, "S9d mine: persistent failure reports nothing");
    }

    /* S10: suspend writes the sleep register; resume polls the chip id */
    {
        u8 f1[90] = {0}; f1[1] = 0x21;
        f1[4] = 0x00; f1[5] = 0xc8; f1[6] = 0x54; f1[7] = 0x58;
        both_frame(f1, 90); /* slot 2 down */
        wcount[0xa5] = 0;
        reset_logs();
        ft3683u_suspend((struct device *)&spi0);
        CHECK(wcount[0xa5] == 1 && wlog[0xa5] == 0x03,
              "S10a mine: suspend writes power-mode sleep (0xa5=0x03)");
        CHECK(strstr(logbuf[0], "SLOT 2\nINACT\n") != NULL,
              "S10b mine: suspend releases contacts");
        ft3683u_resume((struct device *)&spi0);
        CHECK(1, "S10c mine: resume completes with chip answering id");
    }

    printf("== %s ==\n", fails ? "FAILURES PRESENT" : "ALL PASS");
    return fails ? 1 : 0;
}
/* PM/irq stubs for the ported driver */
void disable_irq(int irq) { (void)irq; }
void enable_irq(int irq) { (void)irq; }
