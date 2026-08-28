#include "../../myinclude/general_include.h"
#include "../../myinclude/health.h"
#include "../../myinclude/patient.h"
#include "../../myinclude/network.h"

/*中文字体：所有界面文字都必须用它（默认 Montserrat 没有汉字字形）*/
LV_FONT_DECLARE(ui_chinese_font);

/*==================== 页面内控件与状态 ====================*/
static lv_obj_t *g_chart = NULL;            /*趋势图*/
static lv_chart_series_t *g_series = NULL;  /*当前指标对应的曲线*/
static lv_obj_t *g_val_labels[4] = {0};     /*右侧四个实时数值标签*/
static int g_metric = HEALTH_METRIC_HR;     /*当前显示的指标*/
static int g_tick = 0;                      /*刷新计数：每 30 秒入库+上传一次*/

/*当前选中患者的 id：入库和上传都要挂到患者身上*/
static int g_patient_id = 0;

/*图表纵轴范围：不同指标数量级差别大，切换指标时同步改*/
static const struct {
    const char *name;   /*按钮文字*/
    int min, max;       /*纵轴范围（体温按 *10 存）*/
} metric_cfg[HEALTH_METRIC_NUM] = {
    {"心率", 40, 140},
    {"血氧", 85, 100},
    {"体温", 350, 385},     /*36.5℃ 存 365*/
    {"血压", 80, 160},      /*画收缩压*/
};

/*==================== 定时刷新 ====================*/

/*1 秒定时器回调（主线程 lv_timer，LVGL 对象只能在主线程动）*/
static void refresh_timer_cb(lv_timer_t *timer)
{
    (void)timer;
    HealthData h;
    health_get(&h);
    g_tick++;

    /*---- 右侧实时数值 ----*/
    char buf[32];
    snprintf(buf, sizeof(buf), "%d BPM", h.heart_rate);
    lv_label_set_text(g_val_labels[0], buf);
    snprintf(buf, sizeof(buf), "%d %%", h.spo2);
    lv_label_set_text(g_val_labels[1], buf);
    snprintf(buf, sizeof(buf), "%.1f ℃", h.temperature);
    lv_label_set_text(g_val_labels[2], buf);
    snprintf(buf, sizeof(buf), "%d / %d", h.systolic, h.diastolic);
    lv_label_set_text(g_val_labels[3], buf);

    /*---- 图表：把健康线程维护的历史点拷进曲线数组 ----*/
    int hist[HEALTH_HISTORY_LEN];
    int cnt = health_history_get(g_metric, hist);
    lv_coord_t *ys = lv_chart_get_y_array(g_chart, g_series);
    /*历史不足 60 点时，前面用 LV_CHART_POINT_NONE 占位（曲线从右侧长出来）*/
    int pad = HEALTH_HISTORY_LEN - cnt;
    for(int i = 0; i < pad; i++) {
        ys[i] = LV_CHART_POINT_NONE;
    }
    for(int i = 0; i < cnt; i++) {
        ys[pad + i] = hist[i];
    }
    lv_chart_refresh(g_chart);

    /*---- 每 30 秒：本地入库 + TCP 上传（文档第十八节的节流建议）----*/
    if(g_tick % 30 == 0 && g_patient_id > 0) {
        /*时间戳由主线程生成，健康线程不碰 SQLite（避免多线程同用一个连接的麻烦）*/
        time_t now = time(NULL);
        struct tm *t = localtime(&now);
        char ts[32];
        strftime(ts, sizeof(ts), "%Y-%m-%d %H:%M:%S", t);
        database_health_insert(g_patient_id, &h, ts);

        /*顺手上传当前健康数据（网络断开时返回 -1，UI 继续跑，文档第三十五节）*/
        network_send_health(g_patient_id, &h);
    }
}

/*==================== 指标切换按钮 ====================*/

static void metric_btn_event_cb(lv_event_t *e)
{
    if(lv_event_get_code(e) != LV_EVENT_CLICKED) return;
    /*创建按钮时把指标编号用 user_data 带进来*/
    g_metric = (int)(intptr_t)lv_event_get_user_data(e);

    /*切换纵轴范围并重画*/
    lv_chart_set_range(g_chart, LV_CHART_AXIS_PRIMARY_Y,
                       metric_cfg[g_metric].min, metric_cfg[g_metric].max);
    refresh_timer_cb(NULL);     /*立即按新指标刷一遍，不用等 1 秒*/
}

/**
 * @brief 创建健康监测页面并切换过去
 *
 * 数据流（文档四十九节）：health_thread 后台模拟数据 -> HealthData + Mutex
 * -> 主线程 lv_timer 每秒读取 -> 数值标签 + Chart 曲线；每 30 秒落库 + TCP 上传。
 */
void ui_health_all(void)
{
    /*页面框架（标题 + 返回按钮）*/
    lv_obj_t *scr = ui_page_create("健康监测");

    /*当前患者：健康数据归属的对象（没有患者就只显示，不入库）*/
    Patient cur;
    if(patient_current_get(&cur) == 0) {
        g_patient_id = cur.id;
        lv_obj_t *lab = lv_label_create(scr);
        lv_label_set_text(lab, cur.name);
        lv_obj_set_style_text_font(lab, &ui_chinese_font, 0);
        lv_obj_set_style_text_color(lab, lv_color_hex(0xaaaaaa), 0);
        lv_obj_align(lab, LV_ALIGN_TOP_MID, 0, 40);
    }
    else {
        g_patient_id = 0;
    }

    /*左侧：4 个指标切换按钮*/
    for(int i = 0; i < HEALTH_METRIC_NUM; i++) {
        lv_obj_t *btn = lv_btn_create(scr);
        lv_obj_set_size(btn, 110, 50);
        lv_obj_align(btn, LV_ALIGN_TOP_LEFT, 15, 80 + i * 70);
        lv_obj_add_event_cb(btn, metric_btn_event_cb, LV_EVENT_CLICKED, (void *)(intptr_t)i);
        lv_obj_t *lab = lv_label_create(btn);
        lv_label_set_text(lab, metric_cfg[i].name);
        lv_obj_set_style_text_font(lab, &ui_chinese_font, 0);
        lv_obj_center(lab);
    }

    /*中间：趋势图（折线图，60 个点）*/
    g_chart = lv_chart_create(scr);
    lv_obj_set_size(g_chart, 380, 320);
    lv_obj_align(g_chart, LV_ALIGN_CENTER, 30, 10);
    lv_chart_set_type(g_chart, LV_CHART_TYPE_LINE);
    lv_chart_set_point_count(g_chart, HEALTH_HISTORY_LEN);
    lv_chart_set_update_mode(g_chart, LV_CHART_UPDATE_MODE_SHIFT);
    lv_chart_set_div_line_count(g_chart, 5, 6);
    lv_chart_set_range(g_chart, LV_CHART_AXIS_PRIMARY_Y,
                       metric_cfg[g_metric].min, metric_cfg[g_metric].max);
    /*曲线只有一条，颜色跟指标含义无关，切换指标只是换数据和量程*/
    g_series = lv_chart_add_series(g_chart, lv_palette_main(LV_PALETTE_RED),
                                   LV_CHART_AXIS_PRIMARY_Y);

    /*右侧：四个实时数值标签（和指标一一对应，1 秒刷新一次）*/
    const char *names[] = {"心率", "血氧", "体温", "血压"};
    for(int i = 0; i < 4; i++) {
        lv_obj_t *name_lab = lv_label_create(scr);
        lv_label_set_text(name_lab, names[i]);
        lv_obj_set_style_text_font(name_lab, &ui_chinese_font, 0);
        lv_obj_set_style_text_color(name_lab, lv_color_hex(0xaaaaaa), 0);
        lv_obj_align(name_lab, LV_ALIGN_TOP_RIGHT, -150, 90 + i * 60);

        g_val_labels[i] = lv_label_create(scr);
        lv_label_set_text(g_val_labels[i], "--");
        lv_obj_set_style_text_font(g_val_labels[i], &ui_chinese_font, 0);
        lv_obj_set_style_text_color(g_val_labels[i], lv_color_hex(0xffffff), 0);
        lv_obj_align(g_val_labels[i], LV_ALIGN_TOP_RIGHT, -20, 90 + i * 60);
    }

    /*1 秒刷新定时器（user_data 用不上，控件都是本文件的 static 变量）*/
    lv_timer_create(refresh_timer_cb, 1000, NULL);

    /*进页面立刻刷一次，不用先等 1 秒*/
    refresh_timer_cb(NULL);

    lv_scr_load(scr);
}
