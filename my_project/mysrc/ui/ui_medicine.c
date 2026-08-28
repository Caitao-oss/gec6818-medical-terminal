#include "../../myinclude/general_include.h"
#include "../../myinclude/medicine.h"
#include "../../myinclude/patient.h"

/*中文字体：所有界面文字都必须用它（默认 Montserrat 没有汉字字形）*/
LV_FONT_DECLARE(ui_chinese_font);

/*==================== 页面内控件与状态 ====================*/
static lv_obj_t *g_list = NULL;     /*药物表格*/
static lv_obj_t *g_form = NULL;     /*添加药物浮层*/
static lv_obj_t *g_ta_name = NULL;  /*药名*/
static lv_obj_t *g_ta_dosage = NULL;/*用量*/
static lv_obj_t *g_ta_time = NULL;  /*服药时间*/
static int g_sel_id = 0;            /*选中的药物 id（0 没选中）*/
static int g_patient_id = 0;        /*当前患者 id*/

/*==================== 列表刷新 ====================*/

/*遍历回调：一种药一行：药名 / 用量 / 时间 / 状态（第 0 列藏 id）*/
static int medicine_fill_cb(const Medicine *m, void *user_data)
{
    lv_obj_t *table = (lv_obj_t *)user_data;
    uint16_t row = lv_table_get_row_cnt(table);
    lv_table_set_cell_value_fmt(table, row, 0, "%d", m->id);
    lv_table_set_cell_value_fmt(table, row, 1, "%s", m->name);
    lv_table_set_cell_value_fmt(table, row, 2, "%s", m->dosage);
    lv_table_set_cell_value_fmt(table, row, 3, "%s", m->take_time);
    lv_table_set_cell_value_fmt(table, row, 4, "%s", m->status ? "已服用" : "未服用");
    return 0;
}

static void refresh_list(void)
{
    lv_table_set_row_cnt(g_list, 1);    /*裁回只剩表头再重新填充*/
    medicine_list(g_patient_id, medicine_fill_cb, g_list);
}

/*==================== 添加药物浮层 ====================*/

static void form_cancel_event_cb(lv_event_t *e)
{
    (void)e;
    lv_obj_add_flag(g_form, LV_OBJ_FLAG_HIDDEN);
}

static void form_ok_event_cb(lv_event_t *e)
{
    (void)e;
    medicine_add(g_patient_id,
                 lv_textarea_get_text(g_ta_name),
                 lv_textarea_get_text(g_ta_dosage),
                 lv_textarea_get_text(g_ta_time));
    lv_obj_add_flag(g_form, LV_OBJ_FLAG_HIDDEN);
    refresh_list();
}

static void create_form(lv_obj_t *scr)
{
    g_form = lv_obj_create(scr);
    lv_obj_set_size(g_form, 420, 260);
    lv_obj_align(g_form, LV_ALIGN_CENTER, 0, 0);
    lv_obj_set_style_bg_color(g_form, lv_color_hex(0x202030), 0);
    /*清掉 lv_obj 默认的 ~16px 内边距：否则子对象坐标全按"内容区"算，
     *输入行整体下移、底部按钮上移，第三个输入框会被确认/取消盖住*/
    lv_obj_set_style_pad_all(g_form, 0, 0);
    lv_obj_add_flag(g_form, LV_OBJ_FLAG_HIDDEN);

    lv_obj_t *title = lv_label_create(g_form);
    lv_label_set_text(title, "添加药物");
    lv_obj_set_style_text_font(title, &ui_chinese_font, 0);
    lv_obj_align(title, LV_ALIGN_TOP_MID, 0, 5);

    const char *labels[] = {"药名", "用量", "时间"};
    lv_obj_t **tas[] = {&g_ta_name, &g_ta_dosage, &g_ta_time};
    for(int i = 0; i < 3; i++) {
        lv_obj_t *lab = lv_label_create(g_form);
        lv_label_set_text(lab, labels[i]);
        lv_obj_set_style_text_font(lab, &ui_chinese_font, 0);
        lv_obj_align(lab, LV_ALIGN_TOP_LEFT, 20, 50 + i * 50);

        lv_obj_t *ta = lv_textarea_create(g_form);
        lv_obj_set_size(ta, 240, 34);
        lv_obj_align(ta, LV_ALIGN_TOP_LEFT, 80, 44 + i * 50);
        lv_textarea_set_one_line(ta, true);
        lv_obj_set_style_text_font(ta, &ui_chinese_font, 0);
        ui_page_textarea_setup(ta);
        *tas[i] = ta;
    }

    lv_obj_t *ok = lv_btn_create(g_form);
    lv_obj_set_size(ok, 90, 40);
    lv_obj_align(ok, LV_ALIGN_BOTTOM_LEFT, 60, -8);
    lv_obj_add_event_cb(ok, form_ok_event_cb, LV_EVENT_CLICKED, NULL);
    lv_obj_t *ok_lab = lv_label_create(ok);
    lv_label_set_text(ok_lab, "确认");
    lv_obj_set_style_text_font(ok_lab, &ui_chinese_font, 0);
    lv_obj_center(ok_lab);

    lv_obj_t *cancel = lv_btn_create(g_form);
    lv_obj_set_size(cancel, 90, 40);
    lv_obj_align(cancel, LV_ALIGN_BOTTOM_RIGHT, -60, -8);
    lv_obj_add_event_cb(cancel, form_cancel_event_cb, LV_EVENT_CLICKED, NULL);
    lv_obj_t *cancel_lab = lv_label_create(cancel);
    lv_label_set_text(cancel_lab, "取消");
    lv_obj_set_style_text_font(cancel_lab, &ui_chinese_font, 0);
    lv_obj_center(cancel_lab);
}

/*==================== 按钮事件 ====================*/

static void btn_add_event_cb(lv_event_t *e)
{
    (void)e;
    lv_textarea_set_text(g_ta_name, "");
    lv_textarea_set_text(g_ta_dosage, "");
    lv_textarea_set_text(g_ta_time, "");
    lv_obj_clear_flag(g_form, LV_OBJ_FLAG_HIDDEN);
    lv_obj_move_foreground(g_form);
}

static void btn_taken_event_cb(lv_event_t *e)
{
    (void)e;
    if(g_sel_id == 0) return;
    medicine_mark_taken(g_sel_id);
    refresh_list();
}

static void btn_del_event_cb(lv_event_t *e)
{
    (void)e;
    if(g_sel_id == 0) return;
    medicine_remove(g_sel_id);
    g_sel_id = 0;
    refresh_list();
}

/*表格点击：记住选中的药物 id（第 0 列）*/
static void table_event_cb(lv_event_t *e)
{
    if(lv_event_get_code(e) != LV_EVENT_VALUE_CHANGED) return;
    lv_obj_t *table = lv_event_get_target(e);
    uint16_t row, col;
    lv_table_get_selected_cell(table, &row, &col);
    if(row == 0 || row == (uint16_t)-1) {
        g_sel_id = 0;
        return;
    }
    g_sel_id = atoi(lv_table_get_cell_value(table, row, 0));
}

/**
 * @brief 创建用药提醒页面并切换过去
 *
 * "今日用药提醒"：当前患者的药物列表（按服药时间排序），
 * 支持 确认服用 / 添加药物 / 删除（文档第二十节）。
 */
void ui_medicine_all(void)
{
    /*页面框架（标题 + 返回按钮）*/
    lv_obj_t *scr = ui_page_create("用药提醒");

    /*当前患者*/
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

    /*药物表格：ID / 药名 / 用量 / 时间 / 状态*/
    g_list = lv_table_create(scr);
    lv_obj_set_size(g_list, 540, 330);
    /*往下挪避开加大后的返回按钮（按钮占到 y=75）*/
    lv_obj_align(g_list, LV_ALIGN_TOP_LEFT, 60, 95);
    lv_obj_set_style_text_font(g_list, &ui_chinese_font, 0);
    lv_table_set_col_width(g_list, 0, 50);
    lv_table_set_col_width(g_list, 1, 140);
    lv_table_set_col_width(g_list, 2, 130);
    lv_table_set_col_width(g_list, 3, 90);
    lv_table_set_col_width(g_list, 4, 110);
    lv_table_set_cell_value(g_list, 0, 0, "");
    lv_table_set_cell_value(g_list, 0, 1, "药名");
    lv_table_set_cell_value(g_list, 0, 2, "用量");
    lv_table_set_cell_value(g_list, 0, 3, "时间");
    lv_table_set_cell_value(g_list, 0, 4, "状态");
    lv_obj_add_event_cb(g_list, table_event_cb, LV_EVENT_VALUE_CHANGED, NULL);

    /*右侧按钮列*/
    const char *btn_texts[] = {"添加药物", "确认服用", "删除"};
    void (*btn_cbs[])(lv_event_t *) = {btn_add_event_cb, btn_taken_event_cb, btn_del_event_cb};
    for(int i = 0; i < 3; i++) {
        lv_obj_t *btn = lv_btn_create(scr);
        lv_obj_set_size(btn, 130, 50);
        lv_obj_align(btn, LV_ALIGN_TOP_RIGHT, -15, 80 + i * 70);
        lv_obj_add_event_cb(btn, btn_cbs[i], LV_EVENT_CLICKED, NULL);
        lv_obj_t *lab = lv_label_create(btn);
        lv_label_set_text(lab, btn_texts[i]);
        lv_obj_set_style_text_font(lab, &ui_chinese_font, 0);
        lv_obj_center(lab);
    }

    /*浮层和公共软键盘*/
    create_form(scr);
    ui_page_keyboard_create(scr);

    refresh_list();
    lv_scr_load(scr);
}
