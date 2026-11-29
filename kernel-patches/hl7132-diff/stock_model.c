/* Stock HL7132 functions extracted VERBATIM from google-modules/bms
 * hl7132_charger.c (GrapheneOS-Archive mirror, branch 16). Compiled with
 * -D renames (stock_*), -Dstatic= and the harness kapi stubs. Only the
 * surrounding framework is stubbed; function bodies are untouched.
 */
#include "kapi.h"
#include "stock_hl7132_regs.h"

struct hl7132_pdata { int init_sleep; };
struct hl7132_charger {
	struct device *dev;
	struct regmap *regmap;
	struct hl7132_pdata *pdata;
};

#define PD_MSG_TA_CUR_STEP 50000 /* uA, stock hl7132_charger.c line 108 */

static int hl7132_hw_ping(struct hl7132_charger *hl7132)
{
	unsigned int val = 0;
	int ret;

	/* Read Device info register to check the incomplete I2C operation */
	ret = regmap_read(hl7132->regmap, HL7132_REG_DEVICE_ID, &val);
	val = val & HL7132_BIT_DEV_ID;
	if ((ret < 0) || (val != HL7132_DEVICE_ID)) {
		ret = regmap_read(hl7132->regmap, HL7132_REG_DEVICE_ID, &val);
		val = val & HL7132_BIT_DEV_ID;
	}
	if ((ret < 0) || (val != HL7132_DEVICE_ID)) {
		dev_err(hl7132->dev,
			"reading DEVICE_ID failed, val=%#x ret=%d\n",
			val, ret);
		return -EINVAL;
	}

	return 0;
}

static int hl7132_hw_init(struct hl7132_charger *hl7132)
{
	int ret = 0;

	unsigned int reg_value;
	unsigned int reg_ctrl_0, reg_ctrl_1, track_ov_uv, ctrl_0;
	unsigned int vbat_ovp_th, iin_ocp_th, iin_ucp_th;
	unsigned int track_ov, track_uv;

	/* HW integration guide section 4.1.1 */
	dev_info(hl7132->dev, "%s: Triggering soft reset\n", __func__);
	regmap_update_bits(hl7132->regmap, HL7132_REG_CTRL_2,
			   HL7132_BITS_SFT_RST,
			   HL7132_SFT_RESET << MASK2SHIFT(HL7132_BITS_SFT_RST));
	/* regmap_update_bits will always report a failure after soft reset,
	 * so confirm that it succeeded by making sure HL7132_REG_CTRL_2 is back
	 * to default after waiting for soft reset to complete - chip holds I2C
	 * BUS for ~6ms after reset is triggered. Wait 100ms as per HW
	 * integration guide.
	 */
	msleep(hl7132->pdata->init_sleep);

	ret = regmap_read(hl7132->regmap, HL7132_REG_CTRL_2, &reg_value);
	msleep(20);
	ret = regmap_read(hl7132->regmap, HL7132_REG_CTRL_2, &reg_value);
	if (ret < 0) {
		dev_err(hl7132->dev, "%s: Failed to read after soft reset\n",
			__func__);
		return ret;
	}
	if (reg_value != HL7132_CTRL_2_DFT) {
		dev_err(hl7132->dev, "%s: Failed to perform soft reset\n",
			__func__);
		return ret;
	}

	/* HW integration guide section 4.2.1 - check device ID */
	if (hl7132_hw_ping(hl7132))
		return ret;

	/* HW integration guide section 4.2.2 - Set TSBAT_EN_PIN - enable TS
	 * protection and set thresholds
	 */
	/* (used for HW integration guide section 5.6 - TBAT error control) */
	ret = regmap_update_bits(hl7132->regmap, HL7132_REG_CTRL_1,
				 HL7132_BIT_TS_PROT_EN, HL7132_BIT_TS_PROT_EN);
	if (ret < 0)
		return ret;
	ret = regmap_write(hl7132->regmap, HL7132_REG_TS0_TH_0,
			   HL7132_TS0_TH_0_INIT_DFT);
	if (ret < 0)
		return ret;
	ret = regmap_write(hl7132->regmap, HL7132_REG_TS0_TH_1,
			   HL7132_TS0_TH_1_INIT_DFT);
	if (ret < 0)
		return ret;

	/* TODO discussing with HW
	 * HW integration guide section 4.2.7 - set VIN_UV_SEL to 1
	 */
	//ret = regmap_update_bits(hl7132->regmap, HL7132_REG_CTRL_1,
	//			 HL7132_BIT_VIN_UV_SEL, HL7132_BIT_VIN_UV_SEL);
	//if (ret < 0)
	//	return ret;

	/* HW integration guide section 4.2.3 - Disable IBAT OCP */
	ret = regmap_update_bits(hl7132->regmap, HL7132_REG_IBAT_REG,
				 HL7132_BIT_IBAT_OCP_DIS, 1);
	if (ret < 0)
		return ret;

	/* HW integration guide section 4.2.4 - Confirm default protection thresholds */
	ret = regmap_read(hl7132->regmap, HL7132_REG_REG_CTRL_0, &reg_ctrl_0);
	if (ret < 0) {
		dev_err(hl7132->dev, "%s: Failed to read REG_CTRL_0, ret=%d\n",
			__func__, ret);
		return ret;
	}

	ret = regmap_read(hl7132->regmap, HL7132_REG_REG_CTRL_1, &reg_ctrl_1);
	if (ret < 0) {
		dev_err(hl7132->dev, "%s: Failed to read REG_CTRL_1, ret=%d\n",
			__func__, ret);
		return ret;
	}

	ret = regmap_read(hl7132->regmap, HL7132_REG_TRACK_OV_UV, &track_ov_uv);
	if (ret < 0) {
		dev_err(hl7132->dev, "%s: Failed to read TRACK_OV, ret=%d\n",
			__func__, ret);
		return ret;
	}

	ret = regmap_read(hl7132->regmap, HL7132_REG_CTRL_0, &ctrl_0);
	if (ret < 0) {
		dev_err(hl7132->dev, "%s: Failed to read CTRL_0, ret=%d\n",
			__func__, ret);
		return ret;
	}

	vbat_ovp_th = (reg_ctrl_1 & HL7132_BITS_VBAT_OVP_TH) >> MASK2SHIFT(HL7132_BITS_VBAT_OVP_TH);
	if ((vbat_ovp_th) != HL7132_VBAT_OVP_TH_DFT) {
		dev_warn(hl7132->dev,
			 "%s: Unexpected VBAT_OVP_TH value (0x%02x, expected 0x%02x)\n",
			 __func__, vbat_ovp_th, HL7132_VBAT_OVP_TH_DFT);
		return -EINVAL;
	}

	iin_ocp_th = (reg_ctrl_0 & HL7132_BITS_IIN_OCP_TH) >> MASK2SHIFT(HL7132_BITS_IIN_OCP_TH);
	if (iin_ocp_th != HL7132_IIN_OCP_TH_DFT) {
		dev_warn(hl7132->dev,
			 "%s: Unexpected IIN_OCP_TH value (0x%02x, expected 0x%02x)\n",
			 __func__, iin_ocp_th, HL7132_IIN_OCP_TH_DFT);
		return -EINVAL;
	}

	iin_ucp_th = (ctrl_0 & HL7132_BITS_IIN_UCP_TH) >> MASK2SHIFT(HL7132_BITS_IIN_UCP_TH);
	if (iin_ucp_th != HL7132_IIN_UCP_TH_DFT) {
		dev_warn(hl7132->dev,
			 "%s: Unexpected IIN_UCP_TH value (0x%02x, expected 0x%02x)\n",
			 __func__, iin_ucp_th, HL7132_IIN_UCP_TH_DFT);

		return -EINVAL;
	}

	track_ov = (track_ov_uv & HL7132_BITS_TRACK_OV) >> MASK2SHIFT(HL7132_BITS_TRACK_OV);
	if (track_ov != HL7132_TRACK_OV_DFT) {
		dev_warn(hl7132->dev,
			 "%s: Unexpected TRACK_OV value (0x%02x, expected 0x%02x)\n",
			 __func__, track_ov, HL7132_TRACK_OV_DFT);
		return -EINVAL;
	}

	track_uv = (track_ov_uv & HL7132_BITS_TRACK_UV) >> MASK2SHIFT(HL7132_BITS_TRACK_UV);
	if (track_uv != HL7132_TRACK_UV_DFT) {
		dev_warn(hl7132->dev,
			 "%s: Unexpected TRACK_UV value (0x%02x, expected 0x%02x)\n",
			 __func__, track_uv, HL7132_TRACK_UV_DFT);
		return -EINVAL;
	}

	/* HW integration guide section 4.2.5 */
	/* Unmask TS_TEMP interrupt */
	ret = regmap_update_bits(hl7132->regmap, HL7132_REG_INT_MSK,
				 HL7132_BIT_TS_TEMP_M, 0);
	if (ret < 0)
		return ret;

	/* Clear interrupt flags (read to clear) */
	ret = regmap_read(hl7132->regmap, HL7132_REG_INT, &reg_value);
	if (ret < 0)
		return ret;

	/* HW integration guide section 4.2.6 */
	/* Disable unused ADC channels */
	ret = regmap_write(hl7132->regmap, HL7132_REG_ADC_CTRL_1,
			   HL7132_ADC_CTRL_1_INIT_DFT);
	if (ret < 0)
		return ret;

	/* Enable ADC */
	ret = regmap_update_bits(hl7132->regmap, HL7132_REG_ADC_CTRL_0,
				 HL7132_BIT_ADC_EN, HL7132_BIT_ADC_EN);

	if (ret < 0)
		return ret;

	return 0;
}

int hl7132_read_adc(struct hl7132_charger *hl7132, u8 adc_ch)
{
	u8 reg_data[2];
	u16 raw_adc = 0;
	int conv_adc = -1;
	int ret;

	switch (adc_ch) {
	case ADCCH_VIN:
		ret = regmap_bulk_read(hl7132->regmap, HL7132_REG_ADC_VIN_0, reg_data, 2);
		if (ret < 0)
			goto error;
		raw_adc = ((reg_data[0] << 2) | (reg_data[1] & HL7132_BITS_ADC_VIN_LSB));
		conv_adc = raw_adc * HL7132_VIN_STEP;
		break;

	case ADCCH_IIN:
		ret = regmap_bulk_read(hl7132->regmap, HL7132_REG_ADC_IIN_0, reg_data, 2);
		if (ret < 0)
			goto error;
		raw_adc = ((reg_data[0] << 2) | (reg_data[1] & HL7132_BITS_ADC_IIN_LSB));
		conv_adc = raw_adc * HL7132_IIN_STEP;
		break;

	case ADCCH_VBAT:
		ret = regmap_bulk_read(hl7132->regmap, HL7132_REG_ADC_VBAT_0, reg_data, 2);
		if (ret < 0)
			goto error;
		raw_adc = ((reg_data[0] << 2) | (reg_data[1] & HL7132_BITS_ADC_VBAT_LSB));
		conv_adc = raw_adc * HL7132_VBAT_STEP;
		break;

	/* case ADCCH_IBAT: not needed */

	case ADCCH_VTS:
		ret = regmap_bulk_read(hl7132->regmap, HL7132_REG_ADC_VTS_0, reg_data, 2);
		if (ret < 0)
			goto error;

		raw_adc = ((reg_data[0] << 2) | (reg_data[1] & HL7132_BITS_ADC_VTS_LSB));
		conv_adc = raw_adc * HL7132_VTS_STEP;
		break;

	case ADCCH_VOUT:
		ret = regmap_bulk_read(hl7132->regmap, HL7132_REG_ADC_VOUT_0, reg_data, 2);
		if (ret < 0)
			goto error;

		raw_adc = ((reg_data[0] << 2) | (reg_data[1] & HL7132_BITS_ADC_VOUT_LSB));
		conv_adc = raw_adc * HL7132_VOUT_STEP;
		break;

	case ADCCH_TDIE:
		ret = regmap_bulk_read(hl7132->regmap, HL7132_REG_ADC_TDIE_0, reg_data, 2);
		if (ret < 0)
			goto error;

		raw_adc = ((reg_data[0] << 2) | (reg_data[1] & HL7132_BITS_ADC_TDIE_LSB));
		conv_adc = raw_adc * HL7132_TDIE_STEP / HL7132_TDIE_DENOM;
		break;

	default:
		conv_adc = -EINVAL;
		break;
	}

error:
	/* if disabled a channel, re-enable it in -> HL7132_REG_ADC_CTRL_1 */

	dev_dbg(hl7132->dev, "%s: adc_ch=%u, raw_adc=%x convert_val=%d\n",
		__func__, adc_ch, raw_adc, conv_adc);

	return conv_adc;
}

static int hl7132_set_vbat_reg(struct hl7132_charger *hl7132,
			      unsigned int vbat_reg)
{
	const int val = HL7132_VBAT_REG(vbat_reg);
	int ret;

	ret = regmap_write(hl7132->regmap, HL7132_REG_VBAT_REG, val);

	dev_info(hl7132->dev, "%s: vbat_reg=%u (%d)\n", __func__, vbat_reg, ret);

	return ret;
}

static int hl7132_set_input_current(struct hl7132_charger *hl7132,
				    unsigned int iin)
{
	int ret, val;
	unsigned int iin_cfg;

	/* round-up and increase one step */
	iin = iin + PD_MSG_TA_CUR_STEP;
	val = HL7132_IIN_CFG(iin);

	/* Set IIN_CFG to one step higher */
	val = val + 1;

	/* If value goes above max, HW clamps to 3.5A */
	iin_cfg = HL7132_IIN_CFG_MIN + val * HL7132_IIN_CFG_STEP;
	if (iin_cfg > HL7132_IIN_CFG_MAX)
		iin_cfg = HL7132_IIN_CFG_MAX;

	ret = regmap_update_bits(hl7132->regmap, HL7132_REG_IIN_REG,
				 HL7132_BITS_IIN_REG_TH, val);

	dev_info(hl7132->dev, "%s: iin=%d real iin_cfg=%d (%d)\n", __func__,
		 iin, iin_cfg, ret);

	return ret;
}

static int hl7132_get_charging_enabled(struct hl7132_charger *hl7132)
{
	int sts = 0;
	int ret = 0;
	int chg_state;

	ret = regmap_read(hl7132->regmap, HL7132_REG_INT_STS_A, &sts);
	if (ret < 0)
		return ret;

	chg_state = sts >> 6;

	if (chg_state == STATE_CHG_STS_ACTIVE)
		return 1;

	return 0;
}

static int hl7132_set_charging(struct hl7132_charger *hl7132, bool enable)
{
	int ret = 0;
	int value = 0;
	unsigned int r_val = 0;

	if (enable)
		value = HL7132_BIT_CHG_EN;

	ret = regmap_update_bits(hl7132->regmap, HL7132_REG_CTRL_0,
				 HL7132_BIT_CHG_EN, value);
	if (ret < 0)
		goto Err;

	ret = regmap_read(hl7132->regmap, HL7132_REG_CTRL_0, &r_val);
Err:
	dev_dbg(hl7132->dev, "%s: End, ret=%d, r_val=[%x]\n", __func__, ret, r_val);
	return ret;
}

static int hl7132_check_state(u8 val[8], struct hl7132_charger *hl7132, int loglevel)
{
	int ret, vin, vout, vbat, iin, tdie, ts;

	/* Dump registers from INT to STATUS_C */
	ret = regmap_bulk_read(hl7132->regmap, HL7132_REG_INT,
			       &val[HL7132_REG_INT], 7);
	if (ret < 0)
		return ret;

	logbuffer_prlog(hl7132, loglevel,
			"%s: INT: %#02x, INT_MSK: %#02x, INT_STS_A: %#02x, INT_STS_B: %#02x, STATUS_A: %#02x, STATUS_B: %#02x, STATUS_C: %#02x\n",
			__func__, val[HL7132_REG_INT], val[HL7132_REG_INT_MSK],
			val[HL7132_REG_INT_STS_A], val[HL7132_REG_INT_STS_B],
			val[HL7132_REG_STATUS_A], val[HL7132_REG_STATUS_B],
			val[HL7132_REG_STATUS_C]);

	vin = hl7132_read_adc(hl7132, ADCCH_VIN);
	vout = hl7132_read_adc(hl7132, ADCCH_VOUT);
	vbat = hl7132_read_adc(hl7132, ADCCH_VBAT);
	iin = hl7132_read_adc(hl7132, ADCCH_IIN);
	tdie = hl7132_read_adc(hl7132, ADCCH_TDIE);
	ts = hl7132_read_adc(hl7132, ADCCH_VTS);

	logbuffer_prlog(hl7132, loglevel,
			"%s: vin: %d, vout: %d, vbat: %d, iin: %d, tdie: %d, ts: %d\n",
			__func__, vin, vout, vbat, iin, tdie, ts);


	return 0;
}


/* harness-side factory: expose the stock-side state without exporting
 * the (differently-shaped) stock struct into the shared header. */
/* file-scope (no static: this file is built with -Dstatic=) */
struct hl7132_pdata stock_pd_inst;
struct hl7132_charger stock_chg_inst;

struct hl7132_charger *stock_make(struct device *dev, struct regmap *map,
				  int init_sleep_ms)
{
	struct hl7132_pdata *pd = &stock_pd_inst;
	struct hl7132_charger *c = &stock_chg_inst;

	pd->init_sleep = init_sleep_ms;
	c->dev = dev;
	c->regmap = map;
	c->pdata = pd;
	return c;
}
