#include "../../myinclude/general_include.h"
#include "../../myinclude/patient.h"
#include "../../myinclude/network.h"

// 中文字体：所有界面文字都必须用它（默认 Montserrat 没有汉字字形）
LV_FONT_DECLARE(ui_chinese_font);

//首页信息区标签（当前患者/患者总数/网络状态），定时器回调里刷新
static lv_obj_t *g_patient_label = NULL;
static lv_obj_t *g_net_label = NULL;

/**
 * @brief 首页时间显示的定时器回调
 *
 * lv_timer_handler() 主循环里每隔 1000ms 被调用一次，
 * 读取系统时间刷新到首页的日期时间标签上。
 */
static void clock_timer_cb(lv_timer_t *timer)
{
    //创建定时器时把标签对象存在 user_data 里，这里取出来刷新
    lv_obj_t *label = timer->user_data;

    //读系统当前时间
    time_t now = time(NULL);
    struct tm *t = localtime(&now);
    //格式化成 "2026-08-28 10:30:00"（纯 ASCII，用默认字体即可）
    char buf[32] = {0};
    strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M:%S", t);
    lv_label_set_text(label, buf);

    //网络状态：● 已连接 / ○ 已断开（文档第三十四节）
    if(network_status() == NET_CONNECTED) {
        lv_label_set_text(g_net_label, "网络 ● 已连接");
        lv_obj_set_style_text_color(g_net_label, lv_color_hex(0x00cc00), 0);
    }
    else {
        lv_label_set_text(g_net_label, "网络 ○ 已断开");
        lv_obj_set_style_text_color(g_net_label, lv_color_hex(0xff4444), 0);
    }
}

/**
 * @brief 首页功能入口按钮的点击事件回调
 *
 * 7 个入口按钮共用这一个回调：跳转目标页面函数通过 user_data 传进来
 * （函数指针），避免每个按钮都写一个几乎一样的回调。
 */
static void entry_event_cb(lv_event_t *e)
{
    // 只响应点击事件
    if(lv_event_get_code(e) != LV_EVENT_CLICKED) return;

    //取出创建按钮时塞进 user_data 的目标页面函数并调用
    void (*target_page)(void) = lv_event_get_user_data(e);
    if(target_page != NULL) {
        target_page();
    }
}

/**
 * @brief 在首页上创建一个功能入口按钮
 *
 * @param parent 按钮挂载的父对象（必须是首页屏幕 scr，不能用 lv_scr_act()：
 *               本函数被调用时 lv_scr_load 还没执行，lv_scr_act() 还是登录界面）
 * @param text   按钮文字
 * @param x,y    相对屏幕中心的偏移
 * @param target 点击后跳转的目标页面函数（如 ui_patient_all）
 */
static void home_add_entry(lv_obj_t *parent, const char *text, lv_coord_t x, lv_coord_t y, void (*target)(void))
{
    //创建按钮：显式挂到传入的屏幕上，不依赖 lv_scr_act() 的时机
    lv_obj_t *btn = lv_btn_create(parent);
    //按钮尺寸：800x480 的屏上两列三行布局
    lv_obj_set_size(btn, 220, 70);
    lv_obj_align(btn, LV_ALIGN_CENTER, x, y);
    //注册共用的点击回调，目标页面函数通过 user_data 传进去
    lv_obj_add_event_cb(btn, entry_event_cb, LV_EVENT_CLICKED, target);

    //按钮文字（中文必须用自定义中文字体）
    lv_obj_t *label = lv_label_create(btn);
    lv_label_set_text(label, text);
    lv_obj_set_style_text_font(label, &ui_chinese_font, 0);
    lv_obj_center(label);
}

/**
 * @brief 创建首页并切换过去（登陆成功后的落点）
 *
 * 布局（对应需求文档第六节）：
 *   顶部：系统名称 + 日期时间
 *   中部：6 个功能入口（两列三行）
 *   右上：系统设置入口
 */
void ui_main_all(void)
{
    //创建首页屏幕
    lv_obj_t *scr = lv_obj_create(NULL);
    lv_obj_set_style_bg_color(scr, lv_color_hex(0x000000), 0);

    //背景图（mydata/ui_main.c，原图 1280x720 已缩放成 800x480，比屏幕大画不出来）
    //先建图片，后面的控件创建得更晚，自然都盖在图片上面
    LV_IMG_DECLARE(ui_main);
    lv_obj_t *bg_img = lv_img_create(scr);
    lv_img_set_src(bg_img, &ui_main);
    lv_obj_align(bg_img, LV_ALIGN_CENTER, 0, 0);

    //系统名称：顶部居中大字
    //背景换成浅色调后白字看不清，改成深蓝灰
    lv_obj_t *title_label = lv_label_create(scr);
    lv_label_set_text(title_label, "智慧医疗终端");
    lv_obj_set_style_text_font(title_label, &ui_chinese_font, 0);
    lv_obj_set_style_text_color(title_label, lv_color_hex(0x1a3a5c), 0);
    lv_obj_align(title_label, LV_ALIGN_TOP_MID, 0, 10);

    //日期时间标签：先放空文本，下面由定时器每秒刷新
    lv_obj_t *clock_label = lv_label_create(scr);
    lv_label_set_text(clock_label, "");
    lv_obj_set_style_text_color(clock_label, lv_color_hex(0x444444), 0);
    lv_obj_align(clock_label, LV_ALIGN_TOP_MID, -90, 45);
    //创建 lv_timer 定时器：1000ms 触发一次，标签对象通过 user_data 带给回调
    //注意：每次创建首页都会新建一个定时器，目前首页只创建一次，够用
    lv_timer_create(clock_timer_cb, 1000, clock_label);

    //网络状态标签：紧跟在时间右边，定时器回调里刷新
    //偏移从 130 改 60：右上角"系统设置"按钮占到 x=540，标签再靠右会被盖住
    g_net_label = lv_label_create(scr);
    lv_label_set_text(g_net_label, "");
    lv_obj_set_style_text_font(g_net_label, &ui_chinese_font, 0);
    lv_obj_align(g_net_label, LV_ALIGN_TOP_MID, 60, 45);

    //当前患者 + 患者总数（文档 6.1：进入首页时从数据库查一次）
    g_patient_label = lv_label_create(scr);
    lv_obj_set_style_text_font(g_patient_label, &ui_chinese_font, 0);
    lv_obj_set_style_text_color(g_patient_label, lv_color_hex(0x333333), 0);
    lv_obj_align(g_patient_label, LV_ALIGN_TOP_LEFT, 60, 85);
    Patient cur;
    if(patient_current_get(&cur) == 0) {
        lv_label_set_text_fmt(g_patient_label, "当前患者：%s   患者总数:%d",
                              cur.name, patient_count());
    }
    else {
        lv_label_set_text(g_patient_label, "当前患者：无   患者总数:0");
    }

    //6 个功能入口，两列三行布局（x: ±160，y: -40 / 60 / 160）
    home_add_entry(scr, "患者管理", -160, -40, ui_patient_all);
    home_add_entry(scr, "健康监测",  160, -40, ui_health_all);
    home_add_entry(scr, "健康档案", -160,  60, ui_record_all);
    home_add_entry(scr, "用药提醒",  160,  60, ui_medicine_all);
    home_add_entry(scr, "健康宣教", -160, 160, ui_media_all);
    home_add_entry(scr, "紧急呼叫",  160, 160, ui_sos_all);

    //系统设置入口：右上角小按钮
    home_add_entry(scr, "系统设置", 250, -195, ui_setting_all);

    //切换到首页
    lv_scr_load(scr);
}
