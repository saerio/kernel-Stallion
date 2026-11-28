// Stock-side model: VERBATIM extractions from Google's downstream ft3683u
// driver (focaltech_core.c/.h, focaltech_spi.c), assembled with mechanical
// glue only. No re-derived logic.
#include "model.h"

#define FTS_MAX_POINTS_SUPPORT              10 /* constant value, can't be changed */
#define FTS_MAX_KEYS                        4
#define FTS_KEY_DIM                         10
#define FTS_ONE_TCH_LEN                     6
#define FTS_TOUCH_DATA_LEN  (FTS_MAX_POINTS_SUPPORT * FTS_ONE_TCH_LEN + 3)

#define FTS_MAX_ID                          0x0A
#define FTS_TOUCH_X_H_POS                   3
#define FTS_TOUCH_X_L_POS                   4
#define FTS_TOUCH_Y_H_POS                   5
#define FTS_TOUCH_Y_L_POS                   6
#define FTS_TOUCH_PRE_POS                   7
#define FTS_TOUCH_AREA_POS                  8
#define FTS_TOUCH_POINT_NUM                 1
#define FTS_TOUCH_EVENT_POS                 3
#define FTS_TOUCH_ID_POS                    5
#define FTS_COORDS_ARR_SIZE                 4
#define FTS_X_MIN_DISPLAY_DEFAULT           0
#define FTS_Y_MIN_DISPLAY_DEFAULT           0
#define FTS_X_MAX_DISPLAY_DEFAULT           720
#define FTS_Y_MAX_DISPLAY_DEFAULT           1280

#define FTS_TOUCH_DOWN                      0
#define FTS_TOUCH_UP                        1
#define FTS_TOUCH_CONTACT                   2
#define EVENT_DOWN(flag)                    ((FTS_TOUCH_DOWN == flag) || (FTS_TOUCH_CONTACT == flag))
#define EVENT_UP(flag)                      (FTS_TOUCH_UP == flag)
#define EVENT_NO_DOWN(data)                 (!data->point_num)

#define FTS_MAX_COMPATIBLE_TYPE             4
#define FTS_MAX_COMMMAND_LENGTH             16


#define FTS_TOUCH_OFF_E_XH                  0
#define FTS_TOUCH_OFF_XL                    1
#define FTS_TOUCH_OFF_ID_YH                 2
#define FTS_TOUCH_OFF_YL                    3
#define FTS_TOUCH_OFF_PRE                   4
#define FTS_TOUCH_OFF_MAJOR                 5
#define FTS_TOUCH_OFF_MINOR                 6
#define FTS_TOUCH_OFF_ORIENTATION           7

#define FTS_TOUCH_E_NUM                     1
#define FTS_ONE_TCH_LEN_V2                  8
#define FTS_TOUCH_DATA_LEN_V2  (FTS_MAX_POINTS_SUPPORT * FTS_ONE_TCH_LEN_V2 + 4)
#define FTS_HI_RES_X_MAX                    16
#define FTS_TOUCH_HIRES_X                   10

#define FTS_TOUCH_HIRES_EN                  1

#if FTS_TOUCH_HIRES_EN
#define FTS_TOUCH_HIRES(x) ((x) * FTS_TOUCH_HIRES_X / FTS_HI_RES_X_MAX)
#else
#define FTS_TOUCH_HIRES(x) ((x) / FTS_HI_RES_X_MAX)
#endif // FTS_TOUCH_HIRES_EN


enum _FTS_TOUCH_ETYPE {
    TOUCH_DEFAULT = 0x00,
    TOUCH_PROTOCOL_v2 = 0x02,
    TOUCH_EXTRA_MSG = 0x08,
    TOUCH_PEN = 0x0B,
    TOUCH_GESTURE = 0x80,
    TOUCH_FW_INIT = 0x81,
    TOUCH_DEFAULT_HI_RES = 0x82,
    TOUCH_IGNORE = 0xFE,
    TOUCH_ERROR = 0xFF,
};

#define SPI_BUF_LENGTH              1536 /* ALIGN(1451, 256) */

#define DATA_CRC_EN                 0x20
#define WRITE_CMD                   0x00
#define READ_CMD                    (0x80 | DATA_CRC_EN)

#define SPI_DUMMY_BYTE              3
#define SPI_HEADER_LENGTH           6   /*CRC*/

static void crckermit(u8 *data, u32 len, u16 *crc_out)
{
    u32 i = 0;
    u32 j = 0;
    u16 crc = 0xFFFF;

    for ( i = 0; i < len; i++) {
        crc ^= data[i];
        for (j = 0; j < 8; j++) {
            if (crc & 0x01)
                crc = (crc >> 1) ^ 0x8408;
            else
                crc = (crc >> 1);
        }
    }

    *crc_out = crc;
}

static int rdata_check(u8 *rdata, u32 rlen)
{
    u16 crc_calc = 0;
    u16 crc_read = 0;

    crckermit(rdata, rlen - 2, &crc_calc);
    crc_read = (u16)(rdata[rlen - 1] << 8) + rdata[rlen - 2];
    if (crc_calc != crc_read) {
        FTS_ERROR("crc_calc = 0x%X, crc_read=0x%X",crc_calc, crc_read);
        fts_spi_buf_show(rdata, rlen);
        return -EIO;
    }

    return 0;
}

static int fts_input_report_key(struct fts_ts_data *data, int index)
{
    int i = 0;
    int x = data->events[index].x;
    int y = data->events[index].y;
    int *x_dim = &data->pdata->key_x_coords[0];
    int *y_dim = &data->pdata->key_y_coords[0];

    if (!data->pdata->have_key) {
        return -EINVAL;
    }
    for (i = 0; i < data->pdata->key_number; i++) {
        if ((x >= x_dim[i] - FTS_KEY_DIM) && (x <= x_dim[i] + FTS_KEY_DIM) &&
            (y >= y_dim[i] - FTS_KEY_DIM) && (y <= y_dim[i] + FTS_KEY_DIM)) {
            if (EVENT_DOWN(data->events[index].flag)
                && !(data->key_state & (1 << i))) {
                input_report_key(data->input_dev, data->pdata->keys[i], 1);
                data->key_state |= (1 << i);
                FTS_DEBUG("Key%d(%d,%d) DOWN!", i, x, y);
            } else if (EVENT_UP(data->events[index].flag)
                       && (data->key_state & (1 << i))) {
                input_report_key(data->input_dev, data->pdata->keys[i], 0);
                data->key_state &= ~(1 << i);
                FTS_DEBUG("Key%d(%d,%d) Up!", i, x, y);
            }
            return 0;
        }
    }
    return -EINVAL;
}

static int fts_input_report_b(struct fts_ts_data *data)
{
    int i = 0;
    int touchs = 0;
    bool va_reported = false;
    u32 max_touch_num = data->pdata->max_touch_number;
    struct ts_event *events = data->events;

    for (i = 0; i < data->touch_point; i++) {
        if (fts_input_report_key(data, i) == 0) {
            continue;
        }

        va_reported = true;

        if (EVENT_DOWN(events[i].flag)) {
            input_mt_slot(data->input_dev, events[i].id);
            input_mt_report_slot_state(data->input_dev, MT_TOOL_FINGER, true);

#if FTS_REPORT_PRESSURE_EN
            if (events[i].p <= 0) {
                events[i].p = 0x00;
            }
			events[i].p = 0x3F
            input_report_abs(data->input_dev, ABS_MT_PRESSURE, events[i].p);
#endif
            input_report_abs(data->input_dev, ABS_MT_TOUCH_MAJOR, events[i].major);
            input_report_abs(data->input_dev, ABS_MT_TOUCH_MINOR, events[i].minor);
            input_report_abs(data->input_dev, ABS_MT_POSITION_X, events[i].x);
            input_report_abs(data->input_dev, ABS_MT_POSITION_Y, events[i].y);

            touchs |= BIT(events[i].id);
            data->touchs |= BIT(events[i].id);
            if ((data->log_level >= 2) ||
                ((1 == data->log_level) && (FTS_TOUCH_DOWN == events[i].flag))) {
                FTS_DEBUG("[B]P%d(%d, %d)[ma:%d,mi:%d,p:%d,o:%d] DOWN!",
                          events[i].id,
                          events[i].x,
                          events[i].y,
                          events[i].major,
                          events[i].minor,
                          events[i].p,
                          events[i].orientation);
            }
        } else {  //EVENT_UP
            input_mt_slot(data->input_dev, events[i].id);
            input_mt_report_slot_state(data->input_dev, MT_TOOL_FINGER, false);
            data->touchs &= ~BIT(events[i].id);
            if (data->log_level >= 1) {
                FTS_DEBUG("[B1]P%d UP!", events[i].id);
            }
        }
    }

    if (unlikely(data->touchs ^ touchs)) {
        for (i = 0; i < max_touch_num; i++)  {
            if (BIT(i) & (data->touchs ^ touchs)) {
                if (data->log_level >= 1) {
                    FTS_DEBUG("[B2]P%d UP!", i);
                }
                va_reported = true;
                input_mt_slot(data->input_dev, i);
                input_mt_report_slot_state(data->input_dev, MT_TOOL_FINGER, false);
            }
        }
    }
    data->touchs = touchs;

    if (va_reported) {
        /* touchs==0, there's no point but key */
        if (EVENT_NO_DOWN(data) || (!touchs)) {
            if (data->log_level >= 1) {
                FTS_DEBUG("[B]Points All Up!");
            }
            input_report_key(data->input_dev, BTN_TOUCH, 0);
        } else {
            input_report_key(data->input_dev, BTN_TOUCH, 1);
        }
    }
    input_set_timestamp(data->input_dev, data->coords_timestamp);
    input_sync(data->input_dev);
    return 0;
}

/* tx frame construction, verbatim body of fts_spi_read's build phase */
int stock_build_frame(u8 cmd0, u32 datalen, u8 *txbuf, u32 *dp_out, u32 *aligned_out)
{
    u8 cmd[1] = { cmd0 };
    u32 txlen = 0;
    u32 aligned_txlen = 0;
    u32 aligned_datalen = 0;
    u8 ctrl = READ_CMD;
    u32 dp = 0;

    txbuf[txlen++] = cmd[0];
    txbuf[txlen++] = ctrl;
    txbuf[txlen++] = (datalen >> 8) & 0xFF;
    txbuf[txlen++] = datalen & 0xFF;
    dp = txlen + SPI_DUMMY_BYTE;
    txlen = dp + datalen;
    if (ctrl & DATA_CRC_EN) {
        txlen = txlen + 2;
    }
    aligned_txlen = txlen;
    aligned_datalen = datalen;
    /* 4 bytes alignment for DMA mode */
    if (aligned_txlen > 64) {
        aligned_txlen = ALIGN(aligned_txlen, 4);
        /* Calculate new datalen for CRC checking code. */
        aligned_datalen += aligned_txlen - txlen;
        txbuf[2] = (aligned_datalen >> 8) & 0xFF;
        txbuf[3] = aligned_datalen & 0xFF;
    }

    *dp_out = dp;
    *aligned_out = aligned_txlen;
    return 0;
}

static int fts_read_parse_touchdata(struct fts_ts_data *data)
{
    int ret = 0;
    int i = 0;
    u8 pointid = 0;
    int base = 0;
    struct ts_event *events = data->events;
    int max_touch_num = data->pdata->max_touch_number;
    u8 *buf = data->point_buf;
	int touch_etype = 0;
	u8 event_num = 0;


#if FTS_PEN_EN
    if ((buf[2] & 0xF0) == 0xB0) {
        fts_input_pen_report(data);
        return 2;
    }
#endif

	data->point_num = buf[FTS_TOUCH_POINT_NUM] & 0x0F;
    data->touch_point = 0;

    if (data->ic_info.is_incell) {
        if ((data->point_num == 0x0F) && (buf[1] == 0xFF) && (buf[2] == 0xFF)
            && (buf[3] == 0xFF) && (buf[4] == 0xFF) && (buf[5] == 0xFF)) {
            FTS_DEBUG("touch buff is 0xff, need recovery state");
            fts_release_all_finger();
            fts_tp_state_recovery(data);
            data->point_num = 0;
            return -EIO;
        }
    }

    if (data->point_num > max_touch_num) {
        //FTS_DEBUG("invalid point_num(%d)", data->point_num);
        data->point_num = 0;
        return -EIO;
    }

	touch_etype = ((buf[FTS_TOUCH_E_NUM] >> 4) & 0x0F);
	switch (touch_etype) {
	case TOUCH_PROTOCOL_v2:
		event_num = buf[FTS_TOUCH_E_NUM] & 0x0F;
		if (!event_num || (event_num > max_touch_num)) {
			//FTS_ERROR("invalid touch event num(%d)", event_num);
			return -EIO;
		}

		data->touch_point = event_num;

		for (i = 0; i < event_num; i++) {
			base = FTS_ONE_TCH_LEN_V2 * i + 4;
			pointid = (buf[FTS_TOUCH_OFF_ID_YH + base]) >> 4;
			if (pointid >= max_touch_num) {
				FTS_ERROR("touch point ID(%d) beyond max_touch_number(%d)",
						  pointid, max_touch_num);
				return -EINVAL;
			}

			events[i].id = pointid;
			events[i].flag = buf[FTS_TOUCH_OFF_E_XH + base] >> 6;

			events[i].x = ((buf[FTS_TOUCH_OFF_E_XH + base] & 0x0F) << 12) \
						  + ((buf[FTS_TOUCH_OFF_XL + base] & 0xFF) << 4) \
						  + ((buf[FTS_TOUCH_OFF_PRE + base] >> 4) & 0x0F);

			events[i].y = ((buf[FTS_TOUCH_OFF_ID_YH + base] & 0x0F) << 12) \
						  + ((buf[FTS_TOUCH_OFF_YL + base] & 0xFF) << 4) \
						  + (buf[FTS_TOUCH_OFF_PRE + base] & 0x0F);

			events[i].x = FTS_TOUCH_HIRES(events[i].x);
			events[i].y = FTS_TOUCH_HIRES(events[i].y);

			events[i].major = ((buf[FTS_TOUCH_OFF_MAJOR + base] >> 1) & 0x7F)
                            * data->pdata->mm2px;
			events[i].minor = ((buf[FTS_TOUCH_OFF_MINOR + base] >> 1) & 0x7F)
                            * data->pdata->mm2px;
			events[i].p = ((buf[FTS_TOUCH_OFF_MAJOR + base] & 0x01) << 1)
                            + (buf[FTS_TOUCH_OFF_MINOR + base] & 0x01);

			events[i].orientation = (s8)buf[FTS_TOUCH_OFF_ORIENTATION + base];

			if (events[i].major <= 0) events[i].major = 0x09;
			if (events[i].minor <= 0) events[i].minor = 0x09;

		}
		break;
		
		case TOUCH_DEFAULT:	
		for (i = 0; i < max_touch_num; i++) {
				base = FTS_ONE_TCH_LEN * i;
				pointid = (buf[FTS_TOUCH_ID_POS + base]) >> 4;
				if (pointid >= FTS_MAX_ID)
					break;
				else if (pointid >= max_touch_num) {
					FTS_ERROR("ID(%d) beyond max_touch_number", pointid);
					return -EINVAL;
				}
		
				data->touch_point++;
				events[i].x = ((buf[FTS_TOUCH_X_H_POS + base] & 0x0F) << 8) +
							  (buf[FTS_TOUCH_X_L_POS + base] & 0xFF);
				events[i].y = ((buf[FTS_TOUCH_Y_H_POS + base] & 0x0F) << 8) +
							  (buf[FTS_TOUCH_Y_L_POS + base] & 0xFF);
				events[i].flag = buf[FTS_TOUCH_EVENT_POS + base] >> 6;
				events[i].id = buf[FTS_TOUCH_ID_POS + base] >> 4;
				events[i].p = (((buf[FTS_TOUCH_AREA_POS + base] << 1) & 0x02) +
							   (buf[FTS_TOUCH_PRE_POS + base] & 0x01)) *
							   FTS_PRESSURE_SCALE;
				events[i].p = 0x3F;
				events[i].minor =
					((buf[FTS_TOUCH_PRE_POS + base] >> 1) & 0x7F) * data->pdata->mm2px;
				events[i].major =
					((buf[FTS_TOUCH_AREA_POS + base] >> 1) & 0x7F) * data->pdata->mm2px;
		
				if (EVENT_DOWN(events[i].flag) && (data->point_num == 0)) {
					FTS_INFO("abnormal touch data from fw");
					return -EIO;
				}
			}
			break;
	}

#if GOOGLE_REPORT_TIMESTAMP_MODE
    u32 current_timestamp = (u32)((buf[84] << 24) + (buf[85] << 16) + (buf[86] << 8) + buf[87]);
    if (current_timestamp == data->timestamp) {
        FTS_WARN("Duplicate frame data detected, dropping frame. Timestamp: %u", current_timestamp);
        return -EALREADY;
    }

    data->timestamp = current_timestamp;
#endif // GOOGLE_REPORT_TIMESTAMP_MODE

    if (data->touch_point == 0) {
        FTS_INFO("no touch point information(%02x)", buf[1]);
        return -EIO;
    }

    return 0;
}

/* non-static wrappers so the harness can drive the extracted code */
int stock_parse(struct fts_ts_data *d) { return fts_read_parse_touchdata(d); }
void stock_report(struct fts_ts_data *d) { fts_input_report_b(d); }
u16 stock_crc(const u8 *d, u32 len) { u16 c; crckermit((u8*)d, len, &c); return c; }
int stock_rdata_check(u8 *rdata, u32 rlen) { return rdata_check(rdata, rlen); }
