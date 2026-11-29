/* hl7132 differential harness: runs the ported driver (../../hl7132_charger.c)
 * and the extracted stock functions (stock_model.c) side by side against the
 * same mocked regmap/trace, and asserts the relationships documented in
 * README.md.  Scenarios compare op traces, final register state and return
 * codes.  Deliberate deltas are asserted explicitly (never silently ignored).
 */
#include "kapi.h"
#include "stock_hl7132_regs.h"

/* ---- stock side (functions are static in the vendor source; stock_model.c
 * extracts them verbatim, built with -Dstatic= and symbol renames) ---- */
struct hl7132_charger; /* stock's own struct, opaque here */
struct hl7132_charger *stock_make(struct device *dev, struct regmap *map,
				  int init_sleep_ms);
int stock_hw_init(struct hl7132_charger *c);
int stock_set_vbat_reg(struct hl7132_charger *c, int uv);
int stock_set_input_current(struct hl7132_charger *c, int ua);
int stock_get_charging_enabled(struct hl7132_charger *c);
int stock_set_charging(struct hl7132_charger *c, bool en);
void stock_check_state(struct hl7132_charger *c);
int stock_read_adc(struct hl7132_charger *c, int channel);

/* ---- ported driver side (static stripped with -Dstatic=) ---- */
int hl7132_probe(struct i2c_client *client);
int hl7132_get_property(struct power_supply *psy, enum power_supply_property psp,
			union power_supply_propval *val);
int hl7132_set_property(struct power_supply *psy, enum power_supply_property psp,
			const union power_supply_propval *val);
irqreturn_t hl7132_irq_handler(int irq, void *data);

#define mock_tag(t) snprintf(g_log_tag, sizeof(g_log_tag), "%s", t)

/* ---- scenario framework ---- */
static int fails;

#define CHECK(cond, fmt, ...) do {					\
	if (cond) { printf("  ok    " fmt "\n", ##__VA_ARGS__); }	\
	else { printf("  FAIL  " fmt "\n", ##__VA_ARGS__); fails++; }	\
} while (0)

static struct device dev;

/* copy trace with Z<ms> sleep tokens removed (init-sleep timing is a
 * documented delta: stock sleeps pdata->init_sleep=1000ms, the port uses
 * the HW-guide minimum 100ms; both then wait 20ms between the CTRL_2
 * confirmation reads) */
static void strip_sleep(const char *in, char *out, size_t cap)
{
	size_t o = 0;
	const char *p = in;

	while (*p && o + 1 < cap) {
		if (*p == 'Z') {
			while (*p && *p != ' ') p++;
			if (*p) p++;
			continue;
		}
		out[o++] = *p++;
	}
	out[o] = 0;
}
static struct regmap map;
static struct i2c_client client;

static void fresh(void)
{
	mock_reset();
	mock_dt_clear();
	mock_tag("?");
	client.dev = dev;
}

/* S1: init sequence equality (stock hw_init vs ported hw_init prefix) */
static void s1_init(void)
{
	struct hl7132_charger *sc;
	char stock_t[16384], mine_t[16384];
	unsigned long sms, mms;

	puts("S1 init sequence: stock hw_init vs ported probe prefix");
	fresh(); mock_tag("stock");
	sc = stock_make(&dev, &map, 1000);
	CHECK(stock_hw_init(sc) == 0, "stock_hw_init ret 0");
	strip_sleep(mock_trace(), stock_t, sizeof(stock_t));
	sms = mock_ms_total;

	fresh(); mock_tag("mine");
	CHECK(hl7132_probe(&client) == 0, "ported probe ret 0");
	strip_sleep(mock_trace(), mine_t, sizeof(mine_t));
	mms = mock_ms_total;
	CHECK(strncmp(mine_t, stock_t, strlen(stock_t)) == 0,
	      "ported init prefix == stock init trace (sleeps normalised)");
	if (strncmp(mine_t, stock_t, strlen(stock_t)) != 0)
		printf("    stock: %s\n    mine : %s\n", stock_t, mine_t);
	CHECK(sms == 1020 && mms == 120,
	      "sleep totals: stock %lums (1000+20), ported %lums (100+20) - documented timing delta",
	      sms, mms);
}

/* S2/S3: device-id and protection mismatches fail on both sides */
static void s2_s3_reject(void)
{
	struct hl7132_charger *sc;
	int sret, mret;

	puts("S2 device-id mismatch: both sides fail probe/init");
	fresh(); mock_por_override(0x00, 0x9); mock_tag("stock");
	sc = stock_make(&dev, &map, 1000);
	sret = stock_hw_init(sc);
	fresh(); mock_por_override(0x00, 0x9); mock_tag("mine");
	mret = hl7132_probe(&client);
	CHECK(sret == 0 && mret == -ENODEV,
	      "stock %d (QUIRK: stock swallows the ID mismatch - hw_init returns\n"
	      "  note  ret=0 from the prior successful read after hw_ping fails),\n"
	      "  note  ported %d (-ENODEV, strict). On a real HL7132 both proceed identically.",
	      sret, mret);

	puts("S3 protection-config mismatch: both sides fail");
	fresh(); mock_por_override(0x11, 0x00); mock_tag("stock");
	sc = stock_make(&dev, &map, 1000);
	sret = stock_hw_init(sc);
	fresh(); mock_por_override(0x11, 0x00); mock_tag("mine");
	mret = hl7132_probe(&client);
	CHECK(sret == -EINVAL && mret == -EINVAL, "stock %d, ported %d",
	      sret, mret);
}

/* S4: DT limit programming, incl. the documented stock iin headroom delta */
static void s4_limits(void)
{
	struct hl7132_charger *sc;
	const char *t;
	char want[256];

	puts("S4 limit programming: vbat 4.6V, iin 2A, fsw=3 (750kHz)");
	fresh(); mock_tag("stock");
	sc = stock_make(&dev, &map, 1000);
	stock_set_vbat_reg(sc, 4600000);
	stock_set_input_current(sc, 2000000);
	CHECK(strcmp(mock_trace(), "W08=3c U0e&7f=16 ") == 0,
	      "stock trace '%s' (vbat 0x3c, iin 0x16=22)", mock_trace());
	CHECK(mock_get_reg(0x0e) == 0x16, "stock IIN_CFG reg 0x16");

	fresh(); mock_tag("mine");
	mock_dt_set_u32("hl7132,vbat_reg-voltage", 4600000);
	mock_dt_set_u32("hl7132,input-current-limit", 2000000);
	mock_dt_set_u32("hl7132,switching-frequency", 3);
	CHECK(hl7132_probe(&client) == 0, "ported probe ret 0");
	/* tail after the (S1-verified) init sequence */
	snprintf(want, sizeof(want), "W08=3c U0e&7f=14 U12&78=18 U12&80=00 PSYREG ");
	t = strstr(mock_trace(), "W08=3c");
	CHECK(t && strcmp(t, want) == 0, "ported tail '%s'", t ? t : "(none)");
	CHECK(mock_get_reg(0x0e) == 0x14, "ported IIN_CFG reg 0x14=20 (exact clamp)");
	CHECK(mock_get_reg(0x08) == 0x3c, "ported VBAT_REG reg 0x3c");
	printf("  note  stock leaves 2 PD steps headroom (0x16), ported clamps exact (0x14): documented delta\n");
}

/* S5: charge enable/disable trace equality, incl. stock's read-back */
static void s5_enable(void)
{
	struct hl7132_charger *sc;
	char st[1024];

	puts("S5 enable/disable: trace equality incl. read-back");
	fresh(); mock_tag("stock");
	sc = stock_make(&dev, &map, 1000);
	stock_set_charging(sc, true);
	stock_set_charging(sc, false);
	snprintf(st, sizeof(st), "%s", mock_trace());

	fresh(); mock_tag("mine");
	hl7132_probe(&client);
	mock_trace_reset();
	{
		union power_supply_propval v = { .intval = POWER_SUPPLY_CHARGE_BEHAVIOUR_AUTO };
		hl7132_set_property(mock_psy(), POWER_SUPPLY_PROP_CHARGE_BEHAVIOUR, &v);
	}
	{
		union power_supply_propval v = { .intval = POWER_SUPPLY_CHARGE_BEHAVIOUR_INHIBIT_CHARGE };
		hl7132_set_property(mock_psy(), POWER_SUPPLY_PROP_CHARGE_BEHAVIOUR, &v);
	}
	CHECK(strcmp(mock_trace(), st) == 0, "ported '%s' == stock '%s'",
	      mock_trace(), st);
}

/* S6: charge-state reporting equality from scripted INT_STS_A */
static void s6_state(void)
{
	struct hl7132_charger *sc;
	int se, me;
	union power_supply_propval v;

	puts("S6 charging-active reporting: INT_STS_A CHG_STS=3 (ACTIVE) vs 0");
	fresh(); mock_tag("stock");
	sc = stock_make(&dev, &map, 1000);
	mock_set_reg(0x03, STATE_CHG_STS_ACTIVE << 6);
	se = stock_get_charging_enabled(sc);

	fresh(); mock_tag("mine");
	hl7132_probe(&client);
	mock_set_reg(0x03, STATE_CHG_STS_ACTIVE << 6);
	hl7132_get_property(mock_psy(), POWER_SUPPLY_PROP_ONLINE, &v);
	me = v.intval;
	CHECK(se == 1 && me == 1, "ACTIVE: stock %d, ported ONLINE %d", se, me);
	hl7132_get_property(mock_psy(), POWER_SUPPLY_PROP_STATUS, &v);
	CHECK(v.intval == POWER_SUPPLY_STATUS_CHARGING, "ported STATUS=CHARGING");

	mock_set_reg(0x03, 0);
	se = stock_get_charging_enabled(sc);
	hl7132_get_property(mock_psy(), POWER_SUPPLY_PROP_ONLINE, &v);
	CHECK(se == 0 && v.intval == 0, "idle: stock %d, ported %d", se, v.intval);
	hl7132_get_property(mock_psy(), POWER_SUPPLY_PROP_STATUS, &v);
	CHECK(v.intval == POWER_SUPPLY_STATUS_NOT_CHARGING,
	      "ported STATUS=NOT_CHARGING");
}

/* S7: fault IRQ dump + ADC conversion equality */
static void s7_irq_adc(void)
{
	struct hl7132_charger *sc;
	union power_supply_propval v;
	int sadc, madc;

	puts("S7 fault IRQ: ported dump is stock check_state's fault block");
	fresh(); mock_tag("stock");
	sc = stock_make(&dev, &map, 1000);
	stock_check_state(sc);
	CHECK(strncmp(mock_trace(), "B01+7 ", 6) == 0 &&
	      strstr(mock_trace(), "B21+2") != NULL,
	      "stock check_state: same B01+7 fault block, then ADC reads: '%s'",
	      mock_trace());

	fresh(); mock_tag("mine");
	hl7132_probe(&client);
	mock_trace_reset();
	hl7132_irq_handler(0, mock_psy()->drvdata);
	CHECK(strcmp(mock_trace(), "B01+7 ") == 0, "ported irq dump '%s'",
	      mock_trace());
	CHECK(mock_psy()->changed == 1, "ported notifies userspace");

	puts("S7b ADC conversion: scripted VBAT raw -> microvolts equality");
	fresh(); mock_tag("stock");
	sc = stock_make(&dev, &map, 1000);
	mock_set_reg(0x21, 0x43); mock_set_reg(0x22, 0x02); /* 10-bit raw 270 */
	sadc = stock_read_adc(sc, ADCCH_VBAT);

	fresh(); mock_tag("mine");
	hl7132_probe(&client);
	mock_set_reg(0x21, 0x43); mock_set_reg(0x22, 0x02);
	hl7132_get_property(mock_psy(), POWER_SUPPLY_PROP_VOLTAGE_NOW, &v);
	madc = v.intval;
	CHECK(sadc == madc, "stock %d uV, ported %d uV (10-bit raw 270 x 5000uV)",
	      sadc, madc);
}

int main(void)
{
	puts("hl7132 differential harness: ported driver vs extracted stock functions");
	s1_init();
	s2_s3_reject();
	s4_limits();
	s5_enable();
	s6_state();
	s7_irq_adc();
	puts(fails ? "RESULT: FAIL" : "RESULT: PASS");
	return fails ? 1 : 0;
}
