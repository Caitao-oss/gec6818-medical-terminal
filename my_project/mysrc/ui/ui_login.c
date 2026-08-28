#include "../../../lvgl/lvgl.h"
#include "../../myinclude/general_include.h"
// 中文字体：由 tools/ 流程从 DroidSansFallback.ttf 生成的 16px 自定义字体
// （覆盖 ASCII + 界面用到的汉字；新增界面文案出现缺字时需重新生成该字体文件）
// 文件本体在 my_project/myinclude/ui_chinese_font.c，由 CMake glob 自动编入
LV_FONT_DECLARE(ui_chinese_font);

// 全局键盘对象，方便在事件回调中访问
static lv_obj_t *ui_login_keyboard = NULL;
//创建用户文本框
lv_obj_t *ui_login_user = NULL;
//创建密码文本框
lv_obj_t *ui_login_password = NULL;
//创建登陆按钮
lv_obj_t *ui_login_login = NULL;

// 文本框点击事件回调
static void textarea_event_cb(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    
    if (code == LV_EVENT_FOCUSED) {
        // 把键盘切到当前获得焦点的文本框，否则输入永远进最开始绑定的那个
        lv_keyboard_set_textarea(ui_login_keyboard, lv_event_get_target(e));
        // 文本框获得焦点，显示键盘
        lv_obj_clear_flag(ui_login_keyboard, LV_OBJ_FLAG_HIDDEN);
        // 将键盘提到最上层
        lv_obj_move_foreground(ui_login_keyboard);
    }
    else if (code == LV_EVENT_DEFOCUSED) {
        // 文本框失去焦点，隐藏键盘
        lv_obj_add_flag(ui_login_keyboard, LV_OBJ_FLAG_HIDDEN);
    }
}

// 键盘按键事件回调
static void keyboard_event_cb(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    
    if (code == LV_EVENT_READY || code == LV_EVENT_CANCEL) {
        // 用户点击键盘上的"完成"或"取消"按钮，隐藏键盘
        lv_obj_add_flag(ui_login_keyboard, LV_OBJ_FLAG_HIDDEN);
        
        // 让文本框失去焦点
        lv_obj_t *textarea = lv_keyboard_get_textarea(ui_login_keyboard);
        if (textarea) {
            lv_obj_clear_state(textarea, LV_STATE_FOCUSED);
        }
    }
}

/**
 * @brief 登陆按钮点击事件回调
 */
static void ui_login_login_event_cb(lv_event_t *e)
{
    // 获取事件对象
    if(lv_event_get_code(e) != LV_EVENT_CLICKED) return;

    //从已经有的两个全局变量中获取用户名和密码
    const char *user = lv_textarea_get_text(ui_login_user);
    const char *password = lv_textarea_get_text(ui_login_password);

    //候选路径：从不同目录运行 demo 都能找到账号文件
    //（相对路径是相对"运行时所在目录"，所以从 build/ 或 mydata/ 运行要试不同的写法）
    static const char *paths[] = {
        "user_passwd_save.txt",                                      //从 mydata 目录运行
        "../my_project/mydata/user_passwd_save.txt",                 //从 build 目录运行
        "../../my_project/mydata/user_passwd_save.txt",              //从 my_project/mysrc/ui 对应的运行目录
        "/mnt/nfs/lv_port_linux-release-v8.2/my_project/mydata/user_passwd_save.txt", //绝对路径兜底
    };
    //依次尝试，哪个能打开就用哪个
    FILE *fp = NULL;
    for(int i = 0; i < (int)(sizeof(paths)/sizeof(paths[0])); i++) {
        fp = fopen(paths[i], "r");
        if(fp != NULL) break;        //打开成功就用这个路径
    }
    if(fp == NULL)
    {
        perror("ui_login.c fopen fail");   //所有候选路径都失败才报错
        return;
    }

    //存储fgets获取的用户名和密码，一行一行获取
    char user_get[40] = {0};
    while(fgets(user_get, sizeof(user_get), fp))
    {
        //找到逗号，原地截断：前半段是用户名，后半段是密码
        char *comma = strchr(user_get, ',');
        if(comma == NULL) continue;          //这一行没有逗号，跳过
        *comma = '\0';
        char *passwd_txt = comma + 1;
        //去掉密码末尾的换行符，否则 strcmp 比对不上
        passwd_txt[strcspn(passwd_txt, "\r\n")] = '\0';

        if(strcmp(user, user_get) == 0 && strcmp(password, passwd_txt) == 0)
        {
            fclose(fp);
            //跳转主界面（ui_main.c 里已实现）
            ui_main_all();                   
            return;
        }
    }

    //关闭文件
    fclose(fp);
    //登录失败，提示用户
    //用 static 保存,第一次失败时创建,之后重复失败只改文字,避免叠加多条提示
    static lv_obj_t *ui_login_login_fail = NULL;
    if(ui_login_login_fail == NULL)
    {
        ui_login_login_fail = lv_label_create(lv_scr_act());
        //提示文字也要设置中文字体,否则默认 Montserrat 显示不出汉字
        lv_obj_set_style_text_font(ui_login_login_fail, &ui_chinese_font, 0);
        lv_obj_align(ui_login_login_fail,LV_ALIGN_CENTER,0,100);
    }
    lv_label_set_text(ui_login_login_fail,"登录失败，请重新输入");
}

/**
 * @brief 显示登陆背景
 */
void ui_login_bg(void)
{
    //显示登陆图片背景
    //声明图片资源
    LV_IMG_DECLARE(ui_loign_bmp);

    //创建图片对象,lv_scr_act()获取当前屏幕,以屏幕为父对象
    lv_obj_t *ui_login_image = lv_img_create(lv_scr_act());
    //设置图片资源
    lv_img_set_src(ui_login_image, &ui_loign_bmp);
    //将图片对齐到中心屏幕
    lv_obj_align(ui_login_image,LV_ALIGN_CENTER,0,0);
}

/**
 * @brief 显示用户和密码输入框
 */
void ui_login_input(void)
{
    //创建用户文本框
    ui_login_user = lv_textarea_create(lv_scr_act());
    //创建密码文本框
    ui_login_password = lv_textarea_create(lv_scr_act());
    //创建登陆按钮
    ui_login_login = lv_btn_create(lv_scr_act());

    //设置文本框内容
    lv_textarea_set_placeholder_text(ui_login_user,"请输入用户名");
    lv_textarea_set_placeholder_text(ui_login_password,"请输入密码");
    //设置按钮文本:文字要挂在按钮的子label上,按钮自身不能直接放文字
    lv_obj_t *ui_login_login_label = lv_label_create(ui_login_login);
    lv_label_set_text(ui_login_login_label,"登录");
    lv_obj_center(ui_login_login_label);
    //把文本框字体换成中文字体，否则默认的 Montserrat 没有汉字字形（显示为空白/方框）
    lv_obj_set_style_text_font(ui_login_user, &ui_chinese_font, 0);
    lv_obj_set_style_text_font(ui_login_password, &ui_chinese_font, 0);
    //按钮文字的字体要设在子label上才生效
    lv_obj_set_style_text_font(ui_login_login_label, &ui_chinese_font, 0);
    //设置文本框位置
    lv_obj_align(ui_login_user,LV_ALIGN_CENTER,-250,-150);
    //设置密码文本框位置
    lv_obj_align(ui_login_password,LV_ALIGN_CENTER,-250,-50);
    //设置按钮位置
    lv_obj_align(ui_login_login,LV_ALIGN_CENTER,-250,0);
    //设置文本框大小
    lv_obj_set_size(ui_login_user,200,30);
    //设置密码文本框大小
    lv_obj_set_size(ui_login_password,200,30);
    //设置登陆按钮大小
    lv_obj_set_size(ui_login_login,200,30);
    //设置文本框颜色
    lv_obj_set_style_bg_color(ui_login_user,lv_color_hex(0x00ff00),0);
    //设置密码文本框颜色
    lv_obj_set_style_bg_color(ui_login_password,lv_color_hex(0x00ff00),0);
    //设置登陆按钮颜色
    lv_obj_set_style_bg_color(ui_login_login,lv_color_hex(0x0000ff),0);
    // 让文本框可点击
    lv_obj_add_flag(ui_login_user, LV_OBJ_FLAG_CLICKABLE);
    // 让密码文本框可点击
    lv_obj_add_flag(ui_login_password, LV_OBJ_FLAG_CLICKABLE);
    // 让登陆按钮可点击
    lv_obj_add_flag(ui_login_login, LV_OBJ_FLAG_CLICKABLE);
    // 让文本框可获取焦点
    lv_obj_add_flag(ui_login_user, LV_OBJ_FLAG_CLICK_FOCUSABLE);
    // 让密码文本框可获取焦点
    lv_obj_add_flag(ui_login_password, LV_OBJ_FLAG_CLICK_FOCUSABLE);
    // 点击文本框时自动显示键盘（通过系统默认行为）
    lv_textarea_set_one_line(ui_login_user, true);
    // 点击密码文本框时自动显示键盘（通过系统默认行为）
    lv_textarea_set_one_line(ui_login_password, true);
    // 开启密码模式：输入的字符显示为 '·'（原字符仍保存在缓冲区，只是不回显）
    lv_textarea_set_password_mode(ui_login_password, true);
    // 将输入框提到最上层，避免被图片遮挡
    lv_obj_move_foreground(ui_login_user);
    // 将密码输入框提到最上层，避免被图片遮挡
    lv_obj_move_foreground(ui_login_password);
    
    // 创建键盘对象（初始隐藏）
    ui_login_keyboard = lv_keyboard_create(lv_scr_act());
    lv_keyboard_set_textarea(ui_login_keyboard, ui_login_user);
    // 改为全键盘模式（小写字母）
    lv_keyboard_set_mode(ui_login_keyboard, LV_KEYBOARD_MODE_TEXT_LOWER);
    // 初始状态：隐藏键盘
    lv_obj_add_flag(ui_login_keyboard, LV_OBJ_FLAG_HIDDEN);
    
    // 添加事件回调
    lv_obj_add_event_cb(ui_login_user, textarea_event_cb, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(ui_login_password, textarea_event_cb, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(ui_login_keyboard, keyboard_event_cb, LV_EVENT_ALL, NULL);
    //点击登陆按钮
    lv_obj_add_event_cb(ui_login_login, ui_login_login_event_cb, LV_EVENT_CLICKED, NULL);
}

/**
 * @brief 将登陆界面函数聚合
 */
void ui_login_all(void)
{
    //登陆界面背景图
    ui_login_bg();

    //登陆界面输入框
    ui_login_input();
}