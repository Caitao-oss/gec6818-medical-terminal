#ifndef CONFIG_H
#define CONFIG_H

/*系统配置模块（对应需求文档第二十六、二十七节）
 *数据目录与 system.conf 的读写，全部使用 Linux IO（open/read/write/close）*/

#include "general_include.h"

/*配置结构：system.conf 的三行内容
 *  server_ip=192.168.1.100
 *  server_port=8888
 *  heartbeat=5
 *心跳间隔单位是秒*/
typedef struct
{
    char server_ip[64];
    int  server_port;
    int  heartbeat;
} AppConfig;

/*全局配置对象：main.c 里 config_load() 填充，网络模块/设置页面直接读*/
extern AppConfig g_config;

/*确定并创建数据目录（/data/medical）。
 *优先按需求文档用绝对路径 /data/medical（板上以 root 运行可以创建）；
 *如果创建/访问失败（比如在 PC 上调试没有 root），退回当前目录下的 ./data/medical。
 *@param out  输出最终使用的目录路径（如 "/data/medical"）
 *@param size out 缓冲区大小
 *@return 0 成功，-1 失败*/
int data_dir_ensure(char *out, int size);

/*读取 system.conf 到 g_config。
 *文件不存在时用默认值填充并自动创建一份，保证首次运行也能成功。
 *@return 0 成功，-1 失败*/
int config_load(void);

/*把 g_config 写回 system.conf（整文件重写）。
 *设置页面修改服务器地址后调用。
 *@return 0 成功，-1 失败*/
int config_save(void);

#endif
