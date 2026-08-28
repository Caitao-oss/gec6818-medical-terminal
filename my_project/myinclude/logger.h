#ifndef LOGGER_H
#define LOGGER_H

/*系统日志模块（对应需求文档第二十八节）
 *日志写入 数据目录/system.log，内部使用 Linux IO（open/write/close）
 *日志格式：[2026-08-28 10:30:20] [INFO] message*/

#include "general_include.h"

/*初始化：确定数据目录并以追加方式打开 system.log。
 *main.c 启动时最先调用（后续模块的日志才有落点）。
 *@return 0 成功，-1 失败*/
int logger_init(void);

/*按级别写一条日志。fmt 是 printf 风格的格式串。
 *一般不直接调用，用下面的三个宏*/
void log_write(const char *level, const char *fmt, ...);

#define log_info(...)  log_write("INFO",  __VA_ARGS__)
#define log_warn(...)  log_write("WARN",  __VA_ARGS__)
#define log_error(...) log_write("ERROR", __VA_ARGS__)

/*读取日志文件最后 max_bytes 字节到 buf（供系统设置页显示日志用）。
 *@return 实际读到的字节数，-1 失败*/
int logger_tail(char *buf, int max_bytes);

#endif
