#include "../../myinclude/general_include.h"
#include "../../myinclude/network.h"
#include "../../myinclude/patient.h"

/*中文字体：所有界面文字都必须用它（默认 Montserrat 没有汉字字形）*/
LV_FONT_DECLARE(ui_chinese_font);

/*确认呼叫按钮回调（文档第三十八节：日志记录 + TCP 通知，不做复杂救援系统）*/
static void sos_confirm_event_cb(lv_event_t *e)
{
    if(lv_event_get_code(e) != LV_EVENT_CLICKED) return;
    lv_obj_t *result = lv_event_get_user_data(e);

    /*日志先行：无论网络是否通，本地都要留下紧急事件记录*/
    log_write("WARN", "SOS triggered!");

    /*TCP 通知服务器（网络断开时 network_send_sos 返回 -1，不影响日志）*/
    int ret = network_send_sos();

    /*把结果反馈在页面上*/
    if(ret == 0) {
        lv_label_set_text(result, "呼叫已发送");
        lv_obj_set_style_text_color(result, lv_color_hex(0x00ff00), 0);
    }
    else {
        lv_label_set_text(result, "网络未连接，已在本地记录");
        lv_obj_set_style_text_color(result, lv_color_hex(0xff6600), 0);
    }
}

/**
 * @brief 创建紧急呼叫页面并切换过去
 */
void ui_sos_all(void)
{
    /*页面框架（标题 + 返回按钮）*/
    lv_obj_t *scr = ui_page_create("紧急呼叫");

    /*大号 SOS 字样*/
    lv_obj_t *sos_label = lv_label_create(scr);
    lv_label_set_text(sos_label, "SOS");
    lv_obj_set_style_text_color(sos_label, lv_color_hex(0xff0000), 0);
    lv_obj_align(sos_label, LV_ALIGN_CENTER, 0, -80);

    /*结果提示（初始为空，点击后更新）*/
    lv_obj_t *result = lv_label_create(scr);
    lv_label_set_text(result, "");
    lv_obj_set_style_text_font(result, &ui_chinese_font, 0);
    lv_obj_align(result, LV_ALIGN_CENTER, 0, -10);

    /*确认呼叫按钮：把结果标签通过 user_data 带给回调*/
    lv_obj_t *btn = lv_btn_create(scr);
    lv_obj_set_size(btn, 220, 70);
    lv_obj_align(btn, LV_ALIGN_CENTER, 0, 80);
    lv_obj_set_style_bg_color(btn, lv_color_hex(0xcc0000), 0);
    lv_obj_add_event_cb(btn, sos_confirm_event_cb, LV_EVENT_CLICKED, result);
    lv_obj_t *btn_lab = lv_label_create(btn);
    lv_label_set_text(btn_lab, "确认呼叫");
    lv_obj_set_style_text_font(btn_lab, &ui_chinese_font, 0);
    lv_obj_center(btn_lab);

    lv_scr_load(scr);
}
