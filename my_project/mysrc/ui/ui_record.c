#include "../../myinclude/general_include.h"
#include "../../myinclude/database.h"
#include "../../myinclude/patient.h"

/*中文字体：所有界面文字都必须用它（默认 Montserrat 没有汉字字形）*/
LV_FONT_DECLARE(ui_chinese_font);

/*遍历回调：一条健康记录写进表格一行（按时间倒序，最新在最上面）*/
static int record_fill_cb(const char *timestamp, int heart_rate, int spo2,
                          float temperature, int systolic, int diastolic,
                          void *user_data)
{
    lv_obj_t *table = (lv_obj_t *)user_data;
    uint16_t row = lv_table_get_row_cnt(table);
    lv_table_set_cell_value_fmt(table, row, 0, "%s", timestamp);
    lv_table_set_cell_value_fmt(table, row, 1, "%d", heart_rate);
    lv_table_set_cell_value_fmt(table, row, 2, "%d", spo2);
    lv_table_set_cell_value_fmt(table, row, 3, "%.1f", temperature);
    lv_table_set_cell_value_fmt(table, row, 4, "%d/%d", systolic, diastolic);
    return 0;
}

/**
 * @brief 创建健康档案页面并切换过去
 *
 * 显示当前患者最近 50 条历史健康记录（health_records 表，
 * 数据由健康监测页每 30 秒入库一次）。
 */
void ui_record_all(void)
{
    /*页面框架（标题 + 返回按钮）*/
    lv_obj_t *scr = ui_page_create("健康档案");

    /*历史记录表格：时间 / 心率 / 血氧 / 体温 / 血压*/
    lv_obj_t *table = lv_table_create(scr);
    lv_obj_set_size(table, 660, 350);
    /*往下挪避开加大后的返回按钮（按钮占到 y=75）*/
    lv_obj_align(table, LV_ALIGN_TOP_LEFT, 70, 85);
    lv_obj_set_style_text_font(table, &ui_chinese_font, 0);
    lv_table_set_col_width(table, 0, 200);
    lv_table_set_col_width(table, 1, 100);
    lv_table_set_col_width(table, 2, 90);
    lv_table_set_col_width(table, 3, 110);
    lv_table_set_col_width(table, 4, 160);
    lv_table_set_cell_value(table, 0, 0, "时间");
    lv_table_set_cell_value(table, 0, 1, "心率");
    lv_table_set_cell_value(table, 0, 2, "血氧");
    lv_table_set_cell_value(table, 0, 3, "体温");
    lv_table_set_cell_value(table, 0, 4, "血压");

    /*当前患者：没有患者时表格保持空表头*/
    Patient cur;
    if(patient_current_get(&cur) == 0) {
        lv_obj_t *lab = lv_label_create(scr);
        lv_label_set_text(lab, cur.name);
        lv_obj_set_style_text_font(lab, &ui_chinese_font, 0);
        lv_obj_set_style_text_color(lab, lv_color_hex(0xaaaaaa), 0);
        lv_obj_align(lab, LV_ALIGN_TOP_MID, 0, 40);
        /*查询最近 50 条（database 按 id 倒序=时间倒序返回）*/
        database_health_query_recent(cur.id, 50, record_fill_cb, table);
    }

    lv_scr_load(scr);
}
