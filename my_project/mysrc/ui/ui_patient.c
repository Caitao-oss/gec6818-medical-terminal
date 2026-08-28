#include "../../myinclude/general_include.h"
#include "../../myinclude/patient.h"

/*中文字体：所有界面文字都必须用它（默认 Montserrat 没有汉字字形）*/
LV_FONT_DECLARE(ui_chinese_font);

/*==================== 页面内控件 ====================*/
static lv_obj_t *g_table = NULL;    /*患者列表表格*/
static lv_obj_t *g_form = NULL;     /*新增/修改表单浮层（初始隐藏）*/
static lv_obj_t *g_ta_name = NULL;  /*表单：姓名*/
static lv_obj_t *g_ta_age = NULL;   /*表单：年龄*/
static lv_obj_t *g_ta_gender = NULL;/*表单：性别*/
static lv_obj_t *g_ta_phone = NULL; /*表单：电话*/
static lv_obj_t *g_ta_search = NULL;/*搜索框*/
static int g_sel_id = 0;            /*当前选中的患者 id（0 表示没选中）*/
static int g_form_edit = 0;         /*表单模式：0 新增 / 1 修改*/

/*==================== 列表刷新 ====================*/

/*遍历回调：把一个患者写进表格的一行。
 *user_data 带的就是表格对象，第 0 行是表头所以从 1 开始*/
static int list_fill_cb(const Patient *p, void *user_data)
{
    lv_obj_t *table = (lv_obj_t *)user_data;
    uint16_t row = lv_table_get_row_cnt(table);   /*当前行数=新行的行号*/
    lv_table_set_cell_value_fmt(table, row, 0, "%d", p->id);
    lv_table_set_cell_value_fmt(table, row, 1, "%s", p->name);
    lv_table_set_cell_value_fmt(table, row, 2, "%d", p->age);
    lv_table_set_cell_value_fmt(table, row, 3, "%s", p->gender);
    lv_table_set_cell_value_fmt(table, row, 4, "%s", p->phone);
    return 0;   /*继续遍历下一条*/
}

/*重建患者列表：清空表格重新查询。
 *@param filter 姓名过滤串，NULL/空串 表示查全部（文档 10.2）*/
static void refresh_list(const char *filter)
{
    /*清掉表头以外的所有行：把行数裁回 1，再重新查询填充*/
    lv_table_set_row_cnt(g_table, 1);

    if(filter == NULL || filter[0] == '\0') {
        patient_list(list_fill_cb, g_table);
    }
    else {
        patient_find_by_name(filter, list_fill_cb, g_table);
    }
}

/*==================== 表单浮层 ====================*/

/*表单取消：只关浮层，不碰数据*/
static void form_cancel_event_cb(lv_event_t *e)
{
    (void)e;
    lv_obj_add_flag(g_form, LV_OBJ_FLAG_HIDDEN);
}

/*表单确认：校验输入 -> 新增或修改 -> 关浮层 -> 刷新列表
 *参数合法性由业务层 patient_add/patient_modify 检查（分层：UI 不管规则）*/
static void form_ok_event_cb(lv_event_t *e)
{
    (void)e;
    const char *name   = lv_textarea_get_text(g_ta_name);
    const char *age_s  = lv_textarea_get_text(g_ta_age);
    const char *gender = lv_textarea_get_text(g_ta_gender);
    const char *phone  = lv_textarea_get_text(g_ta_phone);
    int age = atoi(age_s);      /*空串/非数字 -> 0，业务层会拦下非法年龄*/

    if(g_form_edit) {
        patient_modify(g_sel_id, name, age, gender, phone);
    }
    else {
        patient_add(name, age, gender, phone);
    }

    lv_obj_add_flag(g_form, LV_OBJ_FLAG_HIDDEN);
    refresh_list(NULL);
}

/*创建新增/修改共用的表单浮层（初始隐藏，点"添加/修改"时弹出）*/
static void create_form(lv_obj_t *scr)
{
    /*深色浮层盖住屏幕中部，避免误点下面的列表*/
    g_form = lv_obj_create(scr);
    lv_obj_set_size(g_form, 420, 320);
    lv_obj_align(g_form, LV_ALIGN_CENTER, 0, 0);
    lv_obj_set_style_bg_color(g_form, lv_color_hex(0x202030), 0);
    lv_obj_add_flag(g_form, LV_OBJ_FLAG_HIDDEN);

    lv_obj_t *title = lv_label_create(g_form);
    lv_label_set_text(title, "患者信息");
    lv_obj_set_style_text_font(title, &ui_chinese_font, 0);
    lv_obj_align(title, LV_ALIGN_TOP_MID, 0, 5);

    /*四个输入行：标签 + 文本框*/
    const char *labels[] = {"姓名", "年龄", "性别", "电话"};
    lv_obj_t **tas[] = {&g_ta_name, &g_ta_age, &g_ta_gender, &g_ta_phone};
    for(int i = 0; i < 4; i++) {
        lv_obj_t *lab = lv_label_create(g_form);
        lv_label_set_text(lab, labels[i]);
        lv_obj_set_style_text_font(lab, &ui_chinese_font, 0);
        lv_obj_align(lab, LV_ALIGN_TOP_LEFT, 20, 42 + i * 45);

        lv_obj_t *ta = lv_textarea_create(g_form);
        lv_obj_set_size(ta, 240, 34);
        lv_obj_align(ta, LV_ALIGN_TOP_LEFT, 80, 36 + i * 45);
        lv_textarea_set_one_line(ta, true);
        lv_obj_set_style_text_font(ta, &ui_chinese_font, 0);
        ui_page_textarea_setup(ta);     /*聚焦弹出公共软键盘*/
        *tas[i] = ta;
    }

    /*确认 / 取消：事件回调都是 static 函数，直接注册*/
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
    g_form_edit = 0;
    /*清空四个输入框再弹出*/
    lv_textarea_set_text(g_ta_name, "");
    lv_textarea_set_text(g_ta_age, "");
    lv_textarea_set_text(g_ta_gender, "");
    lv_textarea_set_text(g_ta_phone, "");
    lv_obj_clear_flag(g_form, LV_OBJ_FLAG_HIDDEN);
    lv_obj_move_foreground(g_form);
}

static void btn_edit_event_cb(lv_event_t *e)
{
    (void)e;
    if(g_sel_id == 0) {
        return;     /*没选中行就不响应*/
    }
    Patient p;
    if(patient_find_by_id(g_sel_id, &p) != 0) {
        return;
    }
    g_form_edit = 1;
    lv_textarea_set_text(g_ta_name, p.name);
    /*lv_textarea_set_text 不是 printf 风格，数字要先 snprintf 成字符串*/
    char buf[16];
    snprintf(buf, sizeof(buf), "%d", p.age);
    lv_textarea_set_text(g_ta_age, buf);
    lv_textarea_set_text(g_ta_gender, p.gender);
    lv_textarea_set_text(g_ta_phone, p.phone);
    lv_obj_clear_flag(g_form, LV_OBJ_FLAG_HIDDEN);
    lv_obj_move_foreground(g_form);
}

static void btn_del_event_cb(lv_event_t *e)
{
    (void)e;
    if(g_sel_id == 0) {
        return;
    }
    patient_remove(g_sel_id);
    g_sel_id = 0;
    refresh_list(NULL);
}

static void btn_refresh_event_cb(lv_event_t *e)
{
    (void)e;
    refresh_list(NULL);
}

static void btn_search_event_cb(lv_event_t *e)
{
    (void)e;
    refresh_list(lv_textarea_get_text(g_ta_search));
}

/*表格点击：记住选中行的患者 id（第 0 列存的就是 id）*/
static void table_event_cb(lv_event_t *e)
{
    if(lv_event_get_code(e) != LV_EVENT_VALUE_CHANGED) return;
    lv_obj_t *table = lv_event_get_target(e);
    uint16_t row, col;
    lv_table_get_selected_cell(table, &row, &col);
    /*row 0 是表头；LV_TABLE_CELL_NONE(0xFFFF) 表示没有选中*/
    if(row == 0 || row == (uint16_t)-1) {
        g_sel_id = 0;
        return;
    }
    g_sel_id = atoi(lv_table_get_cell_value(table, row, 0));
}

/**
 * @brief 创建患者管理页面并切换过去
 *
 * 布局：左侧患者列表表格，右侧操作按钮列，居中弹出新增/修改表单。
 * 数据流：UI 按钮 -> patient_xxx() 业务层 -> database_xxx() -> SQLite，
 * UI 回调里不出现任何 SQL（文档第四十二节的分层要求）。
 */
void ui_patient_all(void)
{
    /*页面框架（标题 + 返回按钮）*/
    lv_obj_t *scr = ui_page_create("患者管理");

    /*患者列表表格：1 行表头 + 数据行
     *宽度 510（右边缘 x=570）：右下角搜索框占到 x=580，540 宽会被压住 20px；
     *缩的 30px 从年龄/性别两列各让 15px，两列只有数字/两三个字够用*/
    g_table = lv_table_create(scr);
    lv_obj_set_size(g_table, 510, 350);
    /*往下挪避开加大后的返回按钮（按钮占到 y=75），否则表格盖住按钮右下角*/
    lv_obj_align(g_table, LV_ALIGN_TOP_LEFT, 60, 85);
    lv_obj_set_style_text_font(g_table, &ui_chinese_font, 0);
    lv_table_set_col_width(g_table, 0, 70);
    lv_table_set_col_width(g_table, 1, 150);
    lv_table_set_col_width(g_table, 2, 70);
    lv_table_set_col_width(g_table, 3, 70);
    lv_table_set_col_width(g_table, 4, 160);
    lv_table_set_cell_value(g_table, 0, 0, "ID");
    lv_table_set_cell_value(g_table, 0, 1, "姓名");
    lv_table_set_cell_value(g_table, 0, 2, "年龄");
    lv_table_set_cell_value(g_table, 0, 3, "性别");
    lv_table_set_cell_value(g_table, 0, 4, "电话");
    lv_obj_add_event_cb(g_table, table_event_cb, LV_EVENT_VALUE_CHANGED, NULL);

    /*右侧按钮列：添加/修改/删除/刷新*/
    const char *btn_texts[] = {"添加", "修改", "删除", "刷新"};
    void (*btn_cbs[])(lv_event_t *) = {btn_add_event_cb, btn_edit_event_cb,
                                       btn_del_event_cb, btn_refresh_event_cb};
    for(int i = 0; i < 4; i++) {
        lv_obj_t *btn = lv_btn_create(scr);
        lv_obj_set_size(btn, 130, 45);
        lv_obj_align(btn, LV_ALIGN_TOP_RIGHT, -15, 60 + i * 60);
        lv_obj_add_event_cb(btn, btn_cbs[i], LV_EVENT_CLICKED, NULL);
        lv_obj_t *lab = lv_label_create(btn);
        lv_label_set_text(lab, btn_texts[i]);
        lv_obj_set_style_text_font(lab, &ui_chinese_font, 0);
        lv_obj_center(lab);
    }

    /*右下角：姓名搜索框 + 查询按钮（按姓名模糊查询，文档 10.2）*/
    g_ta_search = lv_textarea_create(scr);
    lv_obj_set_size(g_ta_search, 130, 40);
    lv_obj_align(g_ta_search, LV_ALIGN_TOP_RIGHT, -90, 300);
    lv_textarea_set_one_line(g_ta_search, true);
    lv_textarea_set_placeholder_text(g_ta_search, "按姓名查询");
    lv_obj_set_style_text_font(g_ta_search, &ui_chinese_font, 0);
    ui_page_textarea_setup(g_ta_search);

    lv_obj_t *btn_search = lv_btn_create(scr);
    lv_obj_set_size(btn_search, 60, 40);
    lv_obj_align(btn_search, LV_ALIGN_TOP_RIGHT, -15, 300);
    lv_obj_add_event_cb(btn_search, btn_search_event_cb, LV_EVENT_CLICKED, NULL);
    lv_obj_t *lab_search = lv_label_create(btn_search);
    lv_label_set_text(lab_search, "查询");
    lv_obj_set_style_text_font(lab_search, &ui_chinese_font, 0);
    lv_obj_center(lab_search);

    /*表单浮层（创建时隐藏）+ 公共软键盘*/
    create_form(scr);
    ui_page_keyboard_create(scr);

    /*进页面先加载一次全量列表*/
    refresh_list(NULL);

    lv_scr_load(scr);
}
