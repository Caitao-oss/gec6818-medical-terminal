#ifndef GENERAL_INCLUDE_H
#define GENERAL_INCLUDE_H

/*LVGL 主头文件：本头文件里声明了 lv_obj_t 等类型，
 *所以必须在这里引入，include 本头文件的 .c 才不需要自己再 include lvgl*/
#include "../../lvgl/lvgl.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>
#include <time.h>
#include <math.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <errno.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <netdb.h>
#include <pthread.h>
#include <sys/wait.h>
#include <signal.h>     /*kill：循环播放时点屏幕杀掉播放器进程*/
#include <sys/time.h>
#include <sys/resource.h>
#include <sys/ioctl.h>
#include <sys/select.h>
#include <sys/epoll.h>
#include <sys/un.h>
#include <dirent.h>     /*opendir/readdir：健康宣教的图片/视频目录扫描*/

/*健康宣教页的"正在播放视频"标志（定义在 ui_media.c）：
 *为 1 时 main 循环暂停 lv_timer_handler，把 framebuffer 让给播放器*/
extern volatile int g_video_playing;

/*正在播放的播放器子进程 pid（定义在 ui_media.c，-1 = 没在播）*/
extern volatile int g_video_pid;

/*==================== 页面入口函数 ====================*/
/*每个页面一个 xxx_all()，负责"创建本页屏幕 + lv_scr_load 切换过去"。
 *页面之间互相跳转就是直接调用对方的 xxx_all()。*/

/*登陆界面（ui_login.c），main.c 启动时调用*/
void ui_login_all(void);

/*首页（ui_main.c），登陆成功后进入；也是所有子页面"返回"的落点*/
void ui_main_all(void);

/*子页面（Day 3 起逐个填实内容）*/
void ui_patient_all(void);   /*患者管理：SQLite patients 表 CRUD*/
void ui_health_all(void);    /*健康监测：pthread 数据线程 + Chart*/
void ui_record_all(void);    /*健康档案：health_records 历史查询*/
void ui_medicine_all(void);  /*用药提醒：medicines 表*/
void ui_media_all(void);     /*健康宣教：图片浏览 + 视频播放*/
void ui_sos_all(void);       /*紧急呼叫：日志 + TCP 通知*/
void ui_setting_all(void);   /*系统设置：网络/服务器/数据库信息*/

/*子页面公共框架（ui_page.c）：创建带标题栏和返回按钮的页面，
 *返回屏幕对象，调用者往上加内容后自行 lv_scr_load*/
lv_obj_t *ui_page_create(const char *title);

/*子页面公共软键盘（ui_page.c）：在页面上创建键盘（初始隐藏），
 *配合 ui_page_textarea_setup() 使用——文本框聚焦时自动弹出*/
lv_obj_t *ui_page_keyboard_create(lv_obj_t *scr);
void ui_page_textarea_setup(lv_obj_t *ta);

#endif // ! 