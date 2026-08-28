#include "../../myinclude/general_include.h"
#include "../../myinclude/config.h"
#include "../../myinclude/logger.h"
#include "../../myinclude/network.h"

/*中文字体：所有界面文字都必须用它（默认 Montserrat 没有汉字字形）*/
LV_FONT_DECLARE(ui_chinese_font);

/*==================== 页面内控件 ====================*/
static lv_obj_t *g_net_label = NULL;    /*网络状态标签*/
static lv_obj_t *g_ta_ip = NULL;        /*服务器 IP*/
static lv_obj_t *g_ta_port = NULL;      /*服务器端口*/
static lv_obj_t *g_ta_hb = NULL;        /*心跳间隔*/
static lv_obj_t *g_db_label = NULL;     /*数据库文件信息*/

/*网络状态定时刷新：● 已连接 / ○ 已断开（文档第三十四节首页样式）*/
static void net_timer_cb(lv_timer_t *timer)
{
    (void)timer;
    if(network_status() == NET_CONNECTED) {
        lv_label_set_text(g_net_label, "网络：● 已连接");
        lv_obj_set_style_text_color(g_net_label, lv_color_hex(0x00cc00), 0);
    }
    else {
        lv_label_set_text(g_net_label, "网络：○ 已断开");
        lv_obj_set_style_text_color(g_net_label, lv_color_hex(0xff4444), 0);
    }
}

/*保存服务器配置：改 g_config -> 写 system.conf -> 记日志
 *网络线程会按新配置在下次重连时生效（本项目不做热重连，重启程序即生效）*/
static void btn_save_event_cb(lv_event_t *e)
{
    (void)e;
    snprintf(g_config.server_ip, sizeof(g_config.server_ip), "%s",
             lv_textarea_get_text(g_ta_ip));
    int port = atoi(lv_textarea_get_text(g_ta_port));
    int hb   = atoi(lv_textarea_get_text(g_ta_hb));
    if(port > 0 && port <= 65535) g_config.server_port = port;
    if(hb > 0) g_config.heartbeat = hb;

    config_save();
}

/*刷新数据库文件信息：stat 拿大小和修改时间（文档第二十九节）*/
static void refresh_db_info(void)
{
    char dir[128];
    char path[160];
    data_dir_ensure(dir, sizeof(dir));
    snprintf(path, sizeof(path), "%s/medical.db", dir);

    struct stat st;
    if(stat(path, &st) != 0) {
        lv_label_set_text(g_db_label, "数据库文件不存在");
        return;
    }
    /*大小换算成 KB；修改时间格式化成人能读的样子*/
    char timebuf[32];
    struct tm *t = localtime(&st.st_mtime);
    strftime(timebuf, sizeof(timebuf), "%Y-%m-%d %H:%M:%S", t);
    lv_label_set_text_fmt(g_db_label, "数据库: medical.db\n大小: %u KB\n修改: %s",
                          (unsigned)(st.st_size / 1024), timebuf);
}

/**
 * @brief 创建系统设置页面并切换过去
 *
 * 左列：网络状态 + 服务器配置（system.conf，Linux IO 读写）
 * 右列：数据库文件信息（stat）+ 系统日志（system.log 最后 2KB）
 */
void ui_setting_all(void)
{
    /*页面框架（标题 + 返回按钮）*/
    lv_obj_t *scr = ui_page_create("系统设置");

    /*---- 左列：网络状态 + 服务器配置 ----*/
    g_net_label = lv_label_create(scr);
    lv_obj_set_style_text_font(g_net_label, &ui_chinese_font, 0);
    /*往下挪避开加大后的返回按钮（按钮占到 y=75），否则状态文字叠在按钮上*/
    lv_obj_align(g_net_label, LV_ALIGN_TOP_LEFT, 60, 85);
    net_timer_cb(NULL);
    lv_timer_create(net_timer_cb, 2000, NULL);  /*2 秒刷一次网络状态*/

    /*三个配置输入行*/
    const char *labels[] = {"服务器IP", "端口", "心跳(s)"};
    lv_obj_t **tas[] = {&g_ta_ip, &g_ta_port, &g_ta_hb};
    for(int i = 0; i < 3; i++) {
        lv_obj_t *lab = lv_label_create(scr);
        lv_label_set_text(lab, labels[i]);
        lv_obj_set_style_text_font(lab, &ui_chinese_font, 0);
        lv_obj_align(lab, LV_ALIGN_TOP_LEFT, 60, 110 + i * 55);

        lv_obj_t *ta = lv_textarea_create(scr);
        lv_obj_set_size(ta, 200, 38);
        lv_obj_align(ta, LV_ALIGN_TOP_LEFT, 170, 105 + i * 55);
        lv_textarea_set_one_line(ta, true);
        lv_obj_set_style_text_font(ta, &ui_chinese_font, 0);
        ui_page_textarea_setup(ta);
        *tas[i] = ta;
    }
    /*把当前配置填进输入框*/
    lv_textarea_set_text(g_ta_ip, g_config.server_ip);
    char buf[16];
    snprintf(buf, sizeof(buf), "%d", g_config.server_port);
    lv_textarea_set_text(g_ta_port, buf);
    snprintf(buf, sizeof(buf), "%d", g_config.heartbeat);
    lv_textarea_set_text(g_ta_hb, buf);

    lv_obj_t *save = lv_btn_create(scr);
    lv_obj_set_size(save, 120, 42);
    lv_obj_align(save, LV_ALIGN_TOP_LEFT, 170, 280);
    lv_obj_add_event_cb(save, btn_save_event_cb, LV_EVENT_CLICKED, NULL);
    lv_obj_t *save_lab = lv_label_create(save);
    lv_label_set_text(save_lab, "保存配置");
    lv_obj_set_style_text_font(save_lab, &ui_chinese_font, 0);
    lv_obj_center(save_lab);

    /*---- 右列：数据库信息 + 系统日志 ----*/
    g_db_label = lv_label_create(scr);
    lv_obj_set_style_text_font(g_db_label, &ui_chinese_font, 0);
    lv_obj_set_style_text_color(g_db_label, lv_color_hex(0xdddddd), 0);
    lv_obj_align(g_db_label, LV_ALIGN_TOP_RIGHT, -140, 55);
    refresh_db_info();

    lv_obj_t *log_title = lv_label_create(scr);
    lv_label_set_text(log_title, "系统日志");
    lv_obj_set_style_text_font(log_title, &ui_chinese_font, 0);
    lv_obj_align(log_title, LV_ALIGN_TOP_RIGHT, -140, 150);

    /*日志只读文本框：显示 system.log 最后 2KB*/
    lv_obj_t *log_ta = lv_textarea_create(scr);
    lv_obj_set_size(log_ta, 320, 250);
    lv_obj_align(log_ta, LV_ALIGN_TOP_RIGHT, -40, 185);
    lv_obj_set_style_text_font(log_ta, &ui_chinese_font, 0);
    char *logbuf = malloc(2048);
    if(logbuf != NULL) {
        if(logger_tail(logbuf, 2048) > 0) {
            lv_textarea_set_text(log_ta, logbuf);
        }
        else {
            lv_textarea_set_text(log_ta, "(无日志)");
        }
        free(logbuf);
    }

    /*公共软键盘：配置输入框用*/
    ui_page_keyboard_create(scr);

    lv_scr_load(scr);
}
