#include "../myinclude/logger.h"
#include "../myinclude/config.h"

/*保持打开的日志文件描述符：初始化时打开，之后每条日志直接 write 追加，
 *避免每条日志都 open/close（也保证 O_APPEND 追加语义一直生效）*/
static int g_log_fd = -1;
/*多线程都要写日志（健康线程/网络线程/UI），用互斥锁保护单条日志的完整性*/
static pthread_mutex_t g_log_mutex = PTHREAD_MUTEX_INITIALIZER;

/*日志目录：固定用运行目录下的 log/（板上从 mydata 启动即 mydata/log），
 *和 medical.db/system.conf 的 /data/medical 分开存放*/
static int log_dir_ensure(char *dir, int dir_size)
{
    strncpy(dir, "log", dir_size - 1);
    dir[dir_size - 1] = '\0';
    if(mkdir("log", 0777) != 0 && errno != EEXIST) {
        return -1;      /*建目录失败（权限等），EEXIST 说明已存在不算错*/
    }
    return 0;
}

int logger_init(void)
{
    char dir[128];
    char path[160];
    if(log_dir_ensure(dir, sizeof(dir)) != 0) {
        return -1;
    }
    snprintf(path, sizeof(path), "%s/system.log", dir);

    /*Linux IO：O_APPEND 保证多进程/多次打开写入时都追加到文件尾，互不覆盖*/
    g_log_fd = open(path, O_WRONLY | O_CREAT | O_APPEND, 0666);
    if(g_log_fd < 0) {
        perror("logger.c open system.log fail");
        return -1;
    }

    log_write("INFO", "system start");
    return 0;
}

void log_write(const char *level, const char *fmt, ...)
{
    if(g_log_fd < 0) {
        return;     /*还没初始化就打日志：直接丢弃，避免把日志写到 fd 0/1/2*/
    }

    /*时间戳：本地时间格式化成 [2026-08-28 10:30:20]*/
    time_t now = time(NULL);
    struct tm *t = localtime(&now);
    char line[512];
    int len = snprintf(line, sizeof(line), "[%04d-%02d-%02d %02d:%02d:%02d] [%s] ",
                       t->tm_year + 1900, t->tm_mon + 1, t->tm_mday,
                       t->tm_hour, t->tm_min, t->tm_sec, level);

    /*可变参数部分：先 vsnprintf 到栈缓冲，再一次性 write（保证一行原子追加）*/
    va_list ap;
    va_start(ap, fmt);
    len += vsnprintf(line + len, sizeof(line) - len - 1, fmt, ap);
    va_end(ap);
    if(len > (int)sizeof(line) - 2) {
        len = sizeof(line) - 2;
    }
    line[len] = '\n';

    pthread_mutex_lock(&g_log_mutex);
    write(g_log_fd, line, len + 1);
    pthread_mutex_unlock(&g_log_mutex);
}

int logger_tail(char *buf, int max_bytes)
{
    if(g_log_fd < 0 || buf == NULL || max_bytes <= 0) {
        return -1;
    }

    /*logger 持有的是只写 fd，这里需要单独以只读方式打开同一个文件*/
    char dir[128];
    char path[160];
    log_dir_ensure(dir, sizeof(dir));
    snprintf(path, sizeof(path), "%s/system.log", dir);

    int fd = open(path, O_RDONLY);
    if(fd < 0) {
        return -1;
    }

    /*lseek 到"文件大小 - max_bytes"处（不小于 0），只读最后一段*/
    off_t fsize = lseek(fd, 0, SEEK_END);
    off_t start = (fsize > max_bytes) ? (fsize - max_bytes) : 0;
    lseek(fd, start, SEEK_SET);

    ssize_t n = read(fd, buf, max_bytes - 1);
    close(fd);
    if(n < 0) {
        return -1;
    }
    buf[n] = '\0';
    return (int)n;
}
