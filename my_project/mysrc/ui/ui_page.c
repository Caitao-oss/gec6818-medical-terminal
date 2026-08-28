#include "../../myinclude/general_include.h"

// 中文字体：所有界面文字都必须用它（默认 Montserrat 没有汉字字形）
LV_FONT_DECLARE(ui_chinese_font);

/**
 * @brief "返回"按钮的点击事件回调
 *
 * 每个子页面的返回按钮行为都一样：回到首页。
 * 所以把回调做成 static 放在这里，由 ui_page_create() 统一注册，
 * 各子页面不用自己再写一遍。
 */
static void page_back_event_cb(lv_event_t *e)
{
    // 只响应点击事件
    if(lv_event_get_code(e) != LV_EVENT_CLICKED) return;

    // 跳回首页（实现见 ui_main.c）
    ui_main_all();
}

/**
 * @brief 创建一个带标题栏和返回按钮的空页面
 *
 * 这是所有子页面的统一框架：
 *  1. 黑色背景的独立屏幕（lv_obj_create(NULL)）
 *  2. 顶部居中的页面标题
 *  3. 左上角的"返回"按钮，点击后跳回首页
 *
 * @param title 页面标题，如"患者管理"
 * @return 创建好的屏幕对象，调用者在它上面继续添加本页面的内容
 *
 * 注意：拿到返回值后记得调用 lv_scr_load(scr) 把页面显示出来
 */
lv_obj_t *ui_page_create(const char *title)
{
    //创建独立屏幕（父对象传 NULL 就是一个新页面）
    lv_obj_t *scr = lv_obj_create(NULL);
    //黑色背景兜底，与登陆界面风格统一
    lv_obj_set_style_bg_color(scr, lv_color_hex(0x000000), 0);

    //背景图（和首页同一张，mydata/ui_main.c，800x480）
    //先建图片，后面的控件创建得更晚，自然都盖在图片上面
    LV_IMG_DECLARE(ui_main);
    lv_obj_t *bg_img = lv_img_create(scr);
    lv_img_set_src(bg_img, &ui_main);
    lv_obj_align(bg_img, LV_ALIGN_CENTER, 0, 0);

    //页面标题：顶部居中
    //背景是浅色调，白字看不清，用深蓝灰
    lv_obj_t *title_label = lv_label_create(scr);
    lv_label_set_text(title_label, title);
    lv_obj_set_style_text_font(title_label, &ui_chinese_font, 0);
    lv_obj_set_style_text_color(title_label, lv_color_hex(0x1a3a5c), 0);
    lv_obj_align(title_label, LV_ALIGN_TOP_MID, 0, 15);

    //左上角"返回"按钮
    //尺寸加大到 150x70：触摸校准在屏幕左上角有 20~30px 的外推偏差
    //（gslX680 边缘非线性 + 5 点透视拟合，实测落点比手指位置低 10~16px），
    //小按钮会被点空；加大后偏差落点仍在按钮内
    lv_obj_t *back_btn = lv_btn_create(scr);
    lv_obj_set_size(back_btn, 150, 70);
    lv_obj_align(back_btn, LV_ALIGN_TOP_LEFT, 5, 5);
    //点击后跳回首页，回调在本文件开头
    lv_obj_add_event_cb(back_btn, page_back_event_cb, LV_EVENT_CLICKED, NULL);
    //按钮上的文字
    lv_obj_t *back_label = lv_label_create(back_btn);
    lv_label_set_text(back_label, "返回");
    lv_obj_set_style_text_font(back_label, &ui_chinese_font, 0);
    lv_obj_center(back_label);

    return scr;
}

/*==================== 子页面公共软键盘 ====================
 *患者管理/用药提醒/系统设置三个页面都有输入表单，
 *键盘的"聚焦绑定/失焦隐藏/按键收起"逻辑完全一样，统一放在这里。*/

/*当前页面的键盘对象：每次进入新页面重建（旧键盘随旧屏幕销毁）*/
static lv_obj_t *g_page_keyboard = NULL;

/*文本框聚焦/失焦回调（和登陆页同一个套路）*/
static void page_textarea_event_cb(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);

    if(code == LV_EVENT_FOCUSED) {
        /*聚焦时把键盘切到当前文本框，否则输入永远进最开始绑定的那个*/
        lv_keyboard_set_textarea(g_page_keyboard, lv_event_get_target(e));
        lv_obj_clear_flag(g_page_keyboard, LV_OBJ_FLAG_HIDDEN);
        lv_obj_move_foreground(g_page_keyboard);
    }
    else if(code == LV_EVENT_DEFOCUSED) {
        lv_obj_add_flag(g_page_keyboard, LV_OBJ_FLAG_HIDDEN);
    }
}

/*键盘"完成/取消"按键回调：收起键盘并让文本框失焦*/
static void page_keyboard_event_cb(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if(code == LV_EVENT_READY || code == LV_EVENT_CANCEL) {
        lv_obj_add_flag(g_page_keyboard, LV_OBJ_FLAG_HIDDEN);
        lv_obj_t *ta = lv_keyboard_get_textarea(g_page_keyboard);
        if(ta != NULL) {
            lv_obj_clear_state(ta, LV_STATE_FOCUSED);
        }
    }
}

/*在页面上创建公共软键盘（初始隐藏），返回键盘对象*/
lv_obj_t *ui_page_keyboard_create(lv_obj_t *scr)
{
    g_page_keyboard = lv_keyboard_create(scr);
    lv_obj_add_flag(g_page_keyboard, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_event_cb(g_page_keyboard, page_keyboard_event_cb, LV_EVENT_ALL, NULL);
    return g_page_keyboard;
}

/*给表单文本框挂上"聚焦弹出键盘"的行为*/
void ui_page_textarea_setup(lv_obj_t *ta)
{
    lv_obj_add_event_cb(ta, page_textarea_event_cb, LV_EVENT_ALL, NULL);
}
