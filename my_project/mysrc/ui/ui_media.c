#include "../../myinclude/general_include.h"
#include "../../myinclude/logger.h"

/*中文字体：所有界面文字都必须用它（默认 Montserrat 没有汉字字形）*/
LV_FONT_DECLARE(ui_chinese_font);

/*素材目录：相对运行目录（板上约定在 my_project/mydata 下运行，见 CLAUDE.md）*/
#define IMG_DIR   "assets/images"
#define VID_DIR   "assets/video"
#define MAX_FILES 16

/*播放器探测顺序：优先用板上已有的（文档第二十四节）*/
static const char *players[] = {
    "mplayer",              /*GEC6818 课程板一般带 mplayer*/
    "ffplay",
    "gst-launch-1.0",
};

/*正在播放视频的标志：主循环看到它为 1 就暂停 lv_timer_handler，
 *把 framebuffer 完全让给播放器（否则 LVGL 和播放器互相覆盖画面）。
 *main.c 引用这个变量（声明在 general_include.h）*/
volatile int g_video_playing = 0;

/*正在播放的播放器子进程 pid（-1 = 没在播）：视频是无限循环不会自己结束，
 *main 循环里检测到触摸就 kill 这个 pid 退回界面*/
volatile int g_video_pid = -1;

/*==================== 图片浏览 ====================*/

static char g_img_files[MAX_FILES][64]; /*图片文件名列表*/
static int  g_img_count = 0;            /*图片数量*/
static int  g_img_index = 0;            /*当前显示第几张*/
static lv_img_dsc_t g_img_dsc;          /*当前图片的 LVGL 描述符*/
static uint8_t *g_img_buf = NULL;       /*解码后的像素缓冲（换图时释放）*/

/*把目录下所有 .bmp 文件名收进 g_img_files（readdir + 结尾匹配）*/
static void scan_images(void)
{
    g_img_count = 0;
    DIR *d = opendir(IMG_DIR);
    if(d == NULL) {
        return;     /*目录不存在（还没放素材）*/
    }
    struct dirent *ent;
    while((ent = readdir(d)) != NULL && g_img_count < MAX_FILES) {
        const char *name = ent->d_name;
        size_t len = strlen(name);
        /*只收 .bmp / .BMP 结尾的文件*/
        if(len > 4 && strcasecmp(name + len - 4, ".bmp") == 0) {
            snprintf(g_img_files[g_img_count], 64, "%s", name);
            g_img_count++;
        }
    }
    closedir(d);
}

/*解析 24 位 BMP 文件，转成 LVGL 能显示的 lv_img_dsc_t。
 *LVGL 8.2 没有内置 BMP 解码器，所以自己做（也顺便复习 Linux IO）。
 *BMP 行按 4 字节对齐、自下而上存储；LV_COLOR_DEPTH=32 时像素布局是 B,G,R,+pad，
 *和 BMP 的 BGR 顺序天然接近，逐字节搬过来再补上不透明 alpha 即可。
 *@return 0 成功并填好 g_img_dsc/g_img_buf，-1 失败*/
static int load_bmp(const char *path)
{
    FILE *fp = fopen(path, "rb");
    if(fp == NULL) {
        return -1;
    }

    /*---- 文件头 14 字节 + 信息头 40 字节 ----*/
    uint8_t header[54];
    if(fread(header, 1, sizeof(header), fp) != sizeof(header) ||
       header[0] != 'B' || header[1] != 'M') {
        fclose(fp);
        return -1;
    }
    uint32_t data_offset = *(uint32_t *)&header[10];    /*像素数据从文件第几字节开始*/
    int32_t  width       = *(int32_t *)&header[18];
    int32_t  height      = *(int32_t *)&header[22];     /*负数=自上而下存储*/
    uint16_t bpp         = *(uint16_t *)&header[28];
    if(bpp != 24 || width <= 0 || height == 0) {
        fclose(fp);     /*只支持 24 位 BMP（图片素材预先转好）*/
        return -1;
    }
    bool top_down = (height < 0);
    if(top_down) height = -height;

    /*---- 分配像素缓冲并逐行搬运 ----*/
    uint8_t *new_buf = malloc((size_t)width * height * 4);
    if(new_buf == NULL) {
        fclose(fp);
        return -1;
    }

    int row_bytes = width * 3;
    int pad = (4 - (row_bytes % 4)) % 4;    /*BMP 行 4 字节对齐的填充字节*/
    uint8_t *row = malloc(row_bytes + pad);

    for(int y = 0; y < height; y++) {
        if(fread(row, 1, row_bytes + pad, fp) != (size_t)(row_bytes + pad)) {
            free(row); free(new_buf); fclose(fp);
            return -1;
        }
        /*BMP 第 0 行是图片最下面一行；top-down 格式则顺序相反*/
        int dst_y = top_down ? y : (height - 1 - y);
        uint8_t *dst = new_buf + (size_t)dst_y * width * 4;
        for(int x = 0; x < width; x++) {
            uint8_t *px = row + x * 3;      /*B,G,R 顺序*/
            /*组一个 ARGB8888：0xFF000000 | R<<16 | G<<8 | B（小端内存即 B,G,R,0xFF）*/
            uint32_t color = 0xFF000000u | ((uint32_t)px[2] << 16) |
                             ((uint32_t)px[1] << 8) | px[0];
            memcpy(dst + (size_t)x * 4, &color, 4);
        }
    }
    free(row);
    fclose(fp);

    /*换图时释放上一张的缓冲，再挂上新图*/
    free(g_img_buf);
    g_img_buf = new_buf;
    memset(&g_img_dsc, 0, sizeof(g_img_dsc));
    g_img_dsc.header.cf = LV_IMG_CF_TRUE_COLOR;
    g_img_dsc.header.always_zero = 0;
    g_img_dsc.header.w = (uint32_t)width;
    g_img_dsc.header.h = (uint32_t)height;
    g_img_dsc.data = g_img_buf;
    g_img_dsc.data_size = (uint32_t)width * height * 4;
    return 0;
}

/*图片浏览页的控件（进入图片模式时创建）*/
static lv_obj_t *g_img_widget = NULL;
static lv_obj_t *g_img_name_label = NULL;

/*显示第 idx 张图：解码 + 更新控件文字*/
static void show_image(int idx)
{
    if(g_img_count == 0) {
        lv_label_set_text(g_img_name_label, "无图片素材");
        return;
    }
    if(idx < 0) idx = g_img_count - 1;          /*循环翻页*/
    if(idx >= g_img_count) idx = 0;
    g_img_index = idx;

    char path[128];
    snprintf(path, sizeof(path), IMG_DIR "/%s", g_img_files[idx]);
    if(load_bmp(path) != 0) {
        lv_label_set_text(g_img_name_label, "图片解码失败");
        return;
    }
    lv_img_set_src(g_img_widget, &g_img_dsc);
    lv_label_set_text(g_img_name_label, g_img_files[idx]);
}

static void img_prev_event_cb(lv_event_t *e)
{
    (void)e;
    show_image(g_img_index - 1);
}

static void img_next_event_cb(lv_event_t *e)
{
    (void)e;
    show_image(g_img_index + 1);
}

/*==================== 视频播放 ====================*/

static char g_vid_files[MAX_FILES][64];
static int  g_vid_count = 0;
static lv_obj_t *g_vid_list = NULL;     /*视频列表（lv_list）*/
static lv_obj_t *g_status_label = NULL; /*播放状态提示*/

/*收目录下的 .mp4 文件名*/
static void scan_videos(void)
{
    g_vid_count = 0;
    DIR *d = opendir(VID_DIR);
    if(d == NULL) {
        return;
    }
    struct dirent *ent;
    while((ent = readdir(d)) != NULL && g_vid_count < MAX_FILES) {
        const char *name = ent->d_name;
        size_t len = strlen(name);
        if(len > 4 && strcasecmp(name + len - 4, ".mp4") == 0) {
            snprintf(g_vid_files[g_vid_count], 64, "%s", name);
            g_vid_count++;
        }
    }
    closedir(d);
}

/*看护线程：阻塞等播放器进程退出，退出后恢复 LVGL 渲染。
 *为什么不用 lv_timer 轮询 waitpid？播放期间主循环已暂停 lv_timer_handler，
 *轮询根本不会跑，所以必须用独立线程。*/
static void *video_watch_thread(void *arg)
{
    pid_t pid = (pid_t)(intptr_t)arg;
    int status;
    waitpid(pid, &status, 0);       /*阻塞到播放器退出，顺便回收子进程*/
    g_video_pid = -1;               /*清掉 pid，配合 g_video_playing 一起恢复*/
    g_video_playing = 0;
    log_write("INFO", "video player exited (status=%d)", status);
    return NULL;
}

/*视频列表点击：fork 子进程跑播放器（文档第二十五节）*/
static void video_play_event_cb(lv_event_t *e)
{
    if(lv_event_get_code(e) != LV_EVENT_CLICKED) return;
    lv_obj_t *btn = lv_event_get_target(e);
    int idx = (int)(intptr_t)lv_obj_get_user_data(btn);
    if(idx < 0 || idx >= g_vid_count) return;

    char path[160];
    snprintf(path, sizeof(path), VID_DIR "/%s", g_vid_files[idx]);

    pid_t pid = fork();
    if(pid < 0) {
        log_error("fork fail");
        return;
    }
    if(pid == 0) {
        /*---- 子进程：依次尝试播放器，exec 成功就不会返回 ----*/
        /*-loop 0 无限循环（宣教演示要反复播）；退出靠主循环里点屏幕 kill*/
        char *args_mplayer[] = {"mplayer", "-loop", "0", "-fs", "-zoom", "-x", "800", "-y", "480", path, NULL};
        char *args_ffplay[]  = {"ffplay", "-fs", path, NULL};
        char *args_gst[]     = {"gst-launch-1.0", "playbin", path, NULL};
        execvp(players[0], args_mplayer);
        execvp(players[1], args_ffplay);
        execvp(players[2], args_gst);
        /*三个播放器都不存在才会走到这*/
        _exit(127);
    }

    /*---- 父进程：暂停 LVGL 渲染，让看护线程去收尸 ----*/
    g_video_pid = pid;
    g_video_playing = 1;
    log_write("INFO", "play video: %s (pid=%d)", path, pid);

    pthread_t tid;
    if(pthread_create(&tid, NULL, video_watch_thread, (void *)(intptr_t)pid) == 0) {
        pthread_detach(tid);
    }
    else {
        /*看护线程创建失败就没有人恢复渲染了，兜底立即恢复*/
        g_video_playing = 0;
    }
}

/*==================== 页面入口 ====================*/

/**
 * @brief 创建健康宣教页面并切换过去
 *
 * 两个子功能（文档第二十一~二十五节）：
 *  - 健康图片：运行时解析 BMP 显示，上一张/下一张
 *  - 健康视频：fork+exec 调系统播放器，看护线程 waitpid 回收
 */
void ui_media_all(void)
{
    /*页面框架（标题 + 返回按钮）*/
    lv_obj_t *scr = ui_page_create("健康宣教");

    /*---- 上半：图片浏览 ----*/
    lv_obj_t *img_title = lv_label_create(scr);
    lv_label_set_text(img_title, "健康图片");
    lv_obj_set_style_text_font(img_title, &ui_chinese_font, 0);
    /*往右挪避开加大后的返回按钮（按钮占到 x=155），否则标题叠在按钮上*/
    lv_obj_align(img_title, LV_ALIGN_TOP_LEFT, 170, 55);

    g_img_widget = lv_img_create(scr);
    lv_obj_align(g_img_widget, LV_ALIGN_TOP_LEFT, 60, 85);
    /*先给个深色底框，图片按原始尺寸显示（素材请预缩放到 800x480 以内）*/
    lv_obj_set_size(g_img_widget, 360, 216);
    lv_obj_set_style_bg_color(g_img_widget, lv_color_hex(0x101018), 0);
    static lv_style_t img_bg;
    lv_style_init(&img_bg);
    lv_style_set_bg_opa(&img_bg, LV_OPA_COVER);
    lv_obj_add_style(g_img_widget, &img_bg, 0);

    g_img_name_label = lv_label_create(scr);
    lv_label_set_text(g_img_name_label, "");
    lv_obj_set_style_text_font(g_img_name_label, &ui_chinese_font, 0);
    lv_obj_set_style_text_color(g_img_name_label, lv_color_hex(0xaaaaaa), 0);
    lv_obj_align(g_img_name_label, LV_ALIGN_TOP_LEFT, 60, 310);

    lv_obj_t *prev = lv_btn_create(scr);
    lv_obj_set_size(prev, 90, 40);
    lv_obj_align(prev, LV_ALIGN_TOP_LEFT, 60, 340);
    lv_obj_add_event_cb(prev, img_prev_event_cb, LV_EVENT_CLICKED, NULL);
    lv_obj_t *prev_lab = lv_label_create(prev);
    lv_label_set_text(prev_lab, "上一张");
    lv_obj_set_style_text_font(prev_lab, &ui_chinese_font, 0);
    lv_obj_center(prev_lab);

    lv_obj_t *next = lv_btn_create(scr);
    lv_obj_set_size(next, 90, 40);
    lv_obj_align(next, LV_ALIGN_TOP_LEFT, 170, 340);
    lv_obj_add_event_cb(next, img_next_event_cb, LV_EVENT_CLICKED, NULL);
    lv_obj_t *next_lab = lv_label_create(next);
    lv_label_set_text(next_lab, "下一张");
    lv_obj_set_style_text_font(next_lab, &ui_chinese_font, 0);
    lv_obj_center(next_lab);

    /*---- 下半：视频列表 ----*/
    lv_obj_t *vid_title = lv_label_create(scr);
    lv_label_set_text(vid_title, "健康视频");
    lv_obj_set_style_text_font(vid_title, &ui_chinese_font, 0);
    lv_obj_align(vid_title, LV_ALIGN_TOP_RIGHT, -330, 55);

    g_vid_list = lv_list_create(scr);
    lv_obj_set_size(g_vid_list, 300, 250);
    lv_obj_align(g_vid_list, LV_ALIGN_TOP_RIGHT, -60, 85);
    scan_videos();
    for(int i = 0; i < g_vid_count; i++) {
        lv_obj_t *btn = lv_list_add_btn(g_vid_list, NULL, g_vid_files[i]);
        lv_obj_set_user_data(btn, (void *)(intptr_t)i);
        lv_obj_set_style_text_font(btn, &ui_chinese_font, 0);
        lv_obj_add_event_cb(btn, video_play_event_cb, LV_EVENT_CLICKED, NULL);
    }

    g_status_label = lv_label_create(scr);
    lv_label_set_text(g_status_label, "");
    lv_obj_set_style_text_font(g_status_label, &ui_chinese_font, 0);
    lv_obj_set_style_text_color(g_status_label, lv_color_hex(0xffaa00), 0);
    lv_obj_align(g_status_label, LV_ALIGN_TOP_RIGHT, -60, 345);

    /*扫描图片目录并显示第一张（有素材时）*/
    scan_images();
    show_image(0);
    if(g_img_count == 0) {
        lv_label_set_text(g_status_label, "");
    }

    lv_scr_load(scr);
}
