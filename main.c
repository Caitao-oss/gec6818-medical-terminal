#include "lvgl/lvgl.h"
#include "lvgl/demos/lv_demos.h"
#include "lv_drivers/display/fbdev.h"
#include "lv_drivers/indev/evdev.h"
#include <unistd.h>
#include <pthread.h>
#include <time.h>
#include <sys/time.h>

//自己的头文件
#include "./my_project/myinclude/my_bmp.h"
//业务模块（需求文档第四十九节的启动顺序：日志->配置->数据库->网络->健康线程->LVGL）
#include "./my_project/myinclude/logger.h"
#include "./my_project/myinclude/config.h"
#include "./my_project/myinclude/database.h"
#include "./my_project/myinclude/network.h"
#include "./my_project/myinclude/health.h"

#define DISP_BUF_SIZE (128 * 1024)

int main(void)
{
    /*========== 业务模块初始化（都在 LVGL 之前，UI 起来就有数据）==========*/
    logger_init();      /*日志最先：后面模块的日志才有落点*/
    config_load();      /*读 system.conf（服务器地址/心跳间隔）*/
    database_init();    /*打开 medical.db 并建三张表*/
    network_start();    /*网络线程：连接 PC 服务器 + 心跳 + 自动重连*/
    health_start();     /*健康采集线程：每秒模拟一组生命体征*/

    /*========== LittlevGL init ==========*/
    lv_init();

    /*Linux frame buffer device init*/
    fbdev_init();

    /*A small buffer for LittlevGL to draw the screen's content*/
    static lv_color_t buf[DISP_BUF_SIZE];

    /*Initialize a descriptor for the buffer*/
    static lv_disp_draw_buf_t disp_buf;
    lv_disp_draw_buf_init(&disp_buf, buf, NULL, DISP_BUF_SIZE);

    /*Initialize and register a display driver*/
    static lv_disp_drv_t disp_drv;
    lv_disp_drv_init(&disp_drv);
    disp_drv.draw_buf   = &disp_buf;
    disp_drv.flush_cb   = fbdev_flush;
    disp_drv.hor_res    = 800;
    disp_drv.ver_res    = 480;
    lv_disp_drv_register(&disp_drv);

    evdev_init();
    static lv_indev_drv_t indev_drv_1;
    lv_indev_drv_init(&indev_drv_1); /*Basic initialization*/
    indev_drv_1.type = LV_INDEV_TYPE_POINTER;

    /*This function will be called periodically (by the library) to get the mouse position and state*/
    indev_drv_1.read_cb = evdev_read;
    lv_indev_drv_register(&indev_drv_1);
    /*触屏项目不需要鼠标光标：手指就是指针，
     *mouse_cursor_icon 在 32bpp 帧缓冲下会渲染成黑色小方块跟着点击走*/


    /*Create a Demo*/
    //lv_demo_widgets();
    /*======================================*/

    //显示登陆界面
    ui_login_all();

    /*======================================*/
    /*Handle LitlevGL tasks (tickless mode)*/
    while(1) {
        /*播放状态沿检测：刚开播的 500ms 内忽略触摸，点视频列表那一下的余波不能当成"退出"*/
        static int last_playing = 0;
        static int grace_ms = 0;

        /*视频播放期间暂停 LVGL：播放器直接写 framebuffer，
         *LVGL 再刷屏就会和视频画面互相覆盖（见 ui_media.c）
         *但循环播放不会自己结束，这里继续轮询触摸：点一下屏幕就杀掉播放器退回*/
        if(g_video_playing) {
            if(!last_playing) {
                grace_ms = 500;
                last_playing = 1;
            }

            if(grace_ms <= 0) {
                lv_indev_data_t touch;
                memset(&touch, 0, sizeof(touch));
                evdev_read(&indev_drv_1, &touch);
                if(touch.state == LV_INDEV_STATE_PR && g_video_pid > 0) {
                    log_write("INFO", "touch during loop playback, stop video (pid=%d)", g_video_pid);
                    kill(g_video_pid, SIGTERM);     /*看护线程 waitpid 收尸后恢复渲染*/
                }
            }
            else {
                grace_ms -= 50;
            }
            usleep(50 * 1000);
            continue;
        }
        else {
            /*播放器刚退出：视频是直接写 framebuffer 的，LVGL 不知道画面被改过，
             *不强制重绘的话屏幕上还冻着视频最后一帧，看着就像"没退出"*/
            if(last_playing) {
                last_playing = 0;
                lv_obj_invalidate(lv_scr_act());
            }
        }
        lv_timer_handler();
        usleep(5000);
    }

    return 0;
}

/*Set in lv_conf.h as `LV_TICK_CUSTOM_SYS_TIME_EXPR`*/
uint32_t custom_tick_get(void)
{
    static uint64_t start_ms = 0;
    if(start_ms == 0) {
        struct timeval tv_start;
        gettimeofday(&tv_start, NULL);
        start_ms = (tv_start.tv_sec * 1000000 + tv_start.tv_usec) / 1000;
    }

    struct timeval tv_now;
    gettimeofday(&tv_now, NULL);
    uint64_t now_ms;
    now_ms = (tv_now.tv_sec * 1000000 + tv_now.tv_usec) / 1000;

    uint32_t time_ms = now_ms - start_ms;
    return time_ms;
}
