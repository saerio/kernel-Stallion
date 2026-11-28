#include "kapi.h"
#define FTS_ERROR(...) fprintf(stderr,"[stock-err] " __VA_ARGS__)
#define FTS_INFO(...) fprintf(stderr,"[stock-info] " __VA_ARGS__)
#define FTS_WARN(...) fprintf(stderr,"[stock-warn] " __VA_ARGS__)
#define FTS_DEBUG(...) ((void)0)
#define IS_ENABLED(x) 0
#define FTS_MT_PROTOCOL_B_EN 1
#define FTS_REPORT_PRESSURE_EN 0
#define FTS_PEN_EN 0
#define GOOGLE_REPORT_TIMESTAMP_MODE 1 /* fc_config.h */
struct ts_event { int x, y, flag, id, p, major, minor; s8 orientation; };
struct fts_pdata { int max_touch_number; int mm2px; int have_key; int key_number;
                   int key_x_coords[4]; int key_y_coords[4]; int keys[4]; };
struct fts_ts_data {
    u8 *point_buf; int point_num; int touch_point;
    struct ts_event events[16];
    struct fts_pdata *pdata;
    struct { int is_incell; } ic_info;
    u32 timestamp; long coords_timestamp;
    int log_level; u32 touchs; int key_state;
    struct input_dev *input_dev;
};
void fts_release_all_finger(void);
int fts_tp_state_recovery(struct fts_ts_data*);
int stock_parse(struct fts_ts_data*);
void stock_report(struct fts_ts_data*);
int stock_build_frame(u8 cmd0, u32 datalen, u8 *txbuf, u32 *dp_out, u32 *aligned_out);
u16 stock_crc(const u8 *d, u32 len);
int stock_rdata_check(u8 *rdata, u32 rlen);
